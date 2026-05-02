#include "pattern_scanner.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>

#ifdef __linux__

/* распарсить /proc/self/maps для перечисления регионов памяти */
int enum_memory_regions(uintptr_t start_addr, uintptr_t end_addr,
                        MemoryRegion* regions, int max_regions) {
    FILE* maps = fopen("/proc/self/maps", "r");
    if (!maps) return -1;
    
    char line[512];
    int count = 0;
    
    while (fgets(line, sizeof(line), maps) && count < max_regions) {
        uintptr_t start, end;
        char perms[5];
        
        if (sscanf(line, "%lx-%lx %4s", &start, &end, perms) != 3)
            continue;
        
        /* пропустить если вне запрошенного диапазона */
        if (end < start_addr || start > end_addr)
            continue;
        
        MemoryRegion* r = &regions[count++];
        r->start = start < start_addr ? start_addr : start;
        r->end = end > end_addr ? end_addr : end;
        r->size = r->end - r->start;
        r->readable = (perms[0] == 'r');
        r->writable = (perms[1] == 'w');
        r->executable = (perms[2] == 'x');
    }
    
    fclose(maps);
    return count;
}

/* безопасно прочитать память процесса через process_vm_readv или /proc/self/mem */
static ssize_t read_process_memory(uintptr_t addr, void* buf, size_t len) {
    int fd = open("/proc/self/mem", O_RDONLY);
    if (fd < 0) return -1;
    
    if (lseek(fd, (off_t)addr, SEEK_SET) < 0) {
        close(fd);
        return -1;
    }
    
    ssize_t n = read(fd, buf, len);
    close(fd);
    return n;
}

/* сканировать один регион памяти */
uintptr_t pattern_scan_region(const MemoryRegion* region, const Pattern* pattern) {
    if (!region || !pattern || !region->readable) return 0;
    
    /* выделить буфер для региона */
    uint8_t* buf = malloc(region->size);
    if (!buf) return 0;
    
    ssize_t n = read_process_memory(region->start, buf, region->size);
    if (n <= 0 || (size_t)n < pattern->count) {
        free(buf);
        return 0;
    }
    
    uintptr_t result = pattern_scan_single(buf, (size_t)n, pattern);
    if (result) {
        result = result - (uintptr_t)buf + region->start;
    }
    
    free(buf);
    return result;
}

/* сканировать диапазон памяти процесса */
uintptr_t pattern_scan_process(uintptr_t start, uintptr_t end, const Pattern* pattern) {
    MemoryRegion regions[256];
    int n = enum_memory_regions(start, end, regions, 256);
    
    for (int i = 0; i < n; i++) {
        if (!regions[i].readable) continue;
        
        uintptr_t result = pattern_scan_region(&regions[i], pattern);
        if (result) return result;
    }
    
    return 0;
}

/* сканировать все совпадения с callback */
int pattern_scan_all(uintptr_t start, uintptr_t end, const Pattern* pattern,
                     PatternMatchCallback callback, void* user_data) {
    MemoryRegion regions[256];
    int n = enum_memory_regions(start, end, regions, 256);
    int found = 0;
    
    for (int i = 0; i < n; i++) {
        if (!regions[i].readable) continue;
        
        uint8_t* buf = malloc(regions[i].size);
        if (!buf) continue;
        
        ssize_t bytes_read = read_process_memory(regions[i].start, buf, regions[i].size);
        if (bytes_read <= 0 || (size_t)bytes_read < pattern->count) {
            free(buf);
            continue;
        }
        
        /* сканировать все совпадения в этом буфере */
        for (size_t offset = 0; offset <= (size_t)bytes_read - pattern->count; offset++) {
            int match = 1;
            for (size_t j = 0; j < pattern->count; j++) {
                if (pattern->tokens[j].type == PT_BYTE && 
                    buf[offset + j] != pattern->tokens[j].value) {
                    match = 0;
                    break;
                }
            }
            if (match) {
                uintptr_t addr = regions[i].start + offset;
                if (callback) callback(addr, user_data);
                found++;
                /* пропустить это совпадение чтобы найти следующее */
                offset += pattern->count - 1;
            }
        }
        
        free(buf);
    }
    
    return found;
}

#endif /* __linux__ */

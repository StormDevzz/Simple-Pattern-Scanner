#include "pattern_scanner.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>

/* windows: перечислить регионы памяти через virtualquery */
int enum_memory_regions(uintptr_t start_addr, uintptr_t end_addr,
                        MemoryRegion* regions, int max_regions) {
    MEMORY_BASIC_INFORMATION mbi;
    uintptr_t addr = start_addr;
    int count = 0;
    
    while (addr < end_addr && count < max_regions) {
        if (VirtualQuery((LPCVOID)addr, &mbi, sizeof(mbi)) == 0)
            break;
        
        if (mbi.State == MEM_COMMIT) {
            MemoryRegion* r = &regions[count++];
            r->start = (uintptr_t)mbi.BaseAddress;
            r->end = r->start + mbi.RegionSize;
            
            /* обрезать до запрошенного диапазона */
            if (r->start < start_addr) r->start = start_addr;
            if (r->end > end_addr) r->end = end_addr;
            r->size = r->end - r->start;
            
            r->readable = (mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | 
                         PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE)) != 0;
            r->writable = (mbi.Protect & (PAGE_READWRITE | PAGE_WRITECOPY |
                         PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
            r->executable = (mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ |
                         PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
        }
        
        addr = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
    }
    
    return count;
}

/* прочитать память процесса через readprocessmemory */
static ssize_t read_process_memory(uintptr_t addr, void* buf, size_t len) {
    SIZE_T read;
    HANDLE hProcess = GetCurrentProcess();
    
    if (!ReadProcessMemory(hProcess, (LPCVOID)addr, buf, len, &read))
        return -1;
    
    return (ssize_t)read;
}

/* сканировать один регион памяти */
uintptr_t pattern_scan_region(const MemoryRegion* region, const Pattern* pattern) {
    if (!region || !pattern || !region->readable) return 0;
    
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
                offset += pattern->count - 1;
            }
        }
        
        free(buf);
    }
    
    return found;
}

#endif /* _WIN32 */

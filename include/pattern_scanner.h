#ifndef PATTERN_SCANNER_H
#define PATTERN_SCANNER_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* типы токенов паттерна */
typedef enum {
    PT_BYTE,        /* точное совпадение байта (например, 0x90) */
    PT_WILDCARD,    /* wildcard байт (?? или ?) */
} PatternTokenType;

typedef struct {
    uint8_t value;
    PatternTokenType type;
} PatternToken;

/* распарсенный паттерн */
typedef struct {
    PatternToken* tokens;
    size_t count;
} Pattern;

/* информация о регионе памяти */
typedef struct {
    uintptr_t start;
    uintptr_t end;
    size_t size;
    int readable;
    int writable;
    int executable;
} MemoryRegion;

/* callback результата */
typedef void (*PatternMatchCallback)(uintptr_t address, void* user_data);

/* парсинг паттерна */
Pattern* pattern_parse(const char* pattern_str);
void pattern_free(Pattern* pattern);

/* специфично для платформы: получить регионы памяти */
int enum_memory_regions(uintptr_t start_addr, uintptr_t end_addr, 
                        MemoryRegion* regions, int max_regions);

/* функции сканирования */
uintptr_t pattern_scan_single(const uint8_t* data, size_t data_size, const Pattern* pattern);
uintptr_t pattern_scan_region(const MemoryRegion* region, const Pattern* pattern);
uintptr_t pattern_scan_process(uintptr_t start, uintptr_t end, const Pattern* pattern);

/* реализации на ассемблере */
uintptr_t pattern_scan_asm(const uint8_t* data, size_t data_size, 
                           const uint8_t* pattern_bytes, 
                           const uint8_t* pattern_mask,
                           size_t pattern_len);

/* пакетное сканирование с callback */
int pattern_scan_all(uintptr_t start, uintptr_t end, const Pattern* pattern,
                     PatternMatchCallback callback, void* user_data);

/* хелпер: конвертировать строковый паттерн в байты+маска */
int pattern_to_bytes_mask(const char* pattern_str,
                          uint8_t* bytes, uint8_t* mask, size_t max_len);

#ifdef __cplusplus
}
#endif

#endif /* PATTERN_SCANNER_H */

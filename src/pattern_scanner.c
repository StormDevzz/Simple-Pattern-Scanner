#include "pattern_scanner.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* распарсить строку паттерна типа "48 8B ?? ?? 48 89" или "48 8B ? ? 48 89" */
Pattern* pattern_parse(const char* pattern_str) {
    if (!pattern_str) return NULL;
    
    size_t len = strlen(pattern_str);
    Pattern* pat = calloc(1, sizeof(Pattern));
    if (!pat) return NULL;
    
    /* первый проход: посчитать токены */
    size_t count = 0;
    for (size_t i = 0; i < len; ) {
        while (i < len && isspace((unsigned char)pattern_str[i])) i++;
        if (i >= len) break;
        
        if (pattern_str[i] == '?' || pattern_str[i] == '*') {
            count++;
            i++;
            if (i < len && (pattern_str[i] == '?' || pattern_str[i] == '*')) i++;
        } else if (isxdigit((unsigned char)pattern_str[i])) {
            count++;
            i++;
            if (i < len && isxdigit((unsigned char)pattern_str[i])) i++;
        } else {
            i++;
        }
        while (i < len && isspace((unsigned char)pattern_str[i])) i++;
    }
    
    pat->tokens = calloc(count, sizeof(PatternToken));
    if (!pat->tokens) {
        free(pat);
        return NULL;
    }
    pat->count = count;
    
    /* второй проход: распарсить токены */
    size_t idx = 0;
    for (size_t i = 0; i < len && idx < count; ) {
        while (i < len && isspace((unsigned char)pattern_str[i])) i++;
        if (i >= len) break;
        
        if (pattern_str[i] == '?' || pattern_str[i] == '*') {
            pat->tokens[idx].type = PT_WILDCARD;
            pat->tokens[idx].value = 0;
            idx++;
            i++;
            if (i < len && (pattern_str[i] == '?' || pattern_str[i] == '*')) i++;
        } else if (isxdigit((unsigned char)pattern_str[i])) {
            char hex[3] = {0};
            hex[0] = pattern_str[i];
            i++;
            if (i < len && isxdigit((unsigned char)pattern_str[i])) {
                hex[1] = pattern_str[i];
                i++;
            }
            pat->tokens[idx].type = PT_BYTE;
            pat->tokens[idx].value = (uint8_t)strtol(hex, NULL, 16);
            idx++;
        } else {
            i++;
        }
        while (i < len && isspace((unsigned char)pattern_str[i])) i++;
    }
    
    pat->count = idx;
    return pat;
}

void pattern_free(Pattern* pattern) {
    if (pattern) {
        free(pattern->tokens);
        free(pattern);
    }
}

/* конвертировать паттерн в формат байты+маска для ассемблера */
int pattern_to_bytes_mask(const char* pattern_str,
                          uint8_t* bytes, uint8_t* mask, size_t max_len) {
    Pattern* pat = pattern_parse(pattern_str);
    if (!pat) return -1;
    
    size_t n = pat->count > max_len ? max_len : pat->count;
    for (size_t i = 0; i < n; i++) {
        bytes[i] = pat->tokens[i].value;
        mask[i] = (pat->tokens[i].type == PT_WILDCARD) ? 0x00 : 0xFF;
    }
    
    pattern_free(pat);
    return (int)n;
}

/* наивная реализация на c - одно совпадение */
uintptr_t pattern_scan_single(const uint8_t* data, size_t data_size, const Pattern* pattern) {
    if (!data || !pattern || pattern->count == 0 || data_size < pattern->count) {
        return 0;
    }
    
    for (size_t i = 0; i <= data_size - pattern->count; i++) {
        int match = 1;
        for (size_t j = 0; j < pattern->count; j++) {
            if (pattern->tokens[j].type == PT_BYTE && data[i + j] != pattern->tokens[j].value) {
                match = 0;
                break;
            }
        }
        if (match) {
            return (uintptr_t)(data + i);
        }
    }
    return 0;
}

/* оптимизированная реализация на c с таблицей пропусков (стиль boyer-moore-horspool) */
uintptr_t pattern_scan_optimized(const uint8_t* data, size_t data_size, 
                                  const Pattern* pattern) {
    if (!data || !pattern || pattern->count == 0 || data_size < pattern->count) {
        return 0;
    }
    
    /* построить таблицу пропусков - расстояние пропуска для каждого значения байта */
    size_t skip[256];
    for (int i = 0; i < 256; i++) skip[i] = pattern->count;
    
    /* для позиций без wildcard, установить расстояние пропуска */
    for (size_t i = 0; i < pattern->count - 1; i++) {
        if (pattern->tokens[i].type == PT_BYTE) {
            skip[pattern->tokens[i].value] = pattern->count - 1 - i;
        }
    }
    
    size_t pos = pattern->count - 1;
    while (pos < data_size) {
        /* проверить совпадение с конца в начало */
        int match = 1;
        for (size_t i = 0; i < pattern->count; i++) {
            size_t check_pos = pattern->count - 1 - i;
            if (pattern->tokens[check_pos].type == PT_BYTE && 
                data[pos - check_pos] != pattern->tokens[check_pos].value) {
                match = 0;
                break;
            }
        }
        
        if (match) {
            return (uintptr_t)(data + pos - pattern->count + 1);
        }
        
        /* пропустить вперед */
        pos += skip[data[pos]];
    }
    
    return 0;
}

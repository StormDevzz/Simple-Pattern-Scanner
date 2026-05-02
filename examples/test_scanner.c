#include "pattern_scanner.h"
#include <stdio.h>
#include <string.h>

/* тестовые данные - симулируем байты кода */
static unsigned char test_data[] = {
    0x55, 0x48, 0x89, 0xe5, 0x48, 0x83, 0xec, 0x20,  /* push rbp; mov rbp, rsp; sub rsp, 0x20 */
    0x89, 0x7d, 0xfc,                                /* mov [rbp-4], edi */
    0x48, 0x89, 0x75, 0xf0,                          /* mov [rbp-16], rsi */
    0xb8, 0x2a, 0x00, 0x00, 0x00,                    /* mov eax, 0x2a (42) */
    0x55, 0x48, 0x89, 0xe5, 0x90, 0x90, 0xc9, 0xc3  /* другая функция */
};

static void match_callback(uintptr_t addr, void* user_data) {
    (void)user_data;
    printf("  совпадение найдено на смещении: 0x%lx\n", (unsigned long)(addr - (uintptr_t)test_data));
}

int main(void) {
    printf("=== тест сканнера паттернов ===\n\n");

    /* тест 1: простой паттерн без wildcard */
    printf("тест 1: паттерн '55 48 89 E5' (пролог функции)\n");
    Pattern* p1 = pattern_parse("55 48 89 E5");
    if (p1) {
        uintptr_t result = pattern_scan_single(test_data, sizeof(test_data), p1);
        if (result) {
            printf("  найдено на смещении: 0x%lx\n", 
                   (unsigned long)(result - (uintptr_t)test_data));
        } else {
            printf("  не найдено\n");
        }
        pattern_free(p1);
    }

    /* тест 2: паттерн с wildcard */
    printf("\nтест 2: паттерн '48 83 EC ??' (sub rsp, imm8) с wildcard\n");
    Pattern* p2 = pattern_parse("48 83 EC ??");
    if (p2) {
        uintptr_t result = pattern_scan_single(test_data, sizeof(test_data), p2);
        if (result) {
            printf("  найдено на смещении: 0x%lx\n",
                   (unsigned long)(result - (uintptr_t)test_data));
            printf("  байт на позиции wildcard: 0x%02x (ожидалось 0x20)\n",
                   *(unsigned char*)(result + 3));
        } else {
            printf("  не найдено\n");
        }
        pattern_free(p2);
    }

    /* тест 3: паттерн с несколькими wildcard */
    printf("\nтест 3: паттерн 'B8 ?? ?? ?? ??' (mov eax, imm32)\n");
    Pattern* p3 = pattern_parse("B8 ?? ?? ?? ??");
    if (p3) {
        uintptr_t result = pattern_scan_single(test_data, sizeof(test_data), p3);
        if (result) {
            printf("  найдено на смещении: 0x%lx\n",
                   (unsigned long)(result - (uintptr_t)test_data));
            /* прочитать immediate значение */
            unsigned int imm = *(unsigned int*)(result + 1);
            printf("  immediate значение: %u (ожидалось 42)\n", imm);
        } else {
            printf("  не найдено\n");
        }
        pattern_free(p3);
    }

    /* тест 4: все совпадения */
    printf("\nтест 4: найти все '55 48 89 E5' (прологи функций)\n");
    Pattern* p4 = pattern_parse("55 48 89 E5");
    if (p4) {
        printf("  сканирование в тестовых данных...\n");
        int count = 0;
        for (size_t i = 0; i <= sizeof(test_data) - p4->count; i++) {
            int match = 1;
            for (size_t j = 0; j < p4->count; j++) {
                if (test_data[i + j] != p4->tokens[j].value) {
                    match = 0;
                    break;
                }
            }
            if (match) {
                printf("    совпадение %d на смещении: 0x%zx\n", ++count, i);
            }
        }
        printf("  всего совпадений: %d\n", count);
        pattern_free(p4);
    }

    /* тест 5: тест сканнера на ассемблере */
    printf("\nтест 5: тест реализации на ассемблере\n");
    {
        uint8_t pattern_bytes[] = {0x55, 0x48, 0x89, 0xe5};
        uint8_t pattern_mask[]  = {0xFF, 0xFF, 0xFF, 0xFF};
        
        uintptr_t result = pattern_scan_asm(test_data, sizeof(test_data),
                                             pattern_bytes, pattern_mask, 4);
        if (result) {
            printf("  asm сканнер нашел на смещении: 0x%lx\n",
                   (unsigned long)(result - (uintptr_t)test_data));
        } else {
            printf("  asm сканнер: не найдено\n");
        }
    }

    /* тест 6: wildcard с asm сканнером */
    printf("\nтест 6: asm сканнер с wildcard\n");
    {
        uint8_t pattern_bytes[] = {0x48, 0x83, 0xec, 0x00};  /* 00 = не важно */
        uint8_t pattern_mask[]  = {0xFF, 0xFF, 0xFF, 0x00};  /* 00 = wildcard */
        
        uintptr_t result = pattern_scan_asm(test_data, sizeof(test_data),
                                             pattern_bytes, pattern_mask, 4);
        if (result) {
            printf("  asm сканнер нашел на смещении: 0x%lx\n",
                   (unsigned long)(result - (uintptr_t)test_data));
        } else {
            printf("  asm сканнер: не найдено\n");
        }
    }

    printf("\n=== тесты завершены ===\n");
    return 0;
}

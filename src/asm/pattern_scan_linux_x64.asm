; сканнер паттернов на ассемблере для linux x64
; синтаксис nasm
; 
; аргументы (system v amd64 abi):
;   rdi = указатель на данные
;   rsi = размер данных
;   rdx = байты паттерна
;   rcx = маска паттерна
;   r8  = длина паттерна
;
; возвращает:
;   rax = адрес совпадения или 0 если не найдено
;
; сборка: nasm -f elf64 pattern_scan_linux_x64.asm -o pattern_scan_linux_x64.o

    SECTION .text
    GLOBAL pattern_scan_asm

pattern_scan_asm:
    push    rbp
    mov     rbp, rsp
    push    rbx
    push    r12
    push    r13
    push    r14
    push    r15

    ; сохранить аргументы
    mov     r12, rdi            ; r12 = указатель на данные
    mov     r13, rsi            ; r13 = размер данных
    mov     r14, rdx            ; r14 = байты паттерна
    mov     r15, rcx            ; r15 = маска паттерна
    mov     rbx, r8             ; rbx = длина паттерна

    ; проверить если длина паттерна == 0 или размер данных < длина паттерна
    test    rbx, rbx
    jz      .not_found
    cmp     r13, rbx
    jb      .not_found

    ; вычислить макс смещение: размер данных - длина паттерна
    mov     rax, r13
    sub     rax, rbx
    mov     r13, rax            ; r13 = max offset

    xor     rcx, rcx            ; rcx = текущее смещение (i)

.outer_loop:
    cmp     rcx, r13
    ja      .not_found

    ; внутренний цикл: сравнить паттерн
    xor     rdx, rdx            ; rdx = индекс паттерна (j)

.inner_loop:
    cmp     rdx, rbx
    jae     .found              ; j >= длина паттерна -> совпадение найдено

    ; загрузить байт маски
    movzx   eax, byte [r15 + rdx]
    test    al, al
    jz      .next_j             ; маска == 0 (wildcard), пропустить сравнение

    ; загрузить и сравнить байт
    ; вычислить адрес данных: r12 + rcx + rdx
    mov     r11, rcx
    add     r11, rdx
    movzx   eax, byte [r14 + rdx]       ; байт паттерна
    movzx   edi, byte [r12 + r11]       ; байт данных
    cmp     al, dil
    jne     .next_i             ; несовпадение, следующая внешняя итерация

.next_j:
    inc     rdx
    jmp     .inner_loop

.next_i:
    inc     rcx
    jmp     .outer_loop

.found:
    ; вернуть адрес: данные + смещение
    lea     rax, [r12 + rcx]
    jmp     .done

.not_found:
    xor     eax, eax

.done:
    pop     r15
    pop     r14
    pop     r13
    pop     r12
    pop     rbx
    pop     rbp
    ret

; сканнер паттернов на ассемблере для windows x64
; синтаксис nasm
;
; аргументы (microsoft x64 calling convention):
;   rcx = указатель на данные
;   rdx = размер данных
;   r8  = байты паттерна
;   r9  = маска паттерна
;   [stack+0x28] = длина паттерна (5-й аргумент)
;
; возвращает:
;   rax = адрес совпадения или 0 если не найдено
;
; сборка: nasm -f win64 pattern_scan_windows_x64.asm -o pattern_scan_windows_x64.obj

    SECTION .text
    GLOBAL pattern_scan_asm

pattern_scan_asm:
    push    rbp
    mov     rbp, rsp
    sub     rsp, 0x40           ; shadow space + выравнивание
    
    push    rbx
    push    rdi
    push    rsi
    push    r12
    push    r13
    push    r14
    push    r15

    ; сохранить аргументы (соглашение о вызовах windows)
    mov     r12, rcx            ; r12 = указатель на данные
    mov     r13, rdx            ; r13 = размер данных
    mov     r14, r8             ; r14 = байты паттерна
    mov     r15, r9             ; r15 = маска паттерна
    mov     rbx, [rbp + 0x30]   ; rbx = длина паттерна (аргумент со стека)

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
    pop     rsi
    pop     rdi
    pop     rbx
    
    mov     rsp, rbp
    pop     rbp
    ret

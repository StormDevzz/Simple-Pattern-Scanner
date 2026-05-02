# simple-pattern-scanner

простой сканнер паттернов/сигнатур для поиска функций в памяти процесса.
поддерживает **linux** и **windows** с реализациями на чистом c и ассемблере.

## возможности

- кроссплатформенность: поддержка linux и windows
- двойная реализация: чистый c (портативный) и ассемблер (оптимизированный)
- поддержка wildcard: используй `??` или `?` для неизвестных байтов
- сканирование памяти процесса: перечисление и сканирование readable регионов памяти
- форматы паттернов: поддерживает hex с разделителями-пробелами (`48 8B ?? 40`)

## структура проекта

```
include/
  └── pattern_scanner.h      # заголовочный файл api
src/
  ├── pattern_scanner.c      # основная логика (парсинг паттернов, сканнер на c)
  ├── pattern_scanner_linux.c    # специфичные для linux операции с памятью
  ├── pattern_scanner_windows.c  # специфичные для windows операции с памятью
  └── asm/
      ├── pattern_scan_linux_x64.asm    # сканнер на ассемблере для linux x64
      └── pattern_scan_windows_x64.asm  # сканнер на ассемблере для windows x64
examples/
  └── test_scanner.c         # примеры использования и тесты
```

## сборка

### linux
```bash
make              # собрать shared library
make static       # собрать static library
make test         # собрать и запустить тесты
make debug        # debug сборка с символами
```

### windows (mingw кросс-компиляция из linux)
```bash
make mingw        # собрать windows dll через mingw
```

### windows (нативная сборка)
```bash
nasm -f win64 src/asm/pattern_scan_windows_x64.asm -o pattern_scan.obj
gcc -shared -o pattern_scanner.dll src/*.c pattern_scan.obj
```

## использование

### базовое сканирование паттерна
```c
#include "pattern_scanner.h"

// распарсить строку паттерна (?? = wildcard)
Pattern* pattern = pattern_parse("48 8B ?? ?? 48 89 ??");

// сканировать в памяти
uintptr_t result = pattern_scan_process(0x100000, 0x7FFFFFFF, pattern);
if (result) {
    printf("found at: %p\n", (void*)result);
}

pattern_free(pattern);
```

### использование сканнера на ассемблере (быстрее)
```c
// подготовить байты и маску (0xFF = совпадение, 0x00 = wildcard)
uint8_t bytes[] = {0x48, 0x8B, 0x00, 0x00, 0x48, 0x89, 0x00};
uint8_t mask[]  = {0xFF, 0xFF, 0x00, 0x00, 0xFF, 0xFF, 0x00};

uintptr_t result = pattern_scan_asm(data, data_size, bytes, mask, 7);
```

### поиск всех совпадений
```c
void on_match(uintptr_t addr, void* user_data) {
    printf("match at: %p\n", (void*)addr);
}

int count = pattern_scan_all(start, end, pattern, on_match, NULL);
```

## формат паттерна

- hex байты: `48`, `8B`, `C3`
- wildcards: `??` или `?` для неизвестных байтов
- разделители: пробелы между байтами

примеры:
```
"55 48 89 E5"              # точное совпадение: push rbp; mov rbp, rsp
"48 8B ?? ??"              # wildcard для последних 2 байтов
"B8 ?? ?? ?? ??"           # совпадение для mov eax, imm32 (любое значение)
"48 89 ? 48 83 EC ?"       # смешанные wildcards
```

## справка по api

### операции с паттернами
- `pattern_parse()` - распарсить строку паттерна
- `pattern_free()` - освободить распарсенный паттерн
- `pattern_to_bytes_mask()` - конвертировать в формат байты+маска

### сканирование
- `pattern_scan_single()` - сканировать буфер, вернуть первое совпадение
- `pattern_scan_region()` - сканировать конкретный регион памяти
- `pattern_scan_process()` - сканировать диапазон памяти процесса
- `pattern_scan_all()` - найти все совпадения с callback
- `pattern_scan_asm()` - оптимизированный на ассемблере сканнер

### перечисление памяти
- `enum_memory_regions()` - список readable регионов памяти

## реализация на ассемблере

сканнеры на ассемблере используют разные соглашения о вызовах:

### linux x64 (system v amd64 abi)
```
rdi = указатель на данные
rsi = размер данных
rdx = байты паттерна
rcx = маска паттерна
r8  = длина паттерна
```

### windows x64 (microsoft x64 calling convention)
```
rcx = указатель на данные
rdx = размер данных
r8  = байты паттерна
r9  = маска паттерна
[rsp+0x28] = длина паттерна
```

## лицензия

public domain. используй как хочешь.

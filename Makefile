# makefile для сканнера паттернов
# поддерживает linux и кросс-компиляцию для windows

CC = gcc
CFLAGS = -Wall -Wextra -O2 -fPIC -I./include
LDFLAGS = 

# определить платформу
UNAME_S := $(shell uname -s)

# исходные файлы
COMMON_SRC = src/pattern_scanner.c

ifeq ($(UNAME_S),Linux)
    PLATFORM_SRC = src/pattern_scanner_linux.c
    ASM_SRC = src/asm/pattern_scan_linux_x64.asm
    ASM_OBJ = build/pattern_scan_linux_x64.o
    ASM_FLAGS = -f elf64
    TARGET = build/libpattern_scanner.so
    TEST_TARGET = build/test_scanner
else ifeq ($(OS),Windows_NT)
    PLATFORM_SRC = src/pattern_scanner_windows.c
    ASM_SRC = src/asm/pattern_scan_windows_x64.asm
    ASM_OBJ = build/pattern_scan_windows_x64.obj
    ASM_FLAGS = -f win64
    TARGET = build/pattern_scanner.dll
    TEST_TARGET = build/test_scanner.exe
endif

# объектные файлы
COMMON_OBJ = build/pattern_scanner.o
PLATFORM_OBJ = build/pattern_scanner_platform.o

.PHONY: all clean test directories

all: directories $(TARGET) static

directories:
	@mkdir -p build

# компиляция ассемблера (через nasm)
$(ASM_OBJ): $(ASM_SRC)
	@echo "ассемблирование $<..."
	nasm $(ASM_FLAGS) $< -o $@

# компиляция c - общая
build/pattern_scanner.o: src/pattern_scanner.c
	@echo "компиляция $<..."
	$(CC) $(CFLAGS) -c $< -o $@

# компиляция c - специфично для платформы (linux)
build/pattern_scanner_platform.o: src/pattern_scanner_linux.c
	@echo "компиляция $<..."
	$(CC) $(CFLAGS) -c $< -o $@

# общее правило для других c файлов
build/%.o: src/%.c
	@echo "компиляция $<..."
	$(CC) $(CFLAGS) -c $< -o $@

# shared library
$(TARGET): $(COMMON_OBJ) $(PLATFORM_OBJ) $(ASM_OBJ)
	@echo "сборка shared library $@..."
ifeq ($(UNAME_S),Linux)
	$(CC) -shared -o $@ $^ $(LDFLAGS)
else
	$(CC) -shared -o $@ $^ $(LDFLAGS) -Wl,--out-implib,build/libpattern_scanner.a
endif

# static library
static: directories $(COMMON_OBJ) $(PLATFORM_OBJ) $(ASM_OBJ)
	@echo "сборка static library..."
	ar rcs build/libpattern_scanner.a $(COMMON_OBJ) $(PLATFORM_OBJ) $(ASM_OBJ)

# тестовый исполняемый файл
test: directories $(COMMON_OBJ) $(PLATFORM_OBJ) $(ASM_OBJ) build/test_scanner.o
	@echo "сборка тестового исполняемого файла..."
	$(CC) -o build/test_scanner build/test_scanner.o $(COMMON_OBJ) $(PLATFORM_OBJ) $(ASM_OBJ)
	@echo "запуск тестов..."
	./build/test_scanner

build/test_scanner.o: examples/test_scanner.c
	$(CC) $(CFLAGS) -c $< -o $@

# кросс-компиляция для windows (из linux)
windows: directories
	@echo "кросс-компиляция для windows..."
	$(CC) -c $(CFLAGS) src/pattern_scanner.c -o build/pattern_scanner_win.o
	$(CC) -c $(CFLAGS) src/pattern_scanner_windows.c -o build/pattern_scanner_windows_win.o
	nasm -f win64 src/asm/pattern_scan_windows_x64.asm -o build/pattern_scan_windows_x64_win.obj
	$(CC) -shared -o build/pattern_scanner.dll \
		build/pattern_scanner_win.o \
		build/pattern_scanner_windows_win.o \
		build/pattern_scan_windows_x64_win.obj \
		-Wl,--out-implib,build/pattern_scanner.lib

# очистка
clean:
	@echo "очистка файлов сборки..."
	rm -rf build

# пример: сборка через mingw для windows
mingw:
	@echo "сборка через mingw..."
	x86_64-w64-mingw32-gcc $(CFLAGS) -c src/pattern_scanner.c -o build/pattern_scanner_mingw.o
	x86_64-w64-mingw32-gcc $(CFLAGS) -c src/pattern_scanner_windows.c -o build/pattern_scanner_windows_mingw.o
	x86_64-w64-mingw32-gcc -shared -o build/pattern_scanner_mingw.dll \
		build/pattern_scanner_mingw.o \
		build/pattern_scanner_windows_mingw.o

# debug сборка
debug: CFLAGS = -Wall -Wextra -g -O0 -I./include -DDEBUG
debug: all test

# установка (только linux)
install: $(TARGET)
	@echo "установка..."
	install -d /usr/local/lib
	install -d /usr/local/include
	install -m 644 $(TARGET) /usr/local/lib/
	install -m 644 include/pattern_scanner.h /usr/local/include/
	ldconfig

.PHONY: install

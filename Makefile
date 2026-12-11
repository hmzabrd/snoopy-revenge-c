# Build configuration for Snoopy's Revenge (Windows / MSYS2 GCC)
CC      := gcc
CFLAGS  := -Wall -Wextra -Werror -std=c11 -O2 -Iinclude
LDFLAGS := -lkernel32 -luser32 -lwinmm
SHELL   := cmd.exe

TARGET      := bin\snoopy.exe
TEST_TARGET := bin\test_snoopy.exe

GAME_SRCS := src\console.c src\audio.c src\level.c src\game.c src\save.c src\menu.c
CORE_SRCS := src\level.c src\game.c src\save.c
ALL_OBJS  := build\main.o build\console.o build\audio.o build\level.o build\game.o build\save.o build\menu.o
TEST_OBJS := build\test_game.o build\level.o build\game.o build\save.o build\console_stub.o

.PHONY: all test run clean dirs

all: dirs $(TARGET)

dirs:
	@if not exist bin mkdir bin
	@if not exist build mkdir build
	@if not exist saves mkdir saves

$(TARGET): $(ALL_OBJS)
	$(CC) $(CFLAGS) -o $@ $(ALL_OBJS) $(LDFLAGS)

build\main.o: src\main.c include\config.h include\types.h include\console.h include\menu.h
	$(CC) $(CFLAGS) -c src\main.c -o $@

build\console.o: src\console.c include\console.h include\audio.h include\level.h include\config.h include\types.h
	$(CC) $(CFLAGS) -c src\console.c -o $@

build\audio.o: src\audio.c include\audio.h
	$(CC) $(CFLAGS) -c src\audio.c -o $@

build\level.o: src\level.c include\level.h include\config.h include\types.h
	$(CC) $(CFLAGS) -c src\level.c -o $@

build\game.o: src\game.c include\game.h include\level.h include\console.h include\audio.h include\config.h include\types.h
	$(CC) $(CFLAGS) -c src\game.c -o $@

build\save.o: src\save.c include\save.h include\config.h include\types.h
	$(CC) $(CFLAGS) -c src\save.c -o $@

build\menu.o: src\menu.c include\menu.h include\game.h include\level.h include\save.h include\console.h include\audio.h include\config.h include\types.h
	$(CC) $(CFLAGS) -c src\menu.c -o $@

test: dirs $(TEST_TARGET)
	.\$(TEST_TARGET)

$(TEST_TARGET): $(TEST_OBJS)
	$(CC) $(CFLAGS) -o $@ $(TEST_OBJS) $(LDFLAGS)

build\test_game.o: tests\test_game.c include\config.h include\types.h include\level.h include\game.h include\save.h
	$(CC) $(CFLAGS) -c tests\test_game.c -o $@

build\console_stub.o: tests\console_stub.c include\console.h include\config.h include\types.h
	$(CC) $(CFLAGS) -c tests\console_stub.c -o $@

run: all
	.\$(TARGET)

clean:
	@if exist build rmdir /s /q build
	@if exist bin rmdir /s /q bin

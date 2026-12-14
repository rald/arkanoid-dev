CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra -s
TARGET = arkanoid
SRC = main.c
SDL2_ROOT ?= ../../SDL2

ifeq ($(OS),Windows_NT)
    EXE = $(TARGET).exe
    RM = del /Q
    ifneq ($(SDL2_ROOT),)
        CFLAGS += -I"$(SDL2_ROOT)/include" -I"$(SDL2_ROOT)/include/SDL2"
        LDFLAGS += -L"$(SDL2_ROOT)/lib"
    endif
    LDLIBS = -lmingw32 -lSDL2main -lSDL2 -mwindows
else
    EXE = $(TARGET)
    RM = rm -f
    CFLAGS += $(shell sdl2-config --cflags 2>/dev/null || pkg-config --cflags sdl2 2>/dev/null)
    LDLIBS = $(shell sdl2-config --libs 2>/dev/null || pkg-config --libs sdl2 2>/dev/null)
endif

all: $(EXE)

$(EXE): $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(EXE) $(LDFLAGS) $(LDLIBS)

run: $(EXE)
	./$(EXE)

clean:
	$(RM) $(EXE)

.PHONY: all run clean

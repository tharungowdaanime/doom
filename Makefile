CC      := gcc
CFLAGS  := -std=c17 -Wall -Wextra -Wpedantic -O2 $(shell pkg-config --cflags sdl3 2>/dev/null)
LDFLAGS := $(shell pkg-config --libs sdl3 2>/dev/null) -lm

SRC := src/main.c src/game.c
OUT := doom_raycaster

all: $(OUT)

$(OUT): $(SRC)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

clean:
	rm -f $(OUT)

.PHONY: all clean




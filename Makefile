CC := gcc
CFLAGS := -Wall -Wextra -O2 -std=c11 -m32 -static
BIN_DIR := bin

CMDS_SRC := $(wildcard cmds/*.c)
CMDS := $(patsubst cmds/%.c,$(BIN_DIR)/%,$(CMDS_SRC))

all: $(BIN_DIR) $(CMDS) bsh

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

bsh: main.c
	$(CC) $(CFLAGS) -o $(BIN_DIR)/bsh main.c

$(BIN_DIR)/%: cmds/%.c | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -rf $(BIN_DIR)

.PHONY: all clean

CC = gcc
CFLAGS = -Wall -Wextra -O2 -std=c11
TARGET = bsh
BIN_DIR = bin

CMDS_SRC := $(wildcard cmds/*.c)
CMDS := $(patsubst cmds/%.c,$(BIN_DIR)/%,$(CMDS_SRC))

OBJS = main.o

all: $(TARGET) $(CMDS)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

$(BIN_DIR)/%: cmds/%.c
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f $(TARGET) $(OBJS)
	rm -rf $(BIN_DIR)

install: all
	install -m 755 $(TARGET) /usr/local/bin/
	mkdir -p /usr/local/bin/cmds
	install -m 755 $(CMDS) /usr/local/bin/cmds/

.PHONY: all clean install

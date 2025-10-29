# Makefile
CC = gcc
CFLAGS = -Wall -Wextra -O2 -std=c11
TARGET = bsh
CMDS = cmds/echo cmds/ls cmds/pwd cmds/help cmds/version
OBJS = main.o

all: $(TARGET) $(CMDS)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

cmds/%: %.c
	@mkdir -p cmds
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f $(TARGET) $(OBJS)
	rm -rf cmds

install: all
	install -m 755 $(TARGET) /usr/local/bin/
	mkdir -p /usr/local/bin/cmds
	install -m 755 $(CMDS) /usr/local/bin/cmds/

.PHONY: all clean install

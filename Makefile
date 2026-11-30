CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra -std=c11
GTK_INC := $(shell pkg-config --cflags gtk4)
GTK_LIB := $(shell pkg-config --libs gtk4)

TARGET  := shacklan_cc
SRCS    := main.c protocol.c ui_dialogs.c
OBJS    := $(SRCS:.c=.o)
PREFIX  ?= /usr/local

.PHONY: all clean install uninstall

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(GTK_LIB)

%.o: %.c shacklan_cc.h
	$(CC) $(CFLAGS) $(GTK_INC) -c $< -o $@

install: $(TARGET)
	install -Dm755 $(TARGET) $(DESTDIR)$(PREFIX)/bin/$(TARGET)

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/$(TARGET)

clean:
	rm -f $(OBJS) $(TARGET) *~

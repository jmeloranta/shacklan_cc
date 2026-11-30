CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra -std=c11
GTK_INC := $(shell pkg-config --cflags gtk4)
GTK_LIB := $(shell pkg-config --libs gtk4)

TARGET  := shacklan_cc
PREFIX  ?= /usr/local

.PHONY: all clean install uninstall

all: $(TARGET)

$(TARGET): main.o protocol.o ui_dialogs.o
	$(CC) $(CFLAGS) -o $@ $^ $(GTK_LIB)

protocol.o: protocol.c protocol.h
	$(CC) $(CFLAGS) -c $< -o $@

main.o: main.c shacklan_cc.h protocol.h
	$(CC) $(CFLAGS) $(GTK_INC) -c $< -o $@

ui_dialogs.o: ui_dialogs.c shacklan_cc.h protocol.h
	$(CC) $(CFLAGS) $(GTK_INC) -c $< -o $@

install: $(TARGET)
	install -Dm755 $(TARGET) $(DESTDIR)$(PREFIX)/bin/$(TARGET)

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/$(TARGET)

clean:
	rm -f *.o $(TARGET) *~

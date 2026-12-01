CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra -std=c11
PKG_INC := $(shell pkg-config --cflags gtk4 libserialport)
PKG_LIB := $(shell pkg-config --libs gtk4 libserialport)

UNAME_S := $(shell uname -s)
ifeq ($(OS),Windows_NT)
    TARGET  := shacklan_cc.exe
    LDFLAGS += -mwindows
else ifeq ($(UNAME_S),Darwin)
    TARGET  := shacklan_cc
else
    TARGET  := shacklan_cc
endif

PREFIX  ?= /usr/local

.PHONY: all clean install uninstall

all: $(TARGET)

$(TARGET): main.o protocol.o ui_dialogs.o
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(PKG_LIB)

protocol.o: protocol.c protocol.h
	$(CC) $(CFLAGS) $(PKG_INC) -c $< -o $@

main.o: main.c shacklan_cc.h protocol.h
	$(CC) $(CFLAGS) $(PKG_INC) -c $< -o $@

ui_dialogs.o: ui_dialogs.c shacklan_cc.h protocol.h
	$(CC) $(CFLAGS) $(PKG_INC) -c $< -o $@

install: $(TARGET)
	mkdir -p $(DESTDIR)$(PREFIX)/bin
	install -m 755 $(TARGET) $(DESTDIR)$(PREFIX)/bin/$(TARGET)

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/$(TARGET)

clean:
	rm -f *.o $(TARGET) *~

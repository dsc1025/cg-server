CC ?= cc
PKG_CONFIG ?= pkg-config

CFLAGS ?= -Wall -Wextra

SOURCES := $(sort $(wildcard src/*.c))
HEADERS := $(wildcard src/*.h)
TARGET := bin/cg-server

.PHONY: all
all: $(TARGET)

$(TARGET): $(SOURCES) $(HEADERS) Makefile | bin
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c11 -pthread -Isrc $(shell $(PKG_CONFIG) --cflags mysqlclient) $(LDFLAGS) $(SOURCES) $(shell $(PKG_CONFIG) --libs mysqlclient) -lsqlite3 -llz4 -lyaml -lm $(LDLIBS) -o $@

bin:
	mkdir -p $@

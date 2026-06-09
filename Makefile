CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2 -Iinclude
LDFLAGS = -lws2_32
TARGET = dnsrelay.exe
SRC = src/main.c src/server.c src/dns_message.c src/host_table.c src/pending.c src/util.c

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $(SRC) $(LDFLAGS)

clean:
	-del /Q $(TARGET) 2>NUL

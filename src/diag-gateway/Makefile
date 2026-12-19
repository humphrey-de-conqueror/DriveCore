CC ?= gcc
CFLAGS ?= -Wall -Wextra -O2 -pthread
LDFLAGS ?= -pthread

all: diag-gateway

diag-gateway: main.c
	$(CC) $(CFLAGS) -o diag-gateway main.c $(LDFLAGS)

clean:
	rm -f diag-gateway

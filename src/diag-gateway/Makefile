CC ?= gcc
CFLAGS ?= -Wall -Wextra -O2

all: diag-gateway

diag-gateway: main.c
	$(CC) $(CFLAGS) -o diag-gateway main.c

clean:
	rm -f diag-gateway

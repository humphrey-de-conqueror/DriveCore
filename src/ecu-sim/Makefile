CC ?= gcc
CFLAGS ?= -Wall -Wextra -O2

all: ecu-sim

ecu-sim: main.c
	$(CC) $(CFLAGS) -o ecu-sim main.c

clean:
	rm -f ecu-sim

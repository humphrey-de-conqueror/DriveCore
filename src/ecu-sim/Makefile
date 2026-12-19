CC ?= gcc
CFLAGS ?= -Wall -Wextra -O2 -pthread
LDFLAGS ?= -pthread

all: ecu-sim

ecu-sim: main.c
	$(CC) $(CFLAGS) -o ecu-sim main.c $(LDFLAGS)

clean:
	rm -f ecu-sim

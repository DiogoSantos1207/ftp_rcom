CC = gcc
CFLAGS = -Wall -Wextra -O2

SRC = $(wildcard src/*.c)
HDR = $(wildcard src/*.h)

download: $(SRC) $(HDR)
	$(CC) $(CFLAGS) -o $@ $(SRC)

clean:
	rm -f download

.PHONY: clean

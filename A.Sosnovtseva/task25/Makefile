CC = gcc
CFLAGS = -Wall -Wextra -std=c99

.PHONY: all clean

all: t25

t25: t25.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< $(LDLIBS)

clean:
	rm -f t25
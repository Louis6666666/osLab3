CC=gcc
CFLAGS=-Wall -Wextra -Werror -pedantic -std=gnu17 -O2
LDFLAGS=-pthread

nyuenc: nyuenc.c
	$(CC) $(CFLAGS) -o nyuenc nyuenc.c $(LDFLAGS)

clean:
	rm -f nyuenc
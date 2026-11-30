CC     = cc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -g
ASAN_FLAGS = -fsanitize=address -fno-omit-frame-pointer

all: test_ht

test_ht: ht.c ht.h tests/test_ht.c
	$(CC) $(CFLAGS) -o test_ht ht.c tests/test_ht.c

test: test_ht
	./test_ht

# Builds a separate binary with AddressSanitizer for memory checking
test_ht_asan: ht.c ht.h tests/test_ht.c
	$(CC) $(CFLAGS) $(ASAN_FLAGS) -o test_ht_asan ht.c tests/test_ht.c

memcheck: test_ht_asan
	./test_ht_asan

clean:
	rm -f test_ht test_ht_asan

.PHONY: all test memcheck clean
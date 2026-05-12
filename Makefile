CC      = gcc
CFLAGS  = -std=c18 -Wall -Wextra -Wpedantic -Iinclude -Isrc -g

SRC     = src/cobs.c src/crc32_soft.c src/frame_codec.c
TEST    = test/test_frame_codec.c

.PHONY: test clean

test: $(SRC) $(TEST)
	$(CC) $(CFLAGS) $(SRC) $(TEST) -o test_runner
	./test_runner

clean:
	rm -f test_runner

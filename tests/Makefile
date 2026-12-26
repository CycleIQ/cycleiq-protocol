CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -pedantic

TEST_BINS := test_protocol test_link test_cmd test_cfg test_vectors
LIB_SRCS := $(wildcard ../src/*.c ../gen/*.c)
HEADERS := $(wildcard ../include/*.h ../src/*.h ../gen/*.h)

.PHONY: all run clean

all: $(TEST_BINS)

# As for consumers, only include/ is on the include path.
$(TEST_BINS): %: %.c $(LIB_SRCS) $(HEADERS)
	$(CC) $(CFLAGS) -I../include $(filter %.c,$^) -o $@

test_vectors: ../vectors/cycleiq_vectors.c ../vectors/cycleiq_vectors.h

run: $(TEST_BINS)
	./test_protocol
	./test_link
	./test_cmd
	./test_cfg
	./test_vectors

clean:
	rm -f $(TEST_BINS)

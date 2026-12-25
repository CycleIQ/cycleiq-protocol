CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -pedantic

TEST_BIN := test_protocol
SRCS := test_protocol.c $(wildcard ../src/*.c ../gen/*.c)
HEADERS := $(wildcard ../include/*.h ../gen/*.h)

.PHONY: all run clean

all: $(TEST_BIN)

# As for consumers, only include/ is on the include path.
$(TEST_BIN): $(SRCS) $(HEADERS)
	$(CC) $(CFLAGS) -I../include $(SRCS) -o $(TEST_BIN)

run: $(TEST_BIN)
	./$(TEST_BIN)

clean:
	rm -f $(TEST_BIN)

CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -pedantic

TEST_BIN := test_protocol

.PHONY: all run clean

all: $(TEST_BIN)

$(TEST_BIN): test_protocol.c ../src/cycleiq_protocol.c \
		../include/cycleiq_protocol.h ../gen/cycleiq_dbc.c ../gen/cycleiq_dbc.h
	$(CC) $(CFLAGS) -I../include -I../gen test_protocol.c \
		../src/cycleiq_protocol.c ../gen/cycleiq_dbc.c -o $(TEST_BIN)

run: $(TEST_BIN)
	./$(TEST_BIN)

clean:
	rm -f $(TEST_BIN)

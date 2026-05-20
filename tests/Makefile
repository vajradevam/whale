CC = gcc
CFLAGS = -Wall -Werror -Wextra -std=gnu11 -D_GNU_SOURCE -I../src -MMD -MP
LDLIBS = -lcap -lseccomp

SRC = ../src
TEST_SRCS = test_runner.c test_util.c test_config.c
SRC_OBJS = util.o config.o
TEST_OBJS = $(TEST_SRCS:.c=.o)
DEPS = $(SRC_OBJS:.o=.d) $(TEST_OBJS:.o=.d)
TARGET = test_runner

.PHONY: all clean check

all: $(TARGET)

$(TARGET): $(SRC_OBJS) $(TEST_OBJS)
	$(CC) $(CFLAGS) $^ $(LDLIBS) -o $@

util.o: $(SRC)/util.c $(SRC)/util.h
	$(CC) $(CFLAGS) -c $< -o $@

config.o: $(SRC)/config.c $(SRC)/config.h $(SRC)/util.h
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(SRC_OBJS) $(TEST_OBJS) $(DEPS) $(TARGET)

check: all
	./test_runner

-include $(DEPS)

CC = gcc
CFLAGS = -Wall -Werror -Wextra -std=gnu11 -D_GNU_SOURCE
CFLAGS += -O2 -flto
CFLAGS_DEBUG = -O0 -g -DDEBUG -fsanitize=address
LDLIBS = -lcap -lseccomp
LDFLAGS = -flto

SRC_DIR = src
OBJ_DIR = obj
TARGET = whale

SRCS = $(wildcard $(SRC_DIR)/*.c)
OBJS = $(patsubst $(SRC_DIR)/%.c, $(OBJ_DIR)/%.o, $(SRCS))
DEPS = $(OBJS:.o=.d)

.PHONY: all debug clean install uninstall

all: $(TARGET)

debug: CFLAGS = $(CFLAGS_DEBUG)
debug: LDFLAGS = -fsanitize=address
debug: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c | $(OBJ_DIR)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)

clean:
	rm -rf $(OBJ_DIR) $(TARGET)

install: $(TARGET)
	install -m 755 $(TARGET) /usr/local/bin/$(TARGET)

uninstall:
	rm -f /usr/local/bin/$(TARGET)

-include $(DEPS)

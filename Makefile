CC := gcc

CFLAGS_COMMON  := -std=c17 -Wall -Wextra -Werror -Wpedantic -Wshadow -Wconversion -I.
CFLAGS_DEBUG   := $(CFLAGS_COMMON) -g3 -O0 -DTARSKI_DEBUG
CFLAGS_ASAN    := $(CFLAGS_COMMON) -g3 -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -DTARSKI_DEBUG
CFLAGS_RELEASE := $(CFLAGS_COMMON) -O3 -DNDEBUG

BUILD_DIR := build
CORE_SRCS := core/arena.c core/intern.c core/sha256.c

.PHONY: all debug asan release clean

all: debug

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

debug: $(BUILD_DIR)
	$(CC) $(CFLAGS_DEBUG) $(CORE_SRCS) tests/test_core.c -o $(BUILD_DIR)/test_core
	./$(BUILD_DIR)/test_core

asan: $(BUILD_DIR)
	$(CC) $(CFLAGS_ASAN) $(CORE_SRCS) tests/test_core.c -o $(BUILD_DIR)/test_core
	./$(BUILD_DIR)/test_core

release: $(BUILD_DIR)
	$(CC) $(CFLAGS_RELEASE) $(CORE_SRCS) tests/test_core.c -o $(BUILD_DIR)/test_core
	./$(BUILD_DIR)/test_core

clean:
	rm -rf $(BUILD_DIR)
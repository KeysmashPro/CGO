MAKEFLAGS += --no-builtin-rules

CC    := $(shell command -v clang 2>/dev/null || echo gcc)
SRC_D := src
MODE  ?= release

ifeq ($(MODE),debug)
    BUILD_D := build/debug
    CFLAGS  := -O0 -Wall -Wextra -g3 -fsanitize=address,undefined -fno-omit-frame-pointer
    LDFLAGS := -fsanitize=address,undefined
else
    BUILD_D := build/release
    CFLAGS  := -O2 -flto -Wall -Wextra -pedantic
    LDFLAGS := -flto
endif

TARGET := $(BUILD_D)/executable
SRCS   := $(wildcard $(SRC_D)/*.c)
OBJS   := $(patsubst $(SRC_D)/%.c, $(BUILD_D)/%.o, $(SRCS))
DEPS   := $(OBJS:.o=.d)


.PHONY: build run debug debug_run clean

build: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILD_D)/%.o: $(SRC_D)/%.c | $(BUILD_D)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD_D):
	@mkdir -p $@

-include $(DEPS)

run: $(TARGET)
	@./$(TARGET)

debug:
	@$(MAKE) --no-print-directory MODE=debug build

debug_run:
	@$(MAKE) --no-print-directory MODE=debug run

clean:
	@rm -rf build


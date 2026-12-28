MAKEFLAGS += --no-builtin-rules

ifeq ($(origin CC),default)
    CC := $(shell command -v clang 2>/dev/null || command -v gcc 2>/dev/null || echo cc)
endif

SRC_D := src
MODE  ?= release


ifneq (,$(filter debug,$(MAKECMDGOALS)))
	MODE := debug
endif

ifeq ($(MODE),debug)
    BUILD_D := build/debug
    CFLAGS  := -O0 -Wall -Wextra -g3 -fsanitize=address,undefined -fno-omit-frame-pointer
    LDFLAGS := -fsanitize=address,undefined
else
    BUILD_D := build/release
    CFLAGS  := -O2 -flto
    LDFLAGS := -flto
endif

TARGET := $(BUILD_D)/executable
SRCS   := $(wildcard $(SRC_D)/*.c)
OBJS   := $(patsubst $(SRC_D)/%.c, $(BUILD_D)/%.o, $(SRCS))
DEPS   := $(OBJS:.o=.d)


.PHONY: build run debug clean

build: $(TARGET)
debug: $(TARGET)

run: $(TARGET)
	@./$(TARGET)

clean:
	@rm -rf build

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILD_D)/%.o: $(SRC_D)/%.c | $(BUILD_D)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD_D):
	@mkdir -p $@

-include $(DEPS)


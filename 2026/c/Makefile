CC     ?= cc
CFLAGS ?= -std=c17 -O2 -g -Wall -Wextra -fsanitize=address,undefined
LDLIBS ?= -lm

# every N.c becomes build/dayN
DAYS := $(patsubst %.c,build/day%,$(wildcard [0-9]*.c))

all: $(DAYS)

build/day%: %.c
	@mkdir -p build
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

clean:
	rm -rf build

.PHONY: all clean

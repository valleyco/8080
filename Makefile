PROJECTS := cpu-8080 emu-machine invaders console invaders-native

TOPTARGETS := all clean re

.PHONY: $(TOPTARGETS) $(PROJECTS)

$(TOPTARGETS): $(PROJECTS)

# LIBS_NAME_SUFFIX= -$(shell uname -m)-$(shell uname -s | tr [:upper:] [:lower:])

# GNU make's built-in CC is cc, so ?= never takes effect.
# Keep cc as the default so macOS uses Apple Clang.
ifeq ($(origin CC),default)
CC := cc
endif

# Identify the compiler from predefined macros. On macOS, gcc is often Apple Clang.
CC_PREDEF := $(shell $(CC) -dM -E -x c /dev/null)
ifneq ($(findstring __clang__,$(CC_PREDEF)),)
CC_FAMILY := clang
else
CC_FAMILY := gcc
endif

CFLAGS := -std=gnu17 -fPIC -g \
		-Wall -Wextra -Werror \
		-Wformat=2 -Wundef -Wcast-align -Wwrite-strings \
		-Wpointer-arith -Wredundant-decls -Wnested-externs \
		-Wvla -Walloca -Wdouble-promotion \
		-Wimplicit-fallthrough -Wnull-dereference \
		-fsanitize=undefined -fsanitize=float-divide-by-zero \
		-fno-sanitize-recover=all \
		-fno-sanitize=null -fno-sanitize=alignment

ifeq ($(CC_FAMILY),gcc)
	CFLAGS += -Walloc-zero
endif

LDLIBS :=

# Keep library builds ahead of the apps that link them.
invaders: cpu-8080 emu-machine
console: cpu-8080 emu-machine

$(PROJECTS):
	$(MAKE) -C $@ $(MAKECMDGOALS) LIBS_NAME_SUFFIX="$(LIBS_NAME_SUFFIX)" CFLAGS="$(CFLAGS)" CC=$(CC) LDLIBS="$(LDLIBS)"

# compiler flags:
#  -g     - this flag adds debugging information to the executable file
#  -Wall  - this flag is used to turn on most compiler warnings
ifeq ($(origin CC),default)
CC := cc
endif

TARGET = invaders

# LIBS_NAME_SUFFIX= $(shell uname -m)-$(shell uname -s | tr [:upper:] [:lower:])

override CFLAGS += -Isrc/ \
		-I../cpu-8080/src/ \
		-I../emu-machine/src/ \
		-Irom/ \
		 $(shell pkg-config --cflags gtk+-3.0 sdl2)

override LDLIBS += $(shell pkg-config --libs gtk+-3.0 sdl2)

DEPDIR := .deps

DEPFLAGS = -MT $@ -MMD -MP -MF $(DEPDIR)/$*.d

SRCS := $(wildcard src/*.c)

OBJS = $(SRCS:.c=.o)

.PHONY: all clean re

all: $(TARGET)

src/%.o: src/%.c $(DEPDIR)/%.d | $(DEPDIR)
	$(CC) $(DEPFLAGS) -c -o $@ $(CFLAGS) $<

src/invaders_glade.h: src/invaders.glade
	cd src && xxd -i invaders.glade invaders_glade.h

$(DEPDIR): ; @mkdir -p $@

EMU_LIBS = ../emu-machine/libemu-machine$(LIBS_NAME_SUFFIX).a
EMU_LIBS += ../cpu-8080/libemu-cpu-8080$(LIBS_NAME_SUFFIX).a

$(OBJS): | src/invaders_glade.h rom/invaders.rom.h

$(TARGET): rom/invaders.rom.h src/invaders_glade.h $(EMU_LIBS) $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $(TARGET) $(OBJS) $(EMU_LIBS) $(LDLIBS)

$(EMU_LIBS):
	@echo "missing $@: build cpu-8080 and emu-machine first" >&2
	@exit 1

DEPFILES := $(SRCS:src/%.c=$(DEPDIR)/%.d)

$(DEPFILES):

include $(wildcard $(DEPFILES))

rom/invaders.rom.h:
	$(MAKE) -C rom

clean:
	$(RM) -fr $(TARGET) $(OBJS) $(DEPDIR) src/.deps src/*.o

re:
	$(MAKE) clean
	$(MAKE) all

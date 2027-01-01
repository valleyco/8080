# compiler flags:
#  -g     - this flag adds debugging information to the executable file
#  -Wall  - this flag is used to turn on most compiler warnings
ifeq ($(origin CC),default)
CC := cc
endif

LIBRARY = emu-machine

NAME    :=  lib$(LIBRARY)$(LIBS_NAME_SUFFIX)

TARGET   :=  $(NAME).a

override CFLAGS += -Isrc/ -Iwav/ -I../cpu-8080/src/

LIBS :=

LDFLAGS :=  -L.

SRCS := $(wildcard src/*.c)

OBJS = $(SRCS:.c=.o)

DEPDIR := .deps

DEPFLAGS = -MT $@ -MMD -MP -MF $(DEPDIR)/$*.d

.PHONY: all clean re

all: $(TARGET)

src/%.o: src/%.c $(DEPDIR)/%.d | $(DEPDIR) wav/sound_data.h wav/sound_data_len.h
	$(CC) $(DEPFLAGS) -c -o $@ $(CFLAGS) $<

wav/sound_data.h:
	$(MAKE) -C wav

wav/sound_data_len.h: wav/sound_data.h
	$(MAKE) -C wav

$(DEPDIR): ; @mkdir -p $@

$(TARGET): $(OBJS)
	$(AR) $(ARFLAGS) $@ $^

DEPFILES := $(SRCS:src/%.c=$(DEPDIR)/%.d)

$(DEPFILES):

include $(wildcard $(DEPFILES))

clean:
	$(RM) -fr $(TARGET) $(OBJS) $(DEPDIR) src/.deps
	$(MAKE) -C wav clean

re:
	$(MAKE) clean
	$(MAKE) all

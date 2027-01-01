# compiler flags:
#  -g     - this flag adds debugging information to the executable file
#  -Wall  - this flag is used to turn on most compiler warnings
ifeq ($(origin CC),default)
CC := cc
endif

.PHONY: all test clean re

LIBRARY = emu-cpu-8080

NAME    :=  lib$(LIBRARY)$(LIBS_NAME_SUFFIX)
SNAME   :=  $(NAME).a
DNAME   :=  $(NAME).so

LDFLAGS :=  -L.

SRCS := $(wildcard src/*.c)

OBJS = $(SRCS:.c=.o)

DEPDIR = .deps

DEPFLAGS = -MT $@ -MMD -MP -MF $(DEPDIR)/$*.d

all: $(SNAME) $(DNAME) test

src/%.o: src/%.c $(DEPDIR)/%.d | $(DEPDIR)
	$(CC) $(DEPFLAGS) -c -o $@ $(CFLAGS) $<

$(DEPDIR): ; @mkdir -p $@

$(SNAME): $(OBJS)
	$(AR) $(ARFLAGS) $@ $^

$(DNAME): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -shared $^ -o $@ $(LDLIBS)

DEPFILES := $(SRCS:src/%.c=$(DEPDIR)/%.d)

$(DEPFILES):

include $(wildcard $(DEPFILES))

clean:
	$(RM) -fr $(SNAME) $(DNAME) $(OBJS) $(DEPDIR) src/.deps
	$(MAKE) -C test clean

re:
	$(MAKE) clean
	$(MAKE) all

test: $(DNAME)
	$(MAKE) -C test CPULIB=../$(DNAME)

# compiler flags:
#  -g     - this flag adds debugging information to the executable file
#  -Wall  - this flag is used to turn on most compiler warnings
ifeq ($(origin CC),default)
CC := cc
endif

override CFLAGS += -Isrc/ -I../cpu-8080/src/ -I../emu-machine/src/

EMU_LIBS = ../emu-machine/libemu-machine$(LIBS_NAME_SUFFIX).a
EMU_LIBS += ../cpu-8080/libemu-cpu-8080$(LIBS_NAME_SUFFIX).a

CFILES := $(wildcard src/*.c)

OBJS = $(CFILES:.c=.o)

DEPDIR = .deps

DEPFLAGS = -MT $@ -MMD -MP -MF $(DEPDIR)/$*.d

# The build target
TARGET = console

.PHONY: all clean re

all: $(TARGET)

src/%.o: src/%.c $(DEPDIR)/%.d | $(DEPDIR)
	$(CC) $(DEPFLAGS) -c -o $@ $(CFLAGS) $<

$(DEPDIR): ; @mkdir -p $@

src/%.s19: src/%.asm
	cd src && asmx -C 8080 -s19 -e -c -l -- $(<F) > $(@F)

src/diag.s19: src/page0.s19 src/diag-bdos.s19 src/cpudiag.s19
	cat $^ > $@

src/test-bdos-image.s19: src/page0.s19 src/diag-bdos.s19 src/test-bdos.s19
	cat $^ > $@

$(TARGET): $(OBJS) src/diag.s19 $(EMU_LIBS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS) $(EMU_LIBS) $(LDLIBS)

$(EMU_LIBS):
	@echo "missing $@: build cpu-8080 and emu-machine first" >&2
	@exit 1

DEPFILES := $(CFILES:src/%.c=$(DEPDIR)/%.d)

$(DEPFILES):

include $(wildcard $(DEPFILES))

clean:
	$(RM) -f $(TARGET) src/console $(OBJS) src/*.o src/*.bin src/*.lst src/*.s19
	$(RM) -fr $(DEPDIR) src/.deps

re:
	$(MAKE) clean
	$(MAKE) all

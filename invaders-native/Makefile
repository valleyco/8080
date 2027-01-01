# GNU make's built-in CC is cc, so ?= never takes effect.
# Keep cc as the default so macOS uses Apple Clang.
ifeq ($(origin CC),default)
CC := cc
endif
CFLAGS ?= -std=gnu17 -fPIC -g \
	-Wall -Wextra -Werror \
	-Wformat=2 -Wundef -Wcast-align -Wwrite-strings \
	-Wpointer-arith -Wredundant-decls -Wnested-externs \
	-Wvla -Walloca -Wdouble-promotion \
	-Wimplicit-fallthrough -Wnull-dereference \
	-fsanitize=undefined -fsanitize=float-divide-by-zero \
	-fno-sanitize-recover=all \
	-fno-sanitize=null -fno-sanitize=alignment
CPPFLAGS += -Isrc -Iassets/sprites/generated -Iassets/font/generated -I../emu-machine/src

GTK_CFLAGS := $(shell pkg-config --cflags gtk+-3.0 2>/dev/null)
GTK_LIBS := $(shell pkg-config --libs gtk+-3.0 2>/dev/null)

CORE_SRCS := src/render.c src/display.c src/alien_sprite.c src/scene_attract.c src/scene_demo.c \
	src/demo.c src/shields.c src/rack.c src/saucer.c src/player.c src/shot.c src/score.c \
	src/alien_shot.c src/game.c \
	assets/sprites/generated/sprites.c assets/font/generated/font_rom.c
CORE_OBJS := $(CORE_SRCS:.c=.o)

TEST_SRC := tools/render_scene_test.c
TEST_OBJ := tools/render_scene_test.o

GTK_VIEW_SRCS := src/main.c src/gtk_view.c src/keyboard.c
GTK_VIEW_OBJS := $(GTK_VIEW_SRCS:.c=.o) emu-keyboard.o

ALL_OBJS := $(CORE_OBJS) $(TEST_OBJ) $(GTK_VIEW_OBJS)

DEPDIR := .deps

.PHONY: all assets render-test gtk clean re

all: render-scene-test invaders-native

assets:
	python3 tools/extract_sprites.py
	python3 tools/extract_font.py

assets/sprites/generated/sprites.c assets/sprites/generated/sprites.h: tools/extract_sprites.py invaders.asm
	python3 tools/extract_sprites.py

assets/font/generated/font_rom.c assets/font/generated/font_rom.h: tools/extract_font.py
	python3 tools/extract_font.py

$(CORE_OBJS) $(TEST_OBJ): | assets/sprites/generated/sprites.h assets/font/generated/font_rom.h

$(DEPDIR):
	mkdir -p $@

src/%.o: src/%.c | $(DEPDIR)
	@mkdir -p $(dir $(DEPDIR)/$@)
	$(CC) $(CFLAGS) $(CPPFLAGS) $(EXTRA_CFLAGS) -MMD -MP -MF $(DEPDIR)/$(@:.o=.d) -c -o $@ $<

assets/sprites/generated/%.o: assets/sprites/generated/%.c | $(DEPDIR)
	@mkdir -p $(dir $(DEPDIR)/$@)
	$(CC) $(CFLAGS) $(CPPFLAGS) -MMD -MP -MF $(DEPDIR)/$(@:.o=.d) -c -o $@ $<

assets/font/generated/%.o: assets/font/generated/%.c | $(DEPDIR)
	@mkdir -p $(dir $(DEPDIR)/$@)
	$(CC) $(CFLAGS) $(CPPFLAGS) -MMD -MP -MF $(DEPDIR)/$(@:.o=.d) -c -o $@ $<

tools/render_scene_test.o: tools/render_scene_test.c | $(DEPDIR)
	@mkdir -p $(dir $(DEPDIR)/$@)
	$(CC) $(CFLAGS) $(CPPFLAGS) $(if $(GTK_LIBS),-DHAVE_GTK $(GTK_CFLAGS),) -MMD -MP -MF $(DEPDIR)/$(@:.o=.d) -c -o $@ $<

src/main.o src/gtk_view.o src/keyboard.o: EXTRA_CFLAGS := $(GTK_CFLAGS)

render-scene-test: $(CORE_OBJS) $(TEST_OBJ)
	$(CC) $(CFLAGS) -o $@ $(CORE_OBJS) $(TEST_OBJ) $(GTK_LIBS) -lm

emu-keyboard.o: ../emu-machine/src/emu-keyboard.c | $(DEPDIR)
	$(CC) $(CFLAGS) -I../emu-machine/src -MMD -MP -MF $(DEPDIR)/emu-keyboard.d -c -o $@ $<

invaders-native: $(CORE_OBJS) $(GTK_VIEW_OBJS)
	$(CC) $(CFLAGS) -o $@ $(CORE_OBJS) $(GTK_VIEW_OBJS) $(GTK_LIBS) -lm

gtk: invaders-native
	./invaders-native

render-test: render-scene-test
	./render-scene-test -o out

-include $(ALL_OBJS:%.o=$(DEPDIR)/%.d)

clean:
	$(RM) -f $(ALL_OBJS) render-scene-test invaders-native
	$(RM) -f src/*.o tools/*.o assets/sprites/generated/*.o assets/font/generated/*.o
	$(RM) -fr $(DEPDIR)

re:
	$(MAKE) clean
	$(MAKE) all

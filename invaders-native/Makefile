CC ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2 -g
CPPFLAGS += -Isrc -Iassets/sprites/generated -Iassets/font/generated -I../emu-machine/src

GTK_CFLAGS := $(shell pkg-config --cflags gtk+-3.0 2>/dev/null)
GTK_LIBS := $(shell pkg-config --libs gtk+-3.0 2>/dev/null)

CORE_SRCS := src/render.c src/display.c src/alien_sprite.c src/scene_attract.c src/scene_demo.c \
	src/rack.c src/saucer.c src/player.c src/shot.c src/alien_shot.c assets/sprites/generated/sprites.c assets/font/generated/font_rom.c
CORE_OBJS := $(CORE_SRCS:.c=.o)

TEST_SRC := tools/render_scene_test.c
TEST_OBJ := tools/render_scene_test.o

GTK_VIEW_SRCS := src/main.c src/gtk_view.c src/keyboard.c
GTK_VIEW_OBJS := $(GTK_VIEW_SRCS:.c=.o) emu-keyboard.o

.PHONY: all assets render-test gtk clean

all: render-scene-test invaders-native

assets:
	python3 tools/extract_sprites.py
	python3 tools/extract_font.py

assets/sprites/generated/sprites.c assets/sprites/generated/sprites.h: tools/extract_sprites.py invaders.asm
	python3 tools/extract_sprites.py

assets/font/generated/font_rom.c assets/font/generated/font_rom.h: tools/extract_font.py
	python3 tools/extract_font.py

$(CORE_OBJS) $(TEST_OBJ): | assets/sprites/generated/sprites.h assets/font/generated/font_rom.h

src/%.o: src/%.c
	$(CC) $(CFLAGS) $(CPPFLAGS) -c -o $@ $<

assets/sprites/generated/%.o: assets/sprites/generated/%.c
	$(CC) $(CFLAGS) $(CPPFLAGS) -c -o $@ $<

assets/font/generated/%.o: assets/font/generated/%.c
	$(CC) $(CFLAGS) $(CPPFLAGS) -c -o $@ $<

tools/render_scene_test.o: tools/render_scene_test.c
	$(CC) $(CFLAGS) $(CPPFLAGS) $(if $(GTK_LIBS),-DHAVE_GTK $(GTK_CFLAGS),) -c -o $@ $<

render-scene-test: $(CORE_OBJS) $(TEST_OBJ)
	$(CC) $(CFLAGS) -o $@ $(CORE_OBJS) $(TEST_OBJ) $(GTK_LIBS) -lm

src/main.o: src/main.c
	$(CC) $(CFLAGS) $(CPPFLAGS) $(GTK_CFLAGS) -c -o $@ $<

src/gtk_view.o: src/gtk_view.c
	$(CC) $(CFLAGS) $(CPPFLAGS) $(GTK_CFLAGS) -c -o $@ $<

src/keyboard.o: src/keyboard.c
	$(CC) $(CFLAGS) $(CPPFLAGS) $(GTK_CFLAGS) -c -o $@ $<

emu-keyboard.o: ../emu-machine/src/emu-keyboard.c
	$(CC) $(CFLAGS) -I../emu-machine/src -c -o $@ $<

invaders-native: $(CORE_OBJS) $(GTK_VIEW_OBJS)
	$(CC) $(CFLAGS) -o $@ $(CORE_OBJS) $(GTK_VIEW_OBJS) $(GTK_LIBS) -lm

gtk: invaders-native
	./invaders-native

render-test: render-scene-test
	./render-scene-test -o out

clean:
	rm -f $(CORE_OBJS) $(TEST_OBJ) $(GTK_VIEW_OBJS) emu-keyboard.o render-scene-test invaders-native
	rm -f src/*.o tools/*.o assets/sprites/generated/*.o assets/font/generated/*.o

#pragma once

/* Same GDK map as invaders/src/keyboard.c. Returns an emu-keyboard KEY_* id, or 0. */
int keyboard_translate(int keyval);

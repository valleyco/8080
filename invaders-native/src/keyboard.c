#include "keyboard.h"

#include <gdk/gdk.h>

#include "emu-keyboard.h"

/* Copied from invaders/src/keyboard.c. */
static const struct {
    int key;
    int si_key;
} emu_keyboard_map[] = {
    {GDK_KEY_Left, KEY_P1_LEFT},
    {GDK_KEY_Z, KEY_P1_LEFT},
    {GDK_KEY_z, KEY_P1_LEFT},

    {GDK_KEY_X, KEY_P1_SHOT},
    {GDK_KEY_x, KEY_P1_SHOT},
    {GDK_KEY_space, KEY_P1_SHOT},

    {GDK_KEY_Right, KEY_P1_RIGHT},
    {GDK_KEY_C, KEY_P1_RIGHT},
    {GDK_KEY_c, KEY_P1_RIGHT},

    {GDK_KEY_less, KEY_P2_LEFT},
    {GDK_KEY_comma, KEY_P2_LEFT},

    {GDK_KEY_greater, KEY_P2_SHOT},
    {GDK_KEY_period, KEY_P2_SHOT},

    {GDK_KEY_question, KEY_P2_RIGHT},
    {GDK_KEY_slash, KEY_P2_RIGHT},

    {GDK_KEY_1, KEY_P1_START},
    {GDK_KEY_2, KEY_P2_START},
    {GDK_KEY_I, KEY_CREDIT},
    {GDK_KEY_i, KEY_CREDIT},
    {0, 0},
};

int keyboard_translate(int keyval)
{
    for (int i = 0; emu_keyboard_map[i].key; i++) {
        if (emu_keyboard_map[i].key == keyval) {
            return emu_keyboard_map[i].si_key;
        }
    }
    return 0;
}

#pragma once

#include <stdint.h>

typedef void (*GtkViewTick)(void *user);
typedef void (*GtkViewKey)(void *user, int keyval, int pressed);

/* Show one RGB frame. width/height are the unscaled image size.
 * scale is an integer pixel zoom.
 * snapshot_path, if set, writes the drawn window image as PNG on the first draw.
 * tick, if set, is called at 60 Hz and must refresh rgb before the next paint.
 * key, if set, receives GDK key press and release events. */
int gtk_view_show(int argc, char **argv, uint32_t *rgb, int width, int height,
                  int scale, const char *snapshot_path, GtkViewTick tick, GtkViewKey key,
                  void *user);

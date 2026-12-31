#include "gtk_view.h"

#include <gtk/gtk.h>


static uint32_t *g_rgb;
static int g_width;
static int g_height;
static int g_scale = 2;
static const char *g_snapshot_path;
static int g_snapshot_done;
static GtkViewTick g_tick;
static GtkViewKey g_key;
static void *g_tick_user;
static GtkWidget *g_area;
static gint64 g_next_tick_us;

static void paint_frame(cairo_t *cr)
{
    int scale = g_scale;
    for (int y = 0; y < g_height; y++) {
        for (int x = 0; x < g_width; x++) {
            uint32_t p = g_rgb[y * g_width + x];
            cairo_set_source_rgb(cr,
                                 ((p >> 0) & 0xFF) / 255.0,
                                 ((p >> 8) & 0xFF) / 255.0,
                                 ((p >> 16) & 0xFF) / 255.0);
            cairo_rectangle(cr, x * scale, y * scale, scale, scale);
            cairo_fill(cr);
        }
    }
}

static void write_snapshot(void)
{
    if (!g_snapshot_path || g_snapshot_done) {
        return;
    }
    int w = g_width * g_scale;
    int h = g_height * g_scale;
    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_RGB24, w, h);
    cairo_t *cr = cairo_create(surface);
    paint_frame(cr);
    cairo_destroy(cr);
    cairo_surface_write_to_png(surface, g_snapshot_path);
    cairo_surface_destroy(surface);
    g_snapshot_done = 1;
}

static gboolean on_draw(GtkWidget *widget, cairo_t *cr, gpointer data)
{
    (void)widget;
    (void)data;
    paint_frame(cr);
    write_snapshot();
    return FALSE;
}

static gboolean on_tick(gpointer data)
{
    (void)data;
    if (!g_tick || !g_area) {
        return G_SOURCE_REMOVE;
    }
    gint64 now = g_get_monotonic_time();
    /* 1/60 s per alien step, matching ScanLine224 DrawAlien + ScanLine96 CursorNextAlien. */
    while (now >= g_next_tick_us) {
        g_tick(g_tick_user);
        g_next_tick_us += 1000000 / 60;
    }
    gtk_widget_queue_draw(g_area);
    return G_SOURCE_CONTINUE;
}

static gboolean on_key(GtkWidget *widget, GdkEventKey *event, gpointer data)
{
    (void)widget;
    (void)data;
    if (!g_key) {
        return FALSE;
    }
    if (event->type != GDK_KEY_PRESS && event->type != GDK_KEY_RELEASE) {
        return FALSE;
    }
    g_key(g_tick_user, (int)event->keyval, event->type == GDK_KEY_PRESS);
    return TRUE;
}

int gtk_view_show(int argc, char **argv, uint32_t *rgb, int width, int height,
                  int scale, const char *snapshot_path, GtkViewTick tick, GtkViewKey key,
                  void *user)
{
    if (!rgb || width < 1 || height < 1 || scale < 1) {
        return 1;
    }
    g_rgb = rgb;
    g_width = width;
    g_height = height;
    g_scale = scale;
    g_snapshot_path = snapshot_path;
    g_snapshot_done = 0;
    g_tick = tick;
    g_key = key;
    g_tick_user = user;
    g_area = NULL;

    gtk_init(&argc, &argv);
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), "invaders-native scene_attract");
    gtk_window_set_default_size(GTK_WINDOW(win), width * scale, height * scale);

    GtkWidget *area = gtk_drawing_area_new();
    gtk_widget_set_size_request(area, width * scale, height * scale);
    gtk_container_add(GTK_CONTAINER(win), area);
    g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(area, "draw", G_CALLBACK(on_draw), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key), NULL);
    g_signal_connect(win, "key-release-event", G_CALLBACK(on_key), NULL);
    gtk_widget_add_events(win, GDK_KEY_PRESS_MASK | GDK_KEY_RELEASE_MASK);
    gtk_widget_show_all(win);
    g_area = area;
    if (g_tick) {
        g_next_tick_us = g_get_monotonic_time() + 1000000 / 60;
        g_timeout_add(8, on_tick, NULL);
    }
    gtk_main();
    return 0;
}

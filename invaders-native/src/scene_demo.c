#include "scene_demo.h"

#include "font_rom.h"
#include "screen.h"

static void fill_black(uint32_t *rgb, int w, int h)
{
    for (int i = 0; i < w * h; i++) {
        rgb[i] = PIXEL_BLACK;
    }
}

static int row_visible_lit(const uint8_t *row, int bytes_per_row, int width_px)
{
    int n = 0;
    for (int col = 0; col < bytes_per_row; col++) {
        uint8_t bits = row[col];
        for (int bit = 0; bit < 8; bit++) {
            int x = col * 8 + bit;
            if (x < width_px && (bits & (1u << bit))) {
                n++;
            }
        }
    }
    return n;
}

static int sprite_rows(const Sprite *spr)
{
    int rows = spr->height_px;
    if (spr->bytes_per_row == 0) {
        return 0;
    }
    int have = (int)(spr->byte_count / spr->bytes_per_row);
    return have < rows ? have : rows;
}

int demo_sprite_visible_lit(const Sprite *spr)
{
    int n = 0;
    int rows = sprite_rows(spr);
    for (int row = 0; row < rows; row++) {
        n += row_visible_lit(spr->data + row * spr->bytes_per_row,
                             spr->bytes_per_row, spr->width_px);
    }
    return n;
}

int demo_glyph_lit(const uint8_t glyph[8])
{
    return row_visible_lit(glyph, 1, 8) +
           row_visible_lit(glyph + 1, 1, 8) +
           row_visible_lit(glyph + 2, 1, 8) +
           row_visible_lit(glyph + 3, 1, 8) +
           row_visible_lit(glyph + 4, 1, 8) +
           row_visible_lit(glyph + 5, 1, 8) +
           row_visible_lit(glyph + 6, 1, 8) +
           row_visible_lit(glyph + 7, 1, 8);
}

static void blit_bits(uint32_t *rgb, int canvas_w, int x0, int y0, int scale,
                      const uint8_t *data, int height, int bytes_per_row, int width_px)
{
    for (int row = 0; row < height; row++) {
        const uint8_t *src = data + row * bytes_per_row;
        for (int col = 0; col < bytes_per_row; col++) {
            uint8_t bits = src[col];
            for (int bit = 0; bit < 8; bit++) {
                int x = col * 8 + bit;
                if (x >= width_px || !(bits & (1u << bit))) {
                    continue;
                }
                for (int sy = 0; sy < scale; sy++) {
                    for (int sx = 0; sx < scale; sx++) {
                        int px = x0 + x * scale + sx;
                        int py = y0 + row * scale + sy;
                        rgb[py * canvas_w + px] = PIXEL_WHITE;
                    }
                }
            }
        }
    }
}

void demo_draw_font_sheet(uint32_t *rgb)
{
    fill_black(rgb, DEMO_FONT_WIDTH, DEMO_FONT_HEIGHT);
    for (int code = 0; code < FONT_GLYPH_COUNT; code++) {
        int col = code % DEMO_FONT_COLS;
        int row = code / DEMO_FONT_COLS;
        int x = DEMO_MARGIN + col * DEMO_FONT_CELL;
        int y = DEMO_MARGIN + row * DEMO_FONT_CELL;
        blit_bits(rgb, DEMO_FONT_WIDTH, x, y, DEMO_SCALE,
                  font_glyphs[code], 8, 1, 8);
    }
}

void demo_draw_sprite_sheet(uint32_t *rgb)
{
    fill_black(rgb, DEMO_SPRITE_SHEET_WIDTH, DEMO_SPRITE_SHEET_HEIGHT);
    for (size_t i = 0; i < sprite_catalog_count; i++) {
        const Sprite *spr = &sprite_catalog[i];
        int col = (int)(i % DEMO_SPRITE_COLS);
        int row = (int)(i / DEMO_SPRITE_COLS);
        int x = DEMO_MARGIN + col * DEMO_SPRITE_CELL_W;
        int y = DEMO_MARGIN + row * DEMO_SPRITE_CELL_H;
        blit_bits(rgb, DEMO_SPRITE_SHEET_WIDTH, x, y, DEMO_SCALE,
                  spr->data, sprite_rows(spr), spr->bytes_per_row, spr->width_px);
    }
}

void demo_draw_sprite_image(const Sprite *spr, uint32_t *rgb, int *w, int *h)
{
    *w = spr->width_px * DEMO_SPRITE_IMAGE_SCALE + DEMO_MARGIN * 2;
    *h = sprite_rows(spr) * DEMO_SPRITE_IMAGE_SCALE + DEMO_MARGIN * 2;
    fill_black(rgb, *w, *h);
    blit_bits(rgb, *w, DEMO_MARGIN, DEMO_MARGIN, DEMO_SPRITE_IMAGE_SCALE,
              spr->data, sprite_rows(spr), spr->bytes_per_row, spr->width_px);
}

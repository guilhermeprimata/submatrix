/* SUBMATRIX - Propellerhead Reason 240x240 RGB565 Graphics Primitives (zero trig, zero heap) */
#include "smx/ui.h"
#include <string.h>

/* Compact 5x7 uppercase + digit + symbol bitmap font (ASCII 32..95) */
static const uint8_t k_font5x7[64][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x14,0x08,0x3E,0x08,0x14},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},{0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},{0x00,0x56,0x36,0x00,0x00},
    {0x08,0x14,0x22,0x41,0x00},{0x14,0x14,0x14,0x14,0x14},{0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x51,0x09,0x06},
    {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},
    {0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},{0x00,0x7F,0x41,0x41,0x00},
    {0x02,0x04,0x08,0x10,0x20},{0x00,0x41,0x41,0x7F,0x00},{0x04,0x02,0x01,0x02,0x04},{0x40,0x40,0x40,0x40,0x40}
};

/* 64-point unit circle Q7 starting at 12 o'clock clockwise (idx 40 = -135 deg, 0 = 0 deg, 24 = +135 deg) */
static const int8_t k_cx[64] = {
      0,  12,  25,  37,  49,  60,  71,  81,  90,  98, 106, 112, 117, 122, 125, 127,
    127, 127, 125, 122, 117, 112, 106,  98,  90,  81,  71,  60,  49,  37,  25,  12,
      0, -12, -25, -37, -49, -60, -71, -81, -90, -98,-106,-112,-117,-122,-125,-127,
   -127,-127,-125,-122,-117,-112,-106, -98, -90, -81, -71, -60, -49, -37, -25, -12
};
static const int8_t k_cy[64] = {
   -127,-127,-125,-122,-117,-112,-106, -98, -90, -81, -71, -60, -49, -37, -25, -12,
      0,  12,  25,  37,  49,  60,  71,  81,  90,  98, 106, 112, 117, 122, 125, 127,
    127, 127, 125, 122, 117, 112, 106,  98,  90,  81,  71,  60,  49,  37,  25,  12,
      0, -12, -25, -37, -49, -60, -71, -81, -90, -98,-106,-112,-117,-122,-125,-127
};

void smx_gfx_init(smx_gfx_t *g, uint16_t *fb)
{
    if (!g) return;
    g->fb = fb;
    g->dirty = false;
    g->dx0 = SMX_UI_W; g->dy0 = SMX_UI_H;
    g->dx1 = 0u;       g->dy1 = 0u;
}

void smx_gfx_clear_dirty(smx_gfx_t *g)
{
    if (!g) return;
    g->dirty = false;
    g->dx0 = SMX_UI_W; g->dy0 = SMX_UI_H;
    g->dx1 = 0u;       g->dy1 = 0u;
}

void smx_gfx_mark_dirty(smx_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    if (!g || w == 0u || h == 0u || x >= SMX_UI_W || y >= SMX_UI_H) return;
    uint16_t x1 = (uint16_t)((x + w > SMX_UI_W) ? SMX_UI_W : (x + w));
    uint16_t y1 = (uint16_t)((y + h > SMX_UI_H) ? SMX_UI_H : (y + h));
    if (!g->dirty) {
        g->dirty = true; g->dx0 = x; g->dy0 = y; g->dx1 = x1; g->dy1 = y1;
    } else {
        if (x  < g->dx0) g->dx0 = x;
        if (y  < g->dy0) g->dy0 = y;
        if (x1 > g->dx1) g->dx1 = x1;
        if (y1 > g->dy1) g->dy1 = y1;
    }
}

void smx_gfx_put_pixel(smx_gfx_t *g, int x, int y, uint16_t c)
{
    if (!g || !g->fb || x < 0 || y < 0 || x >= (int)SMX_UI_W || y >= (int)SMX_UI_H) return;
    g->fb[(uint32_t)y * SMX_UI_W + (uint32_t)x] = c;
    smx_gfx_mark_dirty(g, (uint16_t)x, (uint16_t)y, 1u, 1u);
}

void smx_gfx_fill_rect(smx_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t c)
{
    if (!g || !g->fb || w == 0u || h == 0u || x >= SMX_UI_W || y >= SMX_UI_H) return;
    if ((uint32_t)x + w > SMX_UI_W) w = (uint16_t)(SMX_UI_W - x);
    if ((uint32_t)y + h > SMX_UI_H) h = (uint16_t)(SMX_UI_H - y);
    for (uint16_t r = 0u; r < h; ++r) {
        uint16_t *row = &g->fb[(uint32_t)(y + r) * SMX_UI_W + x];
        for (uint16_t k = 0u; k < w; ++k) row[k] = c;
    }
    smx_gfx_mark_dirty(g, x, y, w, h);
}

void smx_gfx_draw_rect(smx_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t c)
{
    if (w == 0u || h == 0u) return;
    smx_gfx_fill_rect(g, x, y, w, 1u, c);
    if (h > 1u) smx_gfx_fill_rect(g, x, (uint16_t)(y + h - 1u), w, 1u, c);
    if (h > 2u) {
        smx_gfx_fill_rect(g, x, (uint16_t)(y + 1u), 1u, (uint16_t)(h - 2u), c);
        if (w > 1u) smx_gfx_fill_rect(g, (uint16_t)(x + w - 1u), (uint16_t)(y + 1u), 1u, (uint16_t)(h - 2u), c);
    }
}

void smx_gfx_draw_line(smx_gfx_t *g, int x0, int y0, int x1, int y1, uint16_t c)
{
    int dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int sx = (x0 < x1) ? 1 : -1;
    int dy = -((y1 > y0) ? (y1 - y0) : (y0 - y1));
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        smx_gfx_put_pixel(g, x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void fill_circle(smx_gfx_t *g, int cx, int cy, int r, uint16_t c)
{
    int r2 = r * r;
    for (int dy = -r; dy <= r; ++dy) {
        int y = cy + dy;
        if (y < 0 || y >= (int)SMX_UI_H) continue;
        for (int dx = -r; dx <= r; ++dx) {
            if (dx * dx + dy * dy <= r2) {
                int x = cx + dx;
                if (x >= 0 && x < (int)SMX_UI_W) g->fb[(uint32_t)y * SMX_UI_W + (uint32_t)x] = c;
            }
        }
    }
    int x0 = cx - r; if (x0 < 0) x0 = 0;
    int y0 = cy - r; if (y0 < 0) y0 = 0;
    smx_gfx_mark_dirty(g, (uint16_t)x0, (uint16_t)y0, (uint16_t)(2 * r + 1), (uint16_t)(2 * r + 1));
}

void smx_gfx_draw_text(smx_gfx_t *g, uint16_t x, uint16_t y, const char *s,
                       uint16_t fg, uint16_t bg, uint8_t scale)
{
    if (!g || !g->fb || !s || scale == 0u) return;
    uint16_t cx = x;
    while (*s) {
        char ch = *s++;
        if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
        if (ch < 32 || ch > 95) ch = '?';
        const uint8_t *cols = k_font5x7[(uint8_t)(ch - 32)];
        for (uint8_t c = 0u; c < 5u; ++c) {
            uint8_t bits = cols[c];
            for (uint8_t r = 0u; r < 7u; ++r) {
                if (bits & (1u << r)) {
                    smx_gfx_fill_rect(g, (uint16_t)(cx + c * scale), (uint16_t)(y + r * scale), scale, scale, fg);
                } else if (bg != R_TRANSP) {
                    smx_gfx_fill_rect(g, (uint16_t)(cx + c * scale), (uint16_t)(y + r * scale), scale, scale, bg);
                }
            }
        }
        if (bg != R_TRANSP) {
            smx_gfx_fill_rect(g, (uint16_t)(cx + 5u * scale), y, scale, (uint16_t)(7u * scale), bg);
        }
        cx = (uint16_t)(cx + 6u * scale);
        if (cx >= SMX_UI_W) break;
    }
}

static void draw_screw(smx_gfx_t *g, int cx, int cy)
{
    fill_circle(g, cx, cy, 3, R_RACK_SHAD);
    fill_circle(g, cx, cy, 2, R_SCREW);
    smx_gfx_put_pixel(g, cx - 1, cy - 1, R_WHITE);
    smx_gfx_draw_line(g, cx - 2, cy + 1, cx + 1, cy - 2, R_SCREW_SLOT);
}

void smx_gfx_draw_rack_frame(smx_gfx_t *g, uint16_t bg, bool wood_trim,
                             const char *module_name, const char *badge, uint16_t badge_col)
{
    /* Main faceplate */
    smx_gfx_fill_rect(g, 0u, 0u, SMX_UI_W, SMX_UI_H, bg);

    /* Left & right 6px metallic rack ears (or vintage Reason Matrix wood side rails!) */
    uint16_t ear_c = wood_trim ? R_MAT_WOOD : R_RACK_EAR;
    uint16_t ear_h = wood_trim ? R_MAT_WOODH : R_WHITE;
    smx_gfx_fill_rect(g, 0u, 0u, 6u, SMX_UI_H, ear_c);
    smx_gfx_fill_rect(g, SMX_UI_W - 6u, 0u, 6u, SMX_UI_H, ear_c);
    smx_gfx_fill_rect(g, 0u, 0u, 1u, SMX_UI_H, ear_h);
    smx_gfx_fill_rect(g, 6u, 0u, 1u, SMX_UI_H, R_BLACK);
    smx_gfx_fill_rect(g, SMX_UI_W - 7u, 0u, 1u, SMX_UI_H, R_BLACK);
    smx_gfx_fill_rect(g, SMX_UI_W - 1u, 0u, 1u, SMX_UI_H, R_RACK_SHAD);

    /* Top & bottom chassis bevels */
    smx_gfx_fill_rect(g, 7u, 0u, SMX_UI_W - 14u, 1u, wood_trim ? R_MAT_PANEL : R_SUB_HI);
    smx_gfx_fill_rect(g, 7u, SMX_UI_H - 1u, SMX_UI_W - 14u, 1u, R_BLACK);

    /* 4 corner rack screws */
    draw_screw(g, 3, 10);
    draw_screw(g, SMX_UI_W - 4, 10);
    draw_screw(g, 3, SMX_UI_H - 11);
    draw_screw(g, SMX_UI_W - 4, SMX_UI_H - 11);

    /* Top Reason Rack Header Strip (y=2..17) */
    smx_gfx_fill_rect(g, 8u, 2u, SMX_UI_W - 16u, 16u, wood_trim ? 0x1082u : R_SUB_DARK);
    smx_gfx_fill_rect(g, 8u, 18u, SMX_UI_W - 16u, 1u, wood_trim ? R_MAT_WOOD : R_SUB_HI);
    if (module_name) {
        smx_gfx_draw_text(g, 12u, 6u, module_name, R_WHITE, R_TRANSP, 1u);
    }
    if (badge) {
        size_t len = strlen(badge);
        uint16_t bw = (uint16_t)(len * 6u + 6u);
        uint16_t bx = (uint16_t)(SMX_UI_W - 10u - bw);
        smx_gfx_fill_rect(g, bx, 4u, bw, 12u, badge_col);
        smx_gfx_draw_text(g, (uint16_t)(bx + 3u), 6u, badge, R_BLACK, R_TRANSP, 1u);
    }
}

void smx_gfx_draw_panel(smx_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                        uint16_t fill, bool raised)
{
    if (w < 3u || h < 3u) return;
    smx_gfx_fill_rect(g, x, y, w, h, fill);
    uint16_t tl = raised ? R_SUB_HI : R_BLACK;
    uint16_t br = raised ? R_BLACK  : R_SUB_HI;
    smx_gfx_fill_rect(g, x, y, w, 1u, tl);
    smx_gfx_fill_rect(g, x, y, 1u, h, tl);
    smx_gfx_fill_rect(g, x, (uint16_t)(y + h - 1u), w, 1u, br);
    smx_gfx_fill_rect(g, (uint16_t)(x + w - 1u), y, 1u, h, br);
}

void smx_gfx_draw_lcd(smx_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t bg)
{
    smx_gfx_draw_panel(g, x, y, w, h, bg, false);
    if (w > 4u && h > 4u) {
        smx_gfx_draw_rect(g, (uint16_t)(x + 1u), (uint16_t)(y + 1u), (uint16_t)(w - 2u), (uint16_t)(h - 2u), R_SUB_DEEP);
    }
}

void smx_gfx_draw_knob(smx_gfx_t *g, int cx, int cy, int r, uint8_t pct_0_100,
                       uint16_t arc_col, const char *label, const char *val_txt, uint16_t bg)
{
    if (pct_0_100 > 100u) pct_0_100 = 100u;
    /* Outer 270-degree track: indices 40..63 then 0..24 (49 steps total) */
    const uint32_t total_steps = 48u;
    const uint32_t lit = ((uint32_t)pct_0_100 * total_steps + 50u) / 100u;
    int ro = r + 3;
    for (uint32_t i = 0u; i <= total_steps; ++i) {
        uint32_t idx = (40u + i) & 63u;
        int px = cx + ((int)k_cx[idx] * ro) / 127;
        int py = cy + ((int)k_cy[idx] * ro) / 127;
        uint16_t c = (i <= lit) ? arc_col : R_SUB_DEEP;
        smx_gfx_fill_rect(g, (uint16_t)(px > 0 ? px : 0), (uint16_t)(py > 0 ? py : 0), 2u, 2u, c);
    }

    /* 3D metallic knob cap */
    fill_circle(g, cx, cy, r, R_BLACK);
    fill_circle(g, cx, cy, r - 1, R_SUB_DARK);
    fill_circle(g, cx - 1, cy - 1, (r > 4) ? (r - 3) : 2, R_RACK_SHAD);
    fill_circle(g, cx, cy, (r > 5) ? (r - 4) : 2, R_SUB_DARK);

    /* Crisp rotary pointer */
    uint32_t pidx = (40u + lit) & 63u;
    int px = cx + ((int)k_cx[pidx] * (r - 2)) / 127;
    int py = cy + ((int)k_cy[pidx] * (r - 2)) / 127;
    smx_gfx_draw_line(g, cx, cy, px, py, R_WHITE);
    smx_gfx_put_pixel(g, px, py, arc_col);

    /* Centered uppercase label above or below */
    if (label) {
        size_t len = strlen(label);
        int lx = cx - (int)(len * 3u);
        if (lx < 8) lx = 8;
        smx_gfx_draw_text(g, (uint16_t)lx, (uint16_t)(cy + r + 7), label, R_WHITE, bg, 1u);
    }
    if (val_txt) {
        size_t len = strlen(val_txt);
        int vx = cx - (int)(len * 3u);
        if (vx < 8) vx = 8;
        smx_gfx_draw_text(g, (uint16_t)vx, (uint16_t)(cy + r + 16), val_txt, arc_col, bg, 1u);
    }
}

void smx_gfx_draw_vslider(smx_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                          uint8_t pct_0_100, uint16_t fill_col, const char *label, const char *val_txt, uint16_t bg)
{
    if (pct_0_100 > 100u) pct_0_100 = 100u;
    uint16_t cx = (uint16_t)(x + w / 2u);

    /* Scale tick marks on both sides (SubTractor ADSR signature) */
    for (uint16_t ty = y + 4u; ty <= y + h - 6u; ty = (uint16_t)(ty + 8u)) {
        smx_gfx_fill_rect(g, (uint16_t)(cx - 11u), ty, 4u, 1u, R_SUB_HI);
        smx_gfx_fill_rect(g, (uint16_t)(cx + 8u), ty, 4u, 1u, R_SUB_HI);
    }

    /* Recessed vertical slot */
    smx_gfx_draw_panel(g, (uint16_t)(cx - 3u), y, 7u, h, R_BLACK, false);

    /* Illuminated level below cap */
    uint16_t travel = (h > 14u) ? (uint16_t)(h - 14u) : 1u;
    uint16_t cap_y = (uint16_t)(y + 3u + ((100u - (uint32_t)pct_0_100) * travel) / 100u);
    uint16_t fill_h = (uint16_t)((y + h - 2u) - (cap_y + 4u));
    if (fill_h > 0u && cap_y + 4u < y + h - 2u) {
        smx_gfx_fill_rect(g, (uint16_t)(cx - 1u), (uint16_t)(cap_y + 4u), 3u, fill_h, fill_col);
    }

    /* 3D metallic Reason fader cap with red center groove */
    smx_gfx_draw_panel(g, (uint16_t)(cx - 9u), cap_y, 19u, 9u, R_RACK_EAR, true);
    smx_gfx_fill_rect(g, (uint16_t)(cx - 7u), (uint16_t)(cap_y + 4u), 15u, 1u, R_LED_RED);

    if (label) {
        size_t len = strlen(label);
        int lx = (int)cx - (int)(len * 3u);
        if (lx < 8) lx = 8;
        smx_gfx_draw_text(g, (uint16_t)lx, (uint16_t)(y + h + 4u), label, R_WHITE, bg, 1u);
    }
    if (val_txt) {
        size_t len = strlen(val_txt);
        int vx = (int)cx - (int)(len * 3u);
        if (vx < 8) vx = 8;
        smx_gfx_draw_text(g, (uint16_t)vx, (uint16_t)(y + h + 13u), val_txt, fill_col, bg, 1u);
    }
}

void smx_gfx_draw_led(smx_gfx_t *g, int cx, int cy, int r, bool on, uint16_t on_col, uint16_t off_col)
{
    fill_circle(g, cx, cy, r + 1, R_BLACK);
    fill_circle(g, cx, cy, r, on ? on_col : off_col);
    if (on && r >= 2) {
        smx_gfx_put_pixel(g, cx - 1, cy - 1, R_WHITE);
    }
}

void smx_gfx_draw_cable(smx_gfx_t *g, int x0, int y0, int x1, int y1, int sag, uint16_t col, uint16_t hi_col)
{
    /* Draw jack plugs at ends */
    fill_circle(g, x0, y0, 4, R_RACK_EAR);
    fill_circle(g, x0, y0, 2, R_BLACK);
    fill_circle(g, x1, y1, 4, R_RACK_EAR);
    fill_circle(g, x1, y1, 2, R_BLACK);

    /* Parabolic catenary cable approximation (24 segments, integer math only) */
    int px = x0, py = y0;
    for (int s = 1; s <= 24; ++s) {
        int nx = x0 + ((x1 - x0) * s) / 24;
        int ny = y0 + ((y1 - y0) * s) / 24 + (sag * s * (24 - s)) / 144;
        smx_gfx_draw_line(g, px, py + 1, nx, ny + 1, R_BLACK);
        smx_gfx_draw_line(g, px, py, nx, ny, col);
        smx_gfx_draw_line(g, px, py - 1, nx, ny - 1, hi_col);
        px = nx; py = ny;
    }
}

/* SUBMATRIX - Propellerhead Reason inspired 240x240 RGB565 UI & 41-LED driver */
#ifndef SMX_UI_HEADER_H
#define SMX_UI_HEADER_H

#include "smx/engine.h"
#include "smx_hal.h"
#include <stdbool.h>
#include <stdint.h>

#define SMX_UI_W 240u
#define SMX_UI_H 240u

/* Canonical M-VAVE FM-1 panel button IDs (0..13) */
typedef enum {
    SMX_BTN_OCT_MINUS = 0,
    SMX_BTN_OCT_PLUS  = 1,
    SMX_BTN_FX        = 2,
    SMX_BTN_SEL       = 3,
    SMX_BTN_ENV       = 4,
    SMX_BTN_LFO       = 5,
    SMX_BTN_EDIT      = 6,
    SMX_BTN_GLO       = 7,
    SMX_BTN_HOME      = 8,
    SMX_BTN_SAVE      = 9,
    SMX_BTN_ARP       = 10,
    SMX_BTN_SEQ       = 11,
    SMX_BTN_PLAY      = 12,
    SMX_BTN_REC       = 13,
    SMX_BTN_COUNT     = 14
} smx_btn_t;

/* Canonical physical FM-1 encoder IDs (0..6) */
typedef enum {
    SMX_ENC_K1        = 0,
    SMX_ENC_K2        = 1,
    SMX_ENC_K3        = 2,
    SMX_ENC_K4        = 3,
    SMX_ENC_ALGORITHM = 4,
    SMX_ENC_PRESETS   = 5,
    SMX_ENC_SELECT    = 6,
    SMX_ENC_COUNT     = 7
} smx_enc_t;

/* Propellerhead Reason RGB565 Palette */
#define R_BLACK      0x0000u
#define R_WHITE      0xFFFFu
#define R_SUB_BG     0x4B0Fu /* SubTractor Steel Blue (#4A6278) */
#define R_SUB_HI     0x6C33u /* SubTractor Light Plate (#6B849A) */
#define R_SUB_DARK   0x2187u /* SubTractor Dark Chassis (#24313D) */
#define R_SUB_DEEP   0x10E4u /* Deep recessed groove */
#define R_RACK_EAR   0x8CD4u /* Aluminum rack ear (#8D99A6) */
#define R_RACK_SHAD  0x31A7u /* Rack shadow */
#define R_SCREW      0xBDF7u /* Metallic screw */
#define R_SCREW_SLOT 0x10C4u /* Screw slot */
#define R_LCD_BG     0x1103u /* Reason LCD Dark Green BG (#142318) */
#define R_LCD_GRN    0x9F4Du /* Reason LCD Green Glow (#9CE86A) */
#define R_LCD_DIM    0x3AE6u /* Dim LCD grid/text */
#define R_LCD_AMB    0xFD84u /* Reason Amber (#FFB020) */
#define R_MAT_BG     0x1904u /* Matrix Graphite (#1C2026) */
#define R_MAT_PANEL  0x2966u /* Matrix Sub-Panel */
#define R_MAT_WOOD   0x69E4u /* Vintage Matrix Wood Trim (#6E3F24) */
#define R_MAT_WOODH  0x8AC5u /* Wood highlight */
#define R_LED_RED    0xF904u /* Matrix Red LED ON (#FF2222) */
#define R_LED_GLOW   0xFBC8u /* LED Core Glow (#FF7840) */
#define R_LED_OFF    0x3882u /* Matrix Red LED OFF (#3A1212) */
#define R_LED_GRN    0x27E6u /* Green active LED */
#define R_LED_GRNOFF 0x09C1u /* Dim green LED */
#define R_SCREAM_YEL 0xF645u /* Scream Yellow (#F2C929) */
#define R_CHO_CYN    0x3DDBu /* CF-101 Cyan (#38B8D8) */
#define R_DLY_BLU    0x4B75u /* DDL-1 Steel Blue */
#define R_REV_GRY    0x4229u /* RV-7 Graphite */
#define R_TRANSP     0x0001u /* Transparent text bg sentinel */

/* Framebuffer + dirty rectangle tracker */
typedef struct {
    uint16_t *fb;
    bool      dirty;
    uint16_t  dx0, dy0, dx1, dy1;
} smx_gfx_t;

void smx_gfx_init(smx_gfx_t *g, uint16_t *fb);
void smx_gfx_clear_dirty(smx_gfx_t *g);
void smx_gfx_mark_dirty(smx_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h);
void smx_gfx_put_pixel(smx_gfx_t *g, int x, int y, uint16_t c);
void smx_gfx_fill_rect(smx_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t c);
void smx_gfx_draw_rect(smx_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t c);
void smx_gfx_draw_line(smx_gfx_t *g, int x0, int y0, int x1, int y1, uint16_t c);
void smx_gfx_draw_text(smx_gfx_t *g, uint16_t x, uint16_t y, const char *s,
                       uint16_t fg, uint16_t bg, uint8_t scale);

/* Propellerhead Reason primitives (core/smx_gfx_reason.c) */
void smx_gfx_draw_rack_frame(smx_gfx_t *g, uint16_t bg, bool wood_trim,
                             const char *module_name, const char *badge, uint16_t badge_col);
void smx_gfx_draw_panel(smx_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                        uint16_t fill, bool raised);
void smx_gfx_draw_lcd(smx_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t bg);
void smx_gfx_draw_knob(smx_gfx_t *g, int cx, int cy, int r, uint8_t pct_0_100,
                       uint16_t arc_col, const char *label, const char *val_txt, uint16_t bg);
void smx_gfx_draw_vslider(smx_gfx_t *g, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                          uint8_t pct_0_100, uint16_t fill_col, const char *label, const char *val_txt, uint16_t bg);
void smx_gfx_draw_led(smx_gfx_t *g, int cx, int cy, int r, bool on, uint16_t on_col, uint16_t off_col);
void smx_gfx_draw_cable(smx_gfx_t *g, int x0, int y0, int x1, int y1, int sag, uint16_t col, uint16_t hi_col);

/* UI Pages */
typedef enum {
    SMX_PAGE_SPLASH = 0,
    SMX_PAGE_HOME,       /* SubTractor Performance Faceplate (Scope + 4 Big Knobs + LCD) */
    SMX_PAGE_OSC,        /* SubTractor Dual Oscillator + Phase Offset + Sub/FM/Ring */
    SMX_PAGE_ENV,        /* SubTractor Vertical ADSR Sliders (AMP / FILTER / MOD) */
    SMX_PAGE_LFO,        /* SubTractor Dual LFO Rack (LFO 1 / LFO 2) */
    SMX_PAGE_MATRIX,     /* Matrix Pattern Sequencer (Red LED Grid + CV Bars + 8/16/32/64) */
    SMX_PAGE_STACK,      /* Pattern Bank (A1..D8) + Pattern Stack Queue */
    SMX_PAGE_ARP,        /* RPG-8 Arpeggiator Rack (9 Modes + Latch + Capture) */
    SMX_PAGE_FX,         /* Reason Half-Rack FX (SCREAM / CF-101 / DDL-1 / RV-7) */
    SMX_PAGE_GLOBAL,     /* Global Settings, Speaker Mode & Hardware Telemetry */
    SMX_PAGE_COUNT
} smx_page_t;

typedef struct {
    smx_gfx_t  gfx;
    smx_page_t page;
    smx_page_t prev_page;

    uint8_t    home_sub;     /* 0: CUT/RES/WRM/CNT, 1: BRT/GLD/FENV/DRV, 2: SUB/PHS/FM/LVL */
    uint8_t    osc_sub;      /* 0: O1/O2/MIX/PHS, 1: PHM/SEMI/FINE/SUB, 2: SUBW/OCT/FM/RNG */
    uint8_t    env_tab;      /* 0: AMP, 1: FILTER, 2: MOD, 3: MOD ROUTING */
    uint8_t    lfo_tab;      /* 0: LFO 1, 1: LFO 2 */
    uint8_t    fx_tab;       /* 0: SCREAM, 1: CF-101, 2: DDL-1, 3: RV-7 */
    uint8_t    mat_sub;      /* 0: STEP EDIT, 1: CV CURVE & LOOP */
    uint8_t    mat_page;     /* 0..3 for 64-step viewing */
    uint8_t    stack_cursor; /* 0..31 */
    uint8_t    bank_cursor;  /* 0..31 */

    bool       btn_down[SMX_BTN_COUNT];
    uint16_t   btn_hold_ms[SMX_BTN_COUNT];
    bool       btn_hold_fired[SMX_BTN_COUNT];

    uint32_t   splash_ms;
    uint32_t   anim_ms;
    char       toast[28];
    uint16_t   toast_ms;
    bool       needs_full_redraw;
    bool       flash_save_req;
    uint16_t   save_led_ms;

    uint8_t    last_step;
    uint8_t    last_slot;
    bool       last_playing;
} smx_ui_t;

void    smx_ui_init(smx_ui_t *ui, uint16_t *fb);
void    smx_ui_toast(smx_ui_t *ui, const char *msg);
void    smx_ui_service(smx_ui_t *ui, smx_engine_t *eng, uint32_t dt_ms);
void    smx_ui_on_button(smx_ui_t *ui, smx_engine_t *eng, uint16_t btn_id, bool pressed);
void    smx_ui_on_key(smx_ui_t *ui, smx_engine_t *eng, uint16_t key_id, bool pressed);
void    smx_ui_on_encoder(smx_ui_t *ui, smx_engine_t *eng, uint16_t enc_id, int16_t delta);
void    smx_ui_render(smx_ui_t *ui, const smx_engine_t *eng);
uint8_t smx_ui_btn_led(const smx_ui_t *ui, const smx_engine_t *eng, uint16_t btn_id);
uint8_t smx_ui_key_led(const smx_ui_t *ui, const smx_engine_t *eng, uint16_t key_id);

#endif

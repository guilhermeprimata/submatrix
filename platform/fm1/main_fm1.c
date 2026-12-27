/* SUBMATRIX FM-1 Main Entry Point (FM-1_730) */
#include "smx_hal.h"
#include "smx/engine.h"
#include "smx/ui.h"
#include "smx/storage.h"

extern void smx_fm1_bsp_boot_init(void);
extern void smx_fm1_start_irqs(void);
extern void smx_fm1_show_audio_err(void);
extern void smx_fm1_housekeeping(void);
extern void smx_fm1_wait_tick(void);
extern bool smx_fm1_midi_consume_panic(void);

static smx_engine_t g_engine;
static smx_ui_t     g_ui;

static void fm1_audio_cb(float *out_lr, uint32_t frames, void *user)
{
    smx_engine_process((smx_engine_t *)user, out_lr, frames);
}

static void update_leds(const smx_ui_t *ui, const smx_engine_t *eng)
{
    for (uint16_t b = 0u; b < SMX_BTN_COUNT; ++b) {
        smx_hal_led_set_level(b, smx_ui_btn_led(ui, eng, b));
    }
    for (uint16_t k = 0u; k < 27u; ++k) {
        smx_hal_led_set_level((uint16_t)(14u + k), smx_ui_key_led(ui, eng, k));
    }
}

int main(void)
{
    smx_fm1_bsp_boot_init();

    uint32_t sr = smx_hal_audio_sample_rate();
    smx_engine_init(&g_engine, sr);

    smx_storage_io_t sio = {
        .read       = smx_hal_storage_read,
        .erase_slot = smx_hal_storage_erase_slot,
        .write      = smx_hal_storage_write,
        .slot_count = (uint32_t)smx_hal_storage_slot_count()
    };
    if (smx_storage_load(&sio, &g_engine.data, NULL)) {
        g_engine.flash_ok = true;
        smx_engine_sync_params(&g_engine);
    }

    smx_ui_init(&g_ui, smx_hal_display_framebuffer());
    smx_ui_render(&g_ui, &g_engine);
    if (g_ui.gfx.dirty) {
        smx_hal_display_flush_rect(g_ui.gfx.dx0, g_ui.gfx.dy0,
                                   (uint16_t)(g_ui.gfx.dx1 - g_ui.gfx.dx0),
                                   (uint16_t)(g_ui.gfx.dy1 - g_ui.gfx.dy0));
        smx_gfx_clear_dirty(&g_ui.gfx);
    }

    /* Audio init MUST run with global IRQs disabled and BEFORE fm1_guard_lock_top() */
    bool audio_ok = smx_hal_audio_start(fm1_audio_cb, sr, 256u, &g_engine);
    smx_fm1_start_irqs();
    if (!audio_ok) {
        smx_fm1_show_audio_err();
        g_ui.needs_full_redraw = true;
    }

    uint32_t saved_gen = g_engine.dirty_gen;
    uint32_t last_us = smx_hal_time_us();
    uint32_t last_led_us = last_us;
    uint32_t last_draw_us = last_us;

    for (;;) {
        smx_fm1_housekeeping();

        if (smx_fm1_midi_consume_panic()) {
            (void)smx_engine_post_panic(&g_engine);
        }
        {
            uint8_t mbuf[32];
            size_t nu = smx_hal_midi_recv(SMX_MIDI_USB, mbuf, sizeof(mbuf));
            for (size_t i = 0u; i < nu; ++i) (void)smx_engine_post_midi_byte(&g_engine, mbuf[i]);
            size_t nt = smx_hal_midi_recv(SMX_MIDI_TRS, mbuf, sizeof(mbuf));
            for (size_t i = 0u; i < nt; ++i) (void)smx_engine_post_midi_byte(&g_engine, mbuf[i]);
            size_t tx = smx_engine_pop_midi_tx(&g_engine, mbuf, sizeof(mbuf));
            for (size_t i = 0u; i < tx; ++i) (void)smx_hal_midi_send(SMX_MIDI_USB, &mbuf[i], 1u);
        }

        uint32_t now_us = smx_hal_time_us();
        uint32_t dt_ms = (now_us - last_us) / 1000u;
        if (dt_ms >= 20u) {
            last_us = now_us;
            smx_ui_service(&g_ui, &g_engine, dt_ms);
        }

        smx_input_event_t evt;
        for (unsigned budget = 0u; budget < 24u && smx_hal_input_poll(&evt); ++budget) {
            if (evt.type == SMX_EVT_KEY_DOWN)       smx_ui_on_key(&g_ui, &g_engine, evt.code, true);
            else if (evt.type == SMX_EVT_KEY_UP)    smx_ui_on_key(&g_ui, &g_engine, evt.code, false);
            else if (evt.type == SMX_EVT_BTN_DOWN)  smx_ui_on_button(&g_ui, &g_engine, evt.code, true);
            else if (evt.type == SMX_EVT_BTN_UP)    smx_ui_on_button(&g_ui, &g_engine, evt.code, false);
            else if (evt.type == SMX_EVT_ENC_DELTA) smx_ui_on_encoder(&g_ui, &g_engine, evt.code, evt.value);
        }

        /* Explicit user hold-SAVE commits to NOR Flash A/B cleanly (allows overwriting foreign magic on explicit save) */
        if (g_ui.flash_save_req) {
            g_ui.flash_save_req = false;
            smx_storage_result_t res = smx_storage_save(&sio, &g_engine.data, true);
            if (res == SMX_STORE_OK) {
                saved_gen = g_engine.dirty_gen;
                g_engine.flash_ok = true;
                g_engine.flash_saves++;
                smx_ui_toast(&g_ui, "FLASH A/B SAVED OK!");
            } else {
                smx_ui_toast(&g_ui, "FLASH SAVE ERR");
            }
            (void)saved_gen;
            g_ui.needs_full_redraw = true;
        }

        if (now_us - last_led_us >= 40000u) {
            last_led_us = now_us;
            update_leds(&g_ui, &g_engine);
        }

        uint32_t draw_period = (smx_hal_cpu_load_pct() > 75u) ? 100000u : 40000u;
        if (now_us - last_draw_us < draw_period) {
            smx_fm1_wait_tick();
            continue;
        }
        last_draw_us = now_us;
        smx_ui_render(&g_ui, &g_engine);
        if (g_ui.gfx.dirty) {
            smx_hal_display_flush_rect(g_ui.gfx.dx0, g_ui.gfx.dy0,
                                       (uint16_t)(g_ui.gfx.dx1 - g_ui.gfx.dx0),
                                       (uint16_t)(g_ui.gfx.dy1 - g_ui.gfx.dy0));
            smx_gfx_clear_dirty(&g_ui.gfx);
        }
        smx_fm1_wait_tick();
    }
    return 0;
}

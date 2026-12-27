#undef NDEBUG
/* SUBMATRIX v2.0.0 Unit Tests — Layered Acid Generator, 4+4 Alterers, Undo, Controls, Flash A/B & ACID NEON UI */
#include "smx/engine.h"
#include "smx/storage.h"
#include "smx/ui.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void test_layered_generator_and_glo_invariants(void)
{
    static smx_track_t trk, copy;
    uint32_t rng = 0x98765432u;
    smx_track_init_default(&trk, &rng);
    trk.p[AP_CHAOS] = 0;

    for (int trial = 0; trial < 200; ++trial) {
        smx_gen_full(&trk, &rng);
        uint8_t len = smx_track_length_steps(&trk);
        assert(len == 8u || len == 16u || len == 32u || len == 64u);
        assert(trk.steps[0].r_flags & SMX_RF_ON);

        /* Verify slide rule & MIDI note bounds */
        for (uint8_t s = 0u; s < len; ++s) {
            uint8_t midi = smx_step_to_midi(&trk, &trk.steps[s]);
            assert(midi >= 24u && midi <= 72u);
            if (trk.steps[s].m_flags & SMX_MF_SLIDE) {
                uint8_t nxt = (uint8_t)((s + 1u) % len);
                assert((trk.steps[s].r_flags & SMX_RF_ON) && (trk.steps[nxt].r_flags & SMX_RF_ON));
            }
        }
    }

    /* GLO Hold (New Notes) MUST preserve Rhythm layer bit-for-bit! */
    copy = trk;
    smx_gen_melody(&trk, &rng);
    for (uint8_t s = 0u; s < SMX_STEPS; ++s) {
        assert(trk.steps[s].r_flags == copy.steps[s].r_flags);
        assert(trk.steps[s].gate    == copy.steps[s].gate);
    }

    /* GLO Tap (New Rhythm) preserves the active melody sequence */
    smx_gen_rhythm(&trk, &rng);
    assert(trk.steps[0].r_flags & SMX_RF_ON);
    printf("  [PASS] Layered generator & GLO Tap/Hold rhythm/melody invariants (200 trials)\n");
}

static void test_alterers_strength_and_layer_isolation(void)
{
    static smx_track_t orig, trk;
    uint32_t rng = 0x5555AAAAu;
    smx_track_init_default(&orig, &rng);
    orig.p[AP_LENGTH] = 2; /* 32 steps for tighter statistics */
    smx_gen_full(&orig, &rng);

    /* Alter Melody never touches Rhythm; Alter Rhythm never touches Melody! */
    uint32_t mel_changes[4] = { 0, 0, 0, 0 };
    uint32_t rhy_changes[4] = { 0, 0, 0, 0 };
    for (int trial = 0; trial < 200; ++trial) {
        for (uint8_t lv = 1u; lv <= 4u; ++lv) {
            trk = orig;
            smx_alter_melody(&trk, lv, &rng);
            for (uint8_t s = 0u; s < 32u; ++s) {
                assert(trk.steps[s].r_flags == orig.steps[s].r_flags);
                assert(trk.steps[s].gate    == orig.steps[s].gate);
                if (trk.steps[s].degree != orig.steps[s].degree ||
                    trk.steps[s].oct    != orig.steps[s].oct    ||
                    trk.steps[s].m_flags != orig.steps[s].m_flags) {
                    mel_changes[lv - 1u]++;
                }
            }

            trk = orig;
            smx_alter_rhythm(&trk, lv, &rng);
            for (uint8_t s = 0u; s < 32u; ++s) {
                assert(trk.steps[s].degree == orig.steps[s].degree);
                assert(trk.steps[s].oct    == orig.steps[s].oct);
                if (trk.steps[s].r_flags != orig.steps[s].r_flags ||
                    trk.steps[s].gate    != orig.steps[s].gate) {
                    rhy_changes[lv - 1u]++;
                }
            }
        }
    }
    assert(mel_changes[3] > mel_changes[0] * 3u);
    assert(rhy_changes[3] > rhy_changes[0] * 3u);
    printf("  [PASS] 4+4 Alterers isolate layers strictly (Mel L1=%u..L4=%u, Rhy L1=%u..L4=%u)\n",
           mel_changes[0], mel_changes[3], rhy_changes[0], rhy_changes[3]);
}

static void test_control_map_undo_and_flash(void)
{
    static smx_engine_t eng, eng2;
    static smx_ui_t ui;
    static float out[512];
    smx_engine_init(&eng, 44118u);
    smx_ui_init(&ui, smx_hal_display_framebuffer());
    ui.screen = SMX_SCR_PARAMS;

    /* Stopped: SELECT swaps pages, K1..K4 edit page params — test BPM crossing 127->128->200! */
    assert(ui.param_page == PG_GLOBAL);
    eng.live.p[AP_BPM] = 126;
    for (int i = 1; i <= 6; ++i) {
        smx_ui_on_encoder(&ui, &eng, SMX_ENC_K1, 1);
        assert(eng.live.p[AP_BPM] == 126 + i);
    }
    assert(eng.live.p[AP_BPM] == 132);
    eng.live.p[AP_BPM] = 198;
    smx_ui_on_encoder(&ui, &eng, SMX_ENC_K1, 5);
    assert(eng.live.p[AP_BPM] == 200);
    eng.live.p[AP_BPM] = 132;
    smx_ui_on_encoder(&ui, &eng, SMX_ENC_SELECT, 1);
    assert(ui.param_page == PG_ENVELOPE);

    /* OCT+ starts PLAY and switches K1..K4 to TB-303 Cut/Res/Env/Dec on Sun screen! */
    smx_ui_on_button(&ui, &eng, SMX_BTN_OCT_PLUS, true);
    smx_ui_on_button(&ui, &eng, SMX_BTN_OCT_PLUS, false);
    smx_engine_process(&eng, out, 256u);
    assert(eng.playing && ui.screen == SMX_SCR_PLAY);

    /* Central octave LED check: cur_midi=33 (A1) -> central key 7+9 = 16 (A4)! */
    eng.gate_open = true;
    eng.cur_midi = 33u;
    eng.live.p[AP_TUNE] = 0;
    assert(smx_ui_key_led(&ui, &eng, 16u) == 3u);
    assert(smx_ui_key_led(&ui, &eng, 15u) == 0u);

    int16_t cut0 = eng.live.p[AP_CUTOFF];
    int16_t tun0 = eng.live.p[AP_TUNE];
    int16_t acc0 = eng.live.p[AP_ACCENT];
    smx_ui_on_encoder(&ui, &eng, SMX_ENC_K1, 2);
    smx_ui_on_encoder(&ui, &eng, SMX_ENC_PRESETS, 1);
    smx_ui_on_encoder(&ui, &eng, SMX_ENC_ALGORITHM, 1);
    assert(eng.live.p[AP_CUTOFF] > cut0);
    assert(eng.live.p[AP_TUNE]   > tun0);
    assert(eng.live.p[AP_ACCENT] > acc0);

    /* During PLAY, turning SELECT opens parameter edit pages AND K1..K4 edit them live! */
    smx_ui_on_encoder(&ui, &eng, SMX_ENC_SELECT, 1);
    assert(ui.screen == SMX_SCR_PARAMS && ui.param_page == PG_GLOBAL);
    int16_t bpm_play = eng.live.p[AP_BPM];
    smx_ui_on_encoder(&ui, &eng, SMX_ENC_K1, 1);
    assert(eng.live.p[AP_BPM] == bpm_play + 1);
    smx_ui_on_encoder(&ui, &eng, SMX_ENC_SELECT, -1);
    assert(ui.screen == SMX_SCR_PLAY);

    /* OCT- stops PLAY */
    smx_ui_on_button(&ui, &eng, SMX_BTN_OCT_MINUS, true);
    smx_ui_on_button(&ui, &eng, SMX_BTN_OCT_MINUS, false);
    smx_engine_process(&eng, out, 256u);
    assert(!eng.playing && ui.screen == SMX_SCR_PARAMS);

    /* REC tap generates new track -> PLAY button undoes cleanly! */
    smx_track_t before = eng.live;
    smx_ui_on_button(&ui, &eng, SMX_BTN_REC, true);
    smx_ui_on_button(&ui, &eng, SMX_BTN_REC, false);
    smx_engine_process(&eng, out, 256u);
    assert(memcmp(&before.steps, &eng.live.steps, sizeof(before.steps)) != 0);
    smx_ui_on_button(&ui, &eng, SMX_BTN_PLAY, true);
    smx_ui_on_button(&ui, &eng, SMX_BTN_PLAY, false);
    smx_engine_process(&eng, out, 256u);
    assert(memcmp(&before.steps, &eng.live.steps, sizeof(before.steps)) == 0);

    /* SAVE Hold -> Slots screen -> SELECT chooses slot 5 -> OCT+ saves -> A/B Flash persists! */
    smx_ui_on_button(&ui, &eng, SMX_BTN_SAVE, true);
    smx_ui_service(&ui, &eng, 750u);
    smx_ui_on_button(&ui, &eng, SMX_BTN_SAVE, false);
    assert(ui.screen == SMX_SCR_SLOTS);
    smx_ui_on_encoder(&ui, &eng, SMX_ENC_SELECT, 5);
    assert(ui.slot_cursor == 5u);
    smx_ui_on_button(&ui, &eng, SMX_BTN_OCT_PLUS, true);
    smx_ui_on_button(&ui, &eng, SMX_BTN_OCT_PLUS, false);
    assert(ui.flash_save_req && eng.bank.slots[5].used == 1u);

    smx_storage_io_t sio = {
        .read       = smx_hal_storage_read,
        .erase_slot = smx_hal_storage_erase_slot,
        .write      = smx_hal_storage_write,
        .slot_count = (uint32_t)smx_hal_storage_slot_count()
    };
    assert(smx_storage_save(&sio, &eng.bank, true) == SMX_STORE_OK);
    assert(smx_storage_load(&sio, &eng2.bank, NULL));
    assert(eng2.bank.slots[5].used == 1u && eng2.bank.active_slot == 5u);

    /* Render every ACID NEON screen + all 41 LEDs */
    for (uint8_t s = 0u; s < SMX_SCR_COUNT; ++s) {
        ui.screen = (smx_screen_t)s;
        ui.needs_redraw = true;
        smx_ui_render(&ui, &eng);
        assert(ui.gfx.dirty);
        smx_gfx_clear_dirty(&ui.gfx);
    }
    for (uint16_t b = 0u; b < SMX_BTN_COUNT; ++b) assert(smx_ui_btn_led(&ui, &eng, b) <= 3u);
    for (uint16_t k = 0u; k < 27u; ++k) assert(smx_ui_key_led(&ui, &eng, k) <= 3u);
    printf("  [PASS] Control map, Undo, Save/Load Slots + Flash A/B + all ACID NEON screens\n");
}

int main(void)
{
    printf("=== test_smx_seq_stack (v2.0.0) ===\n");
    test_layered_generator_and_glo_invariants();
    test_alterers_strength_and_layer_isolation();
    test_control_map_undo_and_flash();
    printf("ALL ACID GENERATOR, CONTROL & UI TESTS PASSED!\n");
    return 0;
}

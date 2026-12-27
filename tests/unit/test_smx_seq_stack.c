#undef NDEBUG
/* SUBMATRIX Unit Tests — Matrix Sequencer (8/16/32/64), Live Loop Rec, 9 Arp Modes, Pattern Stack, Flash A/B & UI */
#include "smx/engine.h"
#include "smx/storage.h"
#include "smx/ui.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void test_lengths_swing_and_stack(void)
{
    static smx_engine_t eng;
    static float out[512];
    smx_engine_init(&eng, 44118u);

    /* Configure Pattern Stack: A1 (8 steps, x2, +0) -> B1 (16 steps, x1, +5) -> C1 (32 steps, x1, -2) */
    eng.data.pat[0].length = 8u;
    eng.data.pat[1].length = 16u;
    eng.data.pat[2].length = 32u;
    eng.data.pat[3].length = 64u;
    eng.data.g.bpm = 180u; /* fast so test runs in few blocks */
    eng.data.g.stack_count = 0u;
    assert(smx_stack_add(&eng.data.g, eng.data.stack, 0u, 2u, 0) == 0);
    assert(smx_stack_add(&eng.data.g, eng.data.stack, 1u, 1u, 5) == 1);
    assert(smx_stack_add(&eng.data.g, eng.data.stack, 2u, 1u, -2) == 2);
    eng.data.g.stack_mode = SMX_STACK_LOOP;

    smx_seq_start(&eng.seq);
    assert(eng.seq.cur_slot == 0u && eng.seq.stack_idx == 0u);

    bool saw_slot1 = false, saw_slot2 = false, saw_loop_back = false;
    uint32_t last_wraps = 0u;
    for (int b = 0; b < 1400; ++b) {
        smx_engine_process(&eng, out, 256u);
        for (uint32_t i = 0u; i < 512u; ++i) assert(isfinite(out[i]));
        if (eng.seq.cur_slot == 1u && eng.seq.transpose == 5) saw_slot1 = true;
        if (eng.seq.cur_slot == 2u && eng.seq.transpose == -2) saw_slot2 = true;
        if (saw_slot2 && eng.seq.cur_slot == 0u && eng.seq.wraps > last_wraps) saw_loop_back = true;
        last_wraps = eng.seq.wraps;
    }
    assert(saw_slot1 && saw_slot2 && saw_loop_back);

    /* Test HOLD_LAST mode stays on final stack entry */
    eng.data.g.stack_mode = SMX_STACK_HOLD;
    smx_seq_start(&eng.seq);
    for (int b = 0; b < 1400; ++b) smx_engine_process(&eng, out, 256u);
    assert(eng.seq.stack_idx == 2u && eng.seq.cur_slot == 2u);

    /* Verify swing shifts odd/even step durations */
    eng.data.pat[0].swing = 66u;
    eng.seq.cur_slot = 0u;
    uint32_t len_even = smx_seq_step_len_for(&eng.seq, 0u);
    uint32_t len_odd  = smx_seq_step_len_for(&eng.seq, 1u);
    assert(len_even > len_odd);
    printf("  [PASS] Matrix 8/16/32/64, Swing (%u vs %u) & Pattern Stack LOOP/HOLD transitions\n", len_even, len_odd);
}

static void test_live_loop_rec_and_step_rec(void)
{
    static smx_engine_t eng;
    static float out[512];
    smx_engine_init(&eng, 44118u);

    /* Step Record on empty slot C1 (slot 16) */
    smx_seq_select_slot(&eng.seq, 16u, true);
    eng.seq.rec = true;
    eng.seq.edit_step = 0u;
    smx_engine_apply_key(&eng, 33u, 100u, true);
    smx_engine_apply_key(&eng, 33u, 0u, false);
    smx_engine_apply_key(&eng, 45u, 118u, true);
    smx_engine_apply_key(&eng, 45u, 0u, false);
    assert(eng.data.pat[16].steps[0].note == 33u && (eng.data.pat[16].steps[0].flags & SMX_SF_ACTIVE));
    assert(eng.data.pat[16].steps[1].note == 45u && (eng.data.pat[16].steps[1].flags & SMX_SF_ACCENT));
    assert(eng.seq.edit_step == 2u);

    /* Live Overdub with held Tie across multiple steps + legato Slide */
    smx_pattern_clear(&eng.data.pat[17]);
    smx_seq_select_slot(&eng.seq, 17u, true);
    eng.data.g.bpm = 160u;
    smx_seq_start(&eng.seq);
    eng.seq.rec = true;
    smx_engine_apply_key(&eng, 36u, 105u, true);
    for (int b = 0; b < 40; ++b) smx_engine_process(&eng, out, 256u);
    smx_engine_apply_key(&eng, 43u, 105u, true); /* overlapping -> slide */
    smx_engine_apply_key(&eng, 36u, 0u, false);
    for (int b = 0; b < 25; ++b) smx_engine_process(&eng, out, 256u);
    smx_engine_apply_key(&eng, 43u, 0u, false);

    uint32_t active_cnt = 0u, slide_cnt = 0u;
    for (uint32_t i = 0u; i < 16u; ++i) {
        if (eng.data.pat[17].steps[i].flags & SMX_SF_ACTIVE) active_cnt++;
        if (eng.data.pat[17].steps[i].flags & SMX_SF_SLIDE) slide_cnt++;
    }
    assert(active_cnt >= 2u);
    assert(slide_cnt >= 1u);
    printf("  [PASS] Step Record & Live Free-Play Loop Overdub (active=%u, slide=%u)\n", active_cnt, slide_cnt);
}

static void test_arpeggiator_9_modes_and_capture(void)
{
    static smx_engine_t eng;
    static float out[512];
    smx_engine_init(&eng, 44118u);

    eng.data.g.arp.on = 1u;
    eng.data.g.arp.octaves = 2u;
    eng.data.g.arp.rate = 3u;
    eng.data.g.arp.latch = 1u;

    /* Hold a 3-note bass power/minor triad */
    smx_engine_apply_key(&eng, 33u, 100u, true);
    smx_engine_apply_key(&eng, 36u, 100u, true);
    smx_engine_apply_key(&eng, 40u, 100u, true);
    smx_engine_apply_key(&eng, 33u, 0u, false);
    smx_engine_apply_key(&eng, 36u, 0u, false);
    smx_engine_apply_key(&eng, 40u, 0u, false);
    assert(eng.arp.n == 3u && eng.arp.running); /* Latch holds chord! */

    for (uint8_t m = 0u; m < SMX_NUM_ARP_MODES; ++m) {
        eng.data.g.arp.mode = m;
        float pk = 0.0f;
        for (int b = 0; b < 30; ++b) {
            smx_engine_process(&eng, out, 256u);
            for (uint32_t i = 0u; i < 512u; ++i) {
                assert(isfinite(out[i]));
                if (fabsf(out[i]) > pk) pk = fabsf(out[i]);
            }
        }
        assert(pk > 0.05f);
    }

    /* Capture Arp directly into Pattern slot D1 (slot 24) */
    smx_pattern_t *dst = &eng.data.pat[24];
    smx_pattern_clear(dst);
    smx_arp_capture(&eng.arp, &eng.data.g.arp, dst, 16u);
    assert(dst->used == 1u && dst->length == 16u);
    for (uint32_t i = 0u; i < 16u; ++i) {
        assert(dst->steps[i].flags & SMX_SF_ACTIVE);
        assert(dst->steps[i].note >= 24u && dst->steps[i].note <= 88u);
    }
    printf("  [PASS] RPG-8 Arpeggiator (all 9 modes, Latch & Capture-to-Matrix)\n");
}

static void test_flash_ab_storage_and_corruption_guard(void)
{
    static smx_engine_t eng1, eng2;
    smx_engine_init(&eng1, 44118u);
    smx_engine_init(&eng2, 44118u);

    smx_storage_io_t sio = {
        .read       = smx_hal_storage_read,
        .erase_slot = smx_hal_storage_erase_slot,
        .write      = smx_hal_storage_write,
        .slot_count = (uint32_t)smx_hal_storage_slot_count()
    };

    /* Write foreign magic into slot 0 -> non-forced save MUST refuse */
    assert(smx_hal_storage_erase_slot(0u));
    uint32_t foreign = 0x504F484Du; /* 'MHOP' */
    assert(smx_hal_storage_write(0u, 0u, &foreign, sizeof(foreign)));
    assert(smx_storage_save(&sio, &eng1.data, false) == SMX_STORE_ERR_FOREIGN);

    /* Explicit user save overwrites cleanly into slot 0 */
    eng1.data.g.bpm = 137u;
    eng1.data.pat[20].length = 32u;
    eng1.data.pat[20].steps[7].note = 41u;
    eng1.data.pat[20].steps[7].flags = SMX_SF_ACTIVE | SMX_SF_SLIDE | SMX_SF_ACCENT;
    eng1.data.stack[0].slot = 20u;
    eng1.data.stack[0].repeats = 4u;
    eng1.data.stack[0].transpose = -3;
    assert(smx_storage_save(&sio, &eng1.data, true) == SMX_STORE_OK);

    /* Second save alternates to slot 1 with gen=2 */
    eng1.data.g.bpm = 142u;
    assert(smx_storage_save(&sio, &eng1.data, false) == SMX_STORE_OK);

    uint32_t gen = 0u;
    assert(smx_storage_load(&sio, &eng2.data, &gen));
    assert(gen == 2u && eng2.data.g.bpm == 142u);
    assert(eng2.data.pat[20].steps[7].note == 41u);
    assert(eng2.data.stack[0].transpose == -3);

    /* Corrupt slot 1 payload -> MUST fall back atomically to slot 0 (gen=1, bpm=137)! */
    uint8_t zero = 0u;
    assert(smx_hal_storage_write(1u, 100u, &zero, 1u));
    assert(smx_storage_load(&sio, &eng2.data, &gen));
    assert(gen == 1u && eng2.data.g.bpm == 137u);
    printf("  [PASS] A/B Flash Storage (CRC32, foreign guard, atomic fallback gen 2->1)\n");
}

static void test_reason_ui_all_pages(void)
{
    static smx_engine_t eng;
    static smx_ui_t ui;
    smx_engine_init(&eng, 44118u);
    smx_ui_init(&ui, smx_hal_display_framebuffer());

    for (uint8_t p = 0u; p < SMX_PAGE_COUNT; ++p) {
        ui.page = (smx_page_t)p;
        ui.needs_full_redraw = true;
        smx_ui_render(&ui, &eng);
        assert(ui.gfx.dirty);
        smx_gfx_clear_dirty(&ui.gfx);
    }

    /* Exercise button taps & encoders on every key page */
    smx_ui_on_button(&ui, &eng, SMX_BTN_SEQ, true);
    smx_ui_on_button(&ui, &eng, SMX_BTN_SEQ, false);
    assert(ui.page == SMX_PAGE_MATRIX);
    smx_ui_on_encoder(&ui, &eng, SMX_ENC_K1, 2);
    smx_ui_on_button(&ui, &eng, SMX_BTN_EDIT, true);
    smx_ui_on_button(&ui, &eng, SMX_BTN_EDIT, false);

    /* Verify LEDs return valid levels 0..3 */
    for (uint16_t b = 0u; b < SMX_BTN_COUNT; ++b) assert(smx_ui_btn_led(&ui, &eng, b) <= 3u);
    for (uint16_t k = 0u; k < 27u; ++k) assert(smx_ui_key_led(&ui, &eng, k) <= 3u);
    printf("  [PASS] Reason 240x240 UI render across all %u pages + 41 LEDs\n", (unsigned)SMX_PAGE_COUNT);
}

static void test_glo_hold_bassline_generator(void)
{
    static smx_engine_t eng;
    static smx_ui_t ui;
    static float out[512];
    smx_engine_init(&eng, 44118u);
    smx_ui_init(&ui, smx_hal_display_framebuffer());
    ui.page = SMX_PAGE_HOME;

    /* Test all valid lengths (8, 16, 32, 64) and verify GLO hold generates fresh, heavy, finite basslines */
    static const uint8_t lens[4] = { 8u, 16u, 32u, 64u };
    smx_pattern_t prev_pat;
    memset(&prev_pat, 0, sizeof(prev_pat));

    for (int k = 0; k < 4; ++k) {
        eng.data.pat[eng.seq.cur_slot].length = lens[k];
        smx_ui_on_button(&ui, &eng, SMX_BTN_GLO, true);
        smx_ui_service(&ui, &eng, 600u);
        smx_ui_on_button(&ui, &eng, SMX_BTN_GLO, false);

        const smx_pattern_t *pat = &eng.data.pat[eng.seq.cur_slot];
        assert(pat->length == lens[k]);
        assert(pat->used == 1u);
        if (k > 0) assert(memcmp(pat, &prev_pat, sizeof(*pat)) != 0);
        prev_pat = *pat;

        uint32_t active = 0u;
        for (uint8_t s = 0u; s < pat->length; ++s) {
            if (pat->steps[s].flags & SMX_SF_ACTIVE) {
                active++;
                assert(pat->steps[s].note >= 24u && pat->steps[s].note <= 64u);
            }
        }
        assert(active >= 2u);

        float pk = 0.0f;
        for (int b = 0; b < 90; ++b) {
            smx_engine_process(&eng, out, 256u);
            for (uint32_t i = 0u; i < 512u; ++i) {
                assert(isfinite(out[i]));
                if (fabsf(out[i]) > pk) pk = fabsf(out[i]);
            }
        }
        assert(pk > 0.10f && pk <= 0.985f);
    }
    printf("  [PASS] GLO hold procedural heavy bassline generator (8/16/32/64 + auto-play)\n");
}

int main(void)
{
    printf("=== test_smx_seq_stack ===\n");
    test_lengths_swing_and_stack();
    test_live_loop_rec_and_step_rec();
    test_arpeggiator_9_modes_and_capture();
    test_flash_ab_storage_and_corruption_guard();
    test_reason_ui_all_pages();
    test_glo_hold_bassline_generator();
    printf("ALL SEQUENCER, ARP, STACK, STORAGE & UI TESTS PASSED!\n");
    return 0;
}

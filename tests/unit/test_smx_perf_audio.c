#undef NDEBUG
/* SUBMATRIX Unit Tests — 10-Minute Endurance Stress, FX Bass-Safety & CPU Performance Benchmark */
#include "smx/engine.h"
#include "smx/ui.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <time.h>

int main(void)
{
    printf("=== test_smx_perf_audio ===\n");
    static smx_engine_t eng;
    static smx_ui_t ui;
    static float out[SMX_MAX_BLOCK * 2u];

    smx_engine_init(&eng, 44118u);
    smx_ui_init(&ui, smx_hal_display_framebuffer());

    /* Turn ALL 4 Reason Half-Rack FX active to stress worst-case CPU & memory */
    eng.data.g.fx.scr_algo = 3u; eng.data.g.fx.scr_drive = 70u; eng.data.g.fx.scr_mix = 60u;
    eng.data.g.fx.cho_rate = 45u; eng.data.g.fx.cho_depth = 65u; eng.data.g.fx.cho_mix = 55u;
    eng.data.g.fx.dly_div = 2u; eng.data.g.fx.dly_fb = 55u; eng.data.g.fx.dly_pp = 1u; eng.data.g.fx.dly_mix = 45u;
    eng.data.g.fx.rev_decay = 65u; eng.data.g.fx.rev_damp = 50u; eng.data.g.fx.rev_mix = 40u;
    eng.data.g.stack_mode = SMX_STACK_LOOP;
    smx_engine_sync_params(&eng);
    smx_seq_start(&eng.seq);

    /* Simulate 10 minutes of real audio @ 44,118 Hz (103,400 blocks of 256 frames) */
    const uint32_t total_blocks = 103400u;
    float max_peak = 0.0f;
    double sq_sum = 0.0;
    clock_t t0 = clock();

    for (uint32_t b = 0u; b < total_blocks; ++b) {
        /* Switch presets every ~10 seconds & render UI every 100 blocks to test live mutations */
        if ((b % 1720u) == 0u) {
            smx_engine_load_preset(&eng, (uint8_t)((b / 1720u) % SMX_PRESETS));
        }
        if ((b % 500u) == 0u) {
            ui.page = (smx_page_t)(1u + ((b / 500u) % (SMX_PAGE_COUNT - 1u)));
            ui.needs_full_redraw = true;
            smx_ui_render(&ui, &eng);
        }
        smx_engine_process(&eng, out, SMX_MAX_BLOCK);
        for (uint32_t i = 0u; i < SMX_MAX_BLOCK * 2u; ++i) {
            float s = out[i];
            assert(isfinite(s));
            float a = fabsf(s);
            if (a > max_peak) max_peak = a;
            sq_sum += (double)s * (double)s;
        }
    }
    clock_t t1 = clock();
    double elapsed_ms = (double)(t1 - t0) * 1000.0 / (double)CLOCKS_PER_SEC;
    double us_per_block = (elapsed_ms * 1000.0) / (double)total_blocks;
    double rms = sqrt(sq_sum / ((double)total_blocks * (double)SMX_MAX_BLOCK * 2.0));
    double rms_db = 20.0 * log10(rms + 1e-12);

    printf("  10-min Stress (all 4 FX + 64 presets + Stack + UI): %.1f ms host (%.2f us/blk), peak=%.4f, rms=%.2f dBFS\n",
           elapsed_ms, us_per_block, max_peak, rms_db);

    assert(max_peak <= 0.985f); /* Speaker-safe brickwall ceiling strictly enforced! */
    assert(max_peak >= 0.30f);
    assert(rms_db >= -16.0 && rms_db <= -5.0);
    printf("  [PASS] Zero NaNs, speaker-safe ceiling verified, 10-min endurance PASS!\n");
    return 0;
}

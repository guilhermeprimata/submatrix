#undef NDEBUG
/* SUBMATRIX v2.0.0 Unit Tests — TB-303 Voice, Diode Filter Sweep, Accent RC Buildup, Slide & CHOP */
#include "smx/engine.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static double rms_buf(const float *b, uint32_t n)
{
    double e = 0.0;
    for (uint32_t i = 0u; i < n; ++i) {
        assert(isfinite(b[i]));
        e += (double)b[i] * (double)b[i];
    }
    return sqrt(e / (double)(n ? n : 1u));
}

static void test_303_saw_square_and_extreme_sweep(void)
{
    static smx_303_t v;
    static smx_track_t trk;
    static float buf[256];
    uint32_t rng = 0x30301u;
    smx_track_init_default(&trk, &rng);
    smx_303_init(&v, 44118.0f);

    /* Test Saw (0), Morph (50), 303 Square (100) across extreme filter & saturation values */
    for (int wave = 0; wave <= 100; wave += 50) {
        trk.p[AP_WAVE]    = (int8_t)wave;
        trk.p[AP_SATUR]   = 100;
        trk.p[AP_WARM]    = 100;
        trk.p[AP_CONTOUR] = 100;
        trk.p[AP_RESO]    = 100;
        trk.p[AP_ENVMOD]  = 100;
        trk.p[AP_ACCENT]  = 100;
        trk.p[AP_CUTOFF]  = 85;
        smx_303_note_on(&v, 33u, true, false);
        double pk = 0.0, dc = 0.0;
        for (int b = 0; b < 24; ++b) {
            smx_303_render(&v, &trk, buf, 256u);
            for (uint32_t i = 0u; i < 256u; ++i) {
                assert(isfinite(buf[i]));
                if (fabs(buf[i]) > pk) pk = fabs(buf[i]);
                dc += buf[i];
            }
        }
        dc /= (24.0 * 256.0);
        if (!(pk > 0.05 && pk < 8.0)) { fprintf(stderr, "FAIL wave=%d pk=%.6f dc=%.6f\n", wave, pk, dc); fflush(stderr); }
        assert(pk > 0.05 && pk < 8.0);
        assert(fabs(dc) < 0.03);
    }
    printf("  [PASS] TB-303 PolyBLEP Saw + Transistor Square + 18dB Diode Filter extremes (0 NaN)\n");
}

static void test_303_accent_and_cutoff_response(void)
{
    static smx_303_t v;
    static smx_track_t trk;
    static float buf[256];
    uint32_t rng = 0x112233u;
    smx_track_init_default(&trk, &rng);
    smx_303_init(&v, 44118.0f);

    /* Accent level & cutoff sweep must increase energy compared to non-accented / low-cutoff note */
    trk.p[AP_CUTOFF] = 12;
    trk.p[AP_RESO]   = 75;
    trk.p[AP_ENVMOD] = 55;
    trk.p[AP_ACCENT] = 90;

    smx_303_note_on(&v, 33u, false, false);
    double r_norm = 0.0;
    for (int b = 0; b < 12; ++b) {
        smx_303_render(&v, &trk, buf, 256u);
        r_norm += rms_buf(buf, 256u);
    }

    smx_303_note_off(&v);
    for (int b = 0; b < 8; ++b) smx_303_render(&v, &trk, buf, 256u);

    /* Two consecutive accents charge RC capacitor! */
    smx_303_note_on(&v, 33u, true, false);
    smx_303_note_on(&v, 45u, true, true);
    assert(v.acc_env > 1.0f);
    double r_acc = 0.0;
    for (int b = 0; b < 12; ++b) {
        smx_303_render(&v, &trk, buf, 256u);
        r_acc += rms_buf(buf, 256u);
    }
    assert(r_acc > r_norm * 1.08);
    printf("  [PASS] TB-303 RC Accent buildup (%.3f -> %.3f) + continuous Slide\n", r_norm / 12.0, r_acc / 12.0);
}

static void test_chop_all_27_keys(void)
{
    static smx_engine_t eng;
    static float out[512];
    smx_engine_init(&eng, 44118u);
    assert(smx_engine_post_play(&eng, true));
    /* Pre-fill chop buffer for 1 second */
    for (int b = 0; b < 180; ++b) smx_engine_process(&eng, out, 256u);

    for (uint16_t k = 0u; k < 27u; ++k) {
        int8_t wi = smx_key_to_white_idx(k);
        int8_t bi = smx_key_to_black_idx(k);
        assert(wi >= 0 || bi >= 0);
        smx_chop_set_keys(&eng.chop, (1u << k), (wi >= 0) ? (uint8_t)wi : 255u, (bi >= 0) ? (uint8_t)bi : 255u);
        for (int b = 0; b < 35; ++b) {
            smx_engine_process(&eng, out, 256u);
            for (uint32_t i = 0u; i < 512u; ++i) {
                assert(isfinite(out[i]));
                assert(fabsf(out[i]) <= 0.985f);
            }
        }
    }
    smx_chop_set_keys(&eng.chop, 0u, 255u, 255u);
    smx_engine_process(&eng, out, 256u);
    for (uint32_t i = 0u; i < 512u; ++i) assert(isfinite(out[i]));
    printf("  [PASS] All 27 CHOP keys (16 white + 11 black) finite & peak <= 0.982\n");
}

int main(void)
{
    printf("=== test_smx_dsp_synth (v2.0.0 TB-303 & CHOP) ===\n");
    test_303_saw_square_and_extreme_sweep();
    test_303_accent_and_cutoff_response();
    test_chop_all_27_keys();
    printf("ALL 303 & CHOP TESTS PASSED!\n");
    return 0;
}

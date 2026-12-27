#undef NDEBUG
/* SUBMATRIX Unit Tests — DSP, 32 Wavetables, SubTractor Voice, Dual Filter, LFOs & Extreme Stress */
#include "smx/engine.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void check_finite_buf(const float *buf, uint32_t n)
{
    for (uint32_t i = 0u; i < n; ++i) {
        assert(isfinite(buf[i]));
        assert(fabsf(buf[i]) < 16.0f);
    }
}

static void test_wavetables(void)
{
    smx_wt_init();
    for (uint8_t w = 0u; w < SMX_NUM_WAVES; ++w) {
        const int16_t *t_lo = smx_wt_table(w, 55.0f, 44118.0f);
        const int16_t *t_hi = smx_wt_table(w, 2200.0f, 44118.0f);
        assert(t_lo != NULL && t_hi != NULL);
        double energy = 0.0;
        double mean = 0.0;
        for (uint32_t i = 0u; i < SMX_WT_LEN; ++i) {
            float v = (float)t_lo[i] * (1.0f / 32768.0f);
            energy += (double)v * (double)v;
            mean += (double)v;
        }
        mean /= (double)SMX_WT_LEN;
        assert(energy > 1.0);          /* non-silent wave */
        assert(fabs(mean) < 0.05);     /* DC-balanced */
    }
    printf("  [PASS] 32 band-limited wavetables + mipmaps\n");
}

static void test_subtractor_modes_and_extreme_stress(void)
{
    static smx_synth_t syn;
    static float buf[256];
    smx_synth_init(&syn, 44118.0f);

    /* Test all Phase Offset modes, Filter 1 & Filter 2 types, and LFO waveforms */
    for (uint8_t phm = 0u; phm < PH_MODES; ++phm) {
        for (uint8_t f1 = 0u; f1 < F1_TYPES; ++f1) {
            smx_patch_t p;
            smx_preset_get((uint8_t)((phm * 5u + f1) % SMX_PRESETS), &p);
            p.v[P_PHMODE] = (int8_t)phm;
            p.v[P_PHAMT]  = 80;
            p.v[P_F1TYPE] = (int8_t)f1;
            p.v[P_F2TYPE] = (int8_t)(f1 % F2_TYPES);
            p.v[P_L1W]    = (int8_t)((phm + f1) % LW_WAVES);
            p.v[P_L1SYNC] = (int8_t)((f1 & 1u) ? 6 : 0);
            p.v[P_L1AMT]  = 40;
            p.v[P_L1DEST] = LD_CUT1;
            smx_synth_load_patch(&syn, &p);
            smx_synth_note_on(&syn, 33u, 110u, (f1 & 1u) != 0u, false);
            float pk = 0.0f;
            for (int b = 0; b < 8; ++b) {
                smx_synth_render(&syn, buf, 256u);
                check_finite_buf(buf, 256u);
                for (uint32_t i = 0u; i < 256u; ++i) {
                    if (fabsf(buf[i]) > pk) pk = fabsf(buf[i]);
                }
            }
            assert(pk > 0.02f);
            /* Test legato slide to octave up */
            smx_synth_note_on(&syn, 45u, 120u, true, true);
            smx_synth_render(&syn, buf, 256u);
            check_finite_buf(buf, 256u);
            smx_synth_note_off(&syn);
            smx_synth_render(&syn, buf, 256u);
            check_finite_buf(buf, 256u);
        }
    }

    /* Extreme torture test: Reso 127 + FM 127 + Ring 127 + Drive 127 + Warm 127 + Bright 127 + Contour 127 */
    smx_patch_t ext;
    smx_preset_get(18u, &ext);
    ext.v[P_RESO] = 127; ext.v[P_FM] = 127; ext.v[P_RING] = 127; ext.v[P_NOISE] = 127;
    ext.v[P_FDRV] = 127; ext.v[P_DRIVE] = 127; ext.v[P_WARM] = 127; ext.v[P_BRIGHT] = 127;
    ext.v[P_CONTOUR] = 127; ext.v[P_FENV] = 63; ext.v[P_LEVEL] = 127;
    smx_synth_load_patch(&syn, &ext);
    smx_synth_note_on(&syn, 28u, 127u, true, false);
    double dc = 0.0;
    for (int b = 0; b < 32; ++b) {
        smx_synth_set_cv(&syn, SMX_CV_CUTOFF, (b & 1) ? 1.0f : -1.0f);
        smx_synth_render(&syn, buf, 256u);
        check_finite_buf(buf, 256u);
        for (uint32_t i = 0u; i < 256u; ++i) dc += (double)buf[i];
    }
    dc /= (32.0 * 256.0);
    assert(fabs(dc) < 0.02);
    printf("  [PASS] SubTractor voice, Dual Filter, LFOs & extreme stress (0 NaNs, DC=%.5f)\n", dc);
}

static void test_missing_fundamental_psychoacoustics(void)
{
    /* Verify that a pure 55 Hz sine-bass in FM1 SPK mode generates audible harmonic energy in 90-340 Hz */
    static smx_synth_t syn;
    static float buf[256];
    smx_synth_init(&syn, 44118.0f);
    smx_synth_set_speaker(&syn, 0u); /* FM1 SPK */

    smx_patch_t p;
    smx_preset_get(43u, &p); /* Dub SoundSystem (Sine/Tri sub) */
    p.v[P_WARM] = 85;
    smx_synth_load_patch(&syn, &p);
    smx_synth_note_on(&syn, 33u, 115u, false, false); /* A1 = 55 Hz */

    smx_svf_t bp_lo, bp_hi;
    smx_svf_reset(&bp_lo); smx_svf_reset(&bp_hi);
    smx_svf_set_g(&bp_lo, smx_g_of(95.0f, 1.0f / 44118.0f), 1.4142f);
    smx_svf_set_g(&bp_hi, smx_g_of(340.0f, 1.0f / 44118.0f), 1.4142f);

    double tot_e = 0.0, mf_e = 0.0;
    for (int b = 0; b < 40; ++b) {
        smx_synth_render(&syn, buf, 256u);
        check_finite_buf(buf, 256u);
        if (b >= 4) {
            for (uint32_t i = 0u; i < 256u; ++i) {
                float s = buf[i];
                tot_e += (double)s * (double)s;
                smx_svf_run(&bp_lo, s);
                smx_svf_run(&bp_hi, bp_lo.hp);
                float h = bp_hi.lp;
                mf_e += (double)h * (double)h;
            }
        }
    }
    double ratio_db = 10.0 * log10((mf_e + 1e-12) / (tot_e + 1e-12));
    assert(tot_e > 1.0);
    assert(ratio_db > -18.0); /* Missing-fundamental band clearly present for FM-1 internal speaker! */
    printf("  [PASS] Missing Fundamental exciter on 55Hz sub: 95-340Hz ratio = %.2f dB\n", ratio_db);
}

static void test_micro_variation_keeps_weight(void)
{
    uint32_t rng = 0x12345678u;
    for (uint8_t pr = 0u; pr < SMX_PRESETS; ++pr) {
        smx_patch_t orig, var;
        smx_preset_get(pr, &orig);
        var = orig;
        smx_patch_mutate(&var, &rng, 60u);
        assert(var.v[P_CUT] >= 14);
        assert(var.v[P_SUBLVL] >= (orig.v[P_SUBLVL] * 9) / 10);
        assert(var.v[P_LEVEL] == orig.v[P_LEVEL]);
    }
    printf("  [PASS] Micro-variation preserves bass weight across all 64 presets\n");
}

int main(void)
{
    printf("=== test_smx_dsp_synth ===\n");
    test_wavetables();
    test_subtractor_modes_and_extreme_stress();
    test_missing_fundamental_psychoacoustics();
    test_micro_variation_keeps_weight();
    printf("ALL DSP & SYNTH TESTS PASSED!\n");
    return 0;
}

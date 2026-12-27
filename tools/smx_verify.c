/* SUBMATRIX Offline Multi-Band Acoustic & Speaker-Safety Verifier (All 64 Presets + 16 Patterns) */
#include "smx/engine.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void write_u16(FILE *f, uint16_t v)
{
    uint8_t b[2] = { (uint8_t)(v & 0xFFu), (uint8_t)(v >> 8) };
    fwrite(b, 1u, 2u, f);
}
static void write_u32(FILE *f, uint32_t v)
{
    uint8_t b[4] = { (uint8_t)(v & 0xFFu), (uint8_t)((v >> 8) & 0xFFu),
                     (uint8_t)((v >> 16) & 0xFFu), (uint8_t)(v >> 24) };
    fwrite(b, 1u, 4u, f);
}

typedef struct {
    double rms_db;
    double peak;
    double sub35_rel_db;   /* energy < 35 Hz relative to total (cone protection) */
    double mf_rel_db;      /* energy 90-360 Hz relative to total (FM-1 internal speaker weight) */
    double hi45_rel_db;    /* energy > 4500 Hz relative to total (anti-harshness) */
    double dc;
    int    nans;
    int    hard_clips;
} smx_metrics_t;

static void init_meters(smx_svf_t *lp35, smx_svf_t *hp90, smx_svf_t *lp360, smx_svf_t *hp4500, float sr)
{
    float inv = 1.0f / sr;
    smx_svf_reset(lp35); smx_svf_reset(hp90); smx_svf_reset(lp360); smx_svf_reset(hp4500);
    smx_svf_set_g(lp35,   smx_g_of(35.0f, inv),   1.4142f);
    smx_svf_set_g(hp90,   smx_g_of(90.0f, inv),   1.4142f);
    smx_svf_set_g(lp360,  smx_g_of(360.0f, inv),  1.4142f);
    smx_svf_set_g(hp4500, smx_g_of(4500.0f, inv), 1.4142f);
}

static smx_metrics_t measure_preset(uint8_t idx, uint8_t speaker_mode)
{
    static smx_engine_t eng;
    const uint32_t sr = 44118u;
    smx_engine_init(&eng, sr);
    eng.data.g.speaker_mode = speaker_mode;
    eng.data.g.fx.scr_mix = 24u;
    eng.data.g.fx.cho_mix = 0u; eng.data.g.fx.dly_mix = 0u; eng.data.g.fx.rev_mix = 0u;
    smx_engine_load_preset(&eng, idx);
    smx_engine_sync_params(&eng);

    /* Play a standardized bass audition phrase: E1 (41Hz), A1 (55Hz), C2 (65Hz), A1->A2 Slide+Accent */
    static const uint8_t notes[8] = { 28u, 33u, 36u, 33u, 45u, 33u, 31u, 33u };
    smx_svf_t lp35, hp90, lp360, hp4500;
    init_meters(&lp35, &hp90, &lp360, &hp4500, (float)sr);

    float blk[512];
    smx_metrics_t m;
    memset(&m, 0, sizeof(m));
    double e_tot = 0.0, e_sub35 = 0.0, e_mf = 0.0, e_hi = 0.0, dc_sum = 0.0;
    uint32_t total_samples = 0u;

    for (int step = 0; step < 8; ++step) {
        bool acc = (step == 4 || step == 7);
        bool leg = (step == 4);
        smx_synth_note_on(&eng.synth, notes[step], acc ? 120u : 104u, acc, leg);
        /* Hold ~260ms, release ~60ms (total ~320ms per note = 55 blocks of 256) */
        for (int b = 0; b < 55; ++b) {
            if (b == 44 && step != 3) smx_synth_note_off(&eng.synth);
            smx_engine_process(&eng, blk, 256u);
            for (uint32_t i = 0u; i < 256u; ++i) {
                float l = blk[2u * i], r = blk[2u * i + 1u];
                if (!isfinite(l) || !isfinite(r)) { m.nans++; continue; }
                float a = fmaxf(fabsf(l), fabsf(r));
                if (a > m.peak) m.peak = a;
                if (a > 0.999f) m.hard_clips++;
                float mono = 0.5f * (l + r);
                dc_sum += (double)mono;
                e_tot += (double)mono * (double)mono;
                smx_svf_run(&lp35, mono);
                smx_svf_run(&hp90, mono);
                smx_svf_run(&lp360, hp90.hp);
                smx_svf_run(&hp4500, mono);
                e_sub35 += (double)lp35.lp * (double)lp35.lp;
                e_mf    += (double)lp360.lp * (double)lp360.lp;
                e_hi    += (double)hp4500.hp * (double)hp4500.hp;
                total_samples++;
            }
        }
    }
    double ms = e_tot / (double)(total_samples ? total_samples : 1u);
    m.rms_db       = 10.0 * log10(ms + 1e-12);
    m.sub35_rel_db = 10.0 * log10((e_sub35 + 1e-12) / (e_tot + 1e-12));
    m.mf_rel_db    = 10.0 * log10((e_mf + 1e-12) / (e_tot + 1e-12));
    m.hi45_rel_db  = 10.0 * log10((e_hi + 1e-12) / (e_tot + 1e-12));
    m.dc           = fabs(dc_sum / (double)(total_samples ? total_samples : 1u));
    return m;
}

static bool render_pattern_wav(const char *path, uint8_t slot, bool use_stack, uint32_t secs)
{
    static smx_engine_t eng;
    const uint32_t sr = 44118u;
    smx_engine_init(&eng, sr);
    if (use_stack) {
        eng.data.g.stack_mode = SMX_STACK_LOOP;
        eng.data.g.bpm = 128u;
        smx_engine_load_preset(&eng, 0u);
    } else {
        smx_seq_select_slot(&eng.seq, slot, true);
        eng.data.g.bpm = smx_factory_pattern_bpm(slot);
        smx_engine_load_preset(&eng, smx_factory_pattern_preset(slot));
    }
    smx_engine_sync_params(&eng);
    smx_seq_start(&eng.seq);

    FILE *f = path ? fopen(path, "wb") : NULL;
    uint32_t total_frames = sr * secs;
    if (f) {
        uint32_t data_bytes = total_frames * 4u;
        fwrite("RIFF", 1u, 4u, f); write_u32(f, 36u + data_bytes);
        fwrite("WAVE", 1u, 4u, f);
        fwrite("fmt ", 1u, 4u, f); write_u32(f, 16u); write_u16(f, 1u); write_u16(f, 2u);
        write_u32(f, sr); write_u32(f, sr * 4u); write_u16(f, 4u); write_u16(f, 16u);
        fwrite("data", 1u, 4u, f); write_u32(f, data_bytes);
    }

    float blk[512];
    int16_t pcm[512];
    float peak = 0.0f;
    double sq_sum = 0.0;
    uint32_t rem = total_frames;
    while (rem > 0u) {
        uint32_t n = (rem > 256u) ? 256u : rem;
        smx_engine_process(&eng, blk, n);
        for (uint32_t i = 0u; i < n * 2u; ++i) {
            float s = blk[i];
            if (!isfinite(s)) { if (f) fclose(f); return false; }
            float a = fabsf(s);
            if (a > peak) peak = a;
            sq_sum += (double)s * (double)s;
            if (s > 1.0f) s = 1.0f;
            if (s < -1.0f) s = -1.0f;
            pcm[i] = (int16_t)(s * 32767.0f);
        }
        if (f) fwrite(pcm, sizeof(int16_t), n * 2u, f);
        rem -= n;
    }
    if (f) fclose(f);
    double rms_db = 10.0 * log10(sq_sum / (double)(total_frames * 2u) + 1e-12);
    if (path) printf("  [WAV] %-40s peak=%.4f rms=%.2f dBFS\n", path, peak, rms_db);
    return (peak <= 0.985f && peak >= 0.15f && rms_db >= -16.0 && rms_db <= -5.5);
}

int main(int argc, char **argv)
{
    const char *dir = (argc > 1) ? argv[1] : NULL;
    int fails = 0;
    double min_rms = 0.0, max_rms = -99.0, worst_pk = 0.0, min_mf = 0.0, max_sub35 = -99.0, max_hi = -99.0;

    printf("=== SUBMATRIX 64-Preset Acoustic & FM-1 Speaker Audit ===\n");
    for (uint8_t i = 0u; i < SMX_PRESETS; ++i) {
        smx_metrics_t m = measure_preset(i, 0u); /* FM1 SPK mode */
        if (m.rms_db < min_rms) min_rms = m.rms_db;
        if (m.rms_db > max_rms) max_rms = m.rms_db;
        if (m.peak > worst_pk) worst_pk = m.peak;
        if (m.mf_rel_db < min_mf) min_mf = m.mf_rel_db;
        if (m.sub35_rel_db > max_sub35) max_sub35 = m.sub35_rel_db;
        if (m.hi45_rel_db > max_hi) max_hi = m.hi45_rel_db;

        bool ok = (m.nans == 0) && (m.hard_clips == 0) &&
                  (m.peak <= 0.985) && (m.dc < 0.005) &&
                  (m.rms_db >= -10.5 && m.rms_db <= -6.8) &&
                  (m.sub35_rel_db <= -10.0) &&
                  (m.mf_rel_db >= -18.0) &&
                  (m.hi45_rel_db <= -10.0);
        if (!ok) {
            printf("  [FAIL] #%02u %-18s rms=%6.2f pk=%.4f sub35=%6.2f mf90_360=%6.2f hi45=%6.2f dc=%.4f\n",
                   (unsigned)i, smx_preset_name(i), m.rms_db, m.peak, m.sub35_rel_db, m.mf_rel_db, m.hi45_rel_db, m.dc);
            fails++;
        }
    }
    printf("Summary (64 presets, FM1 SPK): RMS=[%.2f .. %.2f] dBFS, MaxPeak=%.4f, WorstSub35=%.2f dB, MinMF90_360=%.2f dB, MaxHi45=%.2f dB, Fails=%d\n",
           min_rms, max_rms, worst_pk, max_sub35, min_mf, max_hi, fails);

    /* Verify all 16 factory patterns + Pattern Stack demo */
    int pat_fails = 0;
    for (uint8_t s = 0u; s < SMX_NUM_FACTORY_PATTERNS; ++s) {
        char pbuf[256];
        const char *wav = NULL;
        if (dir && (s == 0u || s == 2u || s == 5u || s == 8u)) {
            snprintf(pbuf, sizeof(pbuf), "%s/submatrix_pat_%02u.wav", dir, (unsigned)s);
            wav = pbuf;
        }
        if (!render_pattern_wav(wav, s, false, 4u)) {
            printf("  [FAIL] Factory pattern %02u (%s)\n", (unsigned)s, smx_factory_pattern_name(s));
            pat_fails++;
        }
    }
    if (dir) {
        char pbuf[256];
        snprintf(pbuf, sizeof(pbuf), "%s/submatrix_stack_demo.wav", dir);
        if (!render_pattern_wav(pbuf, 0u, true, 8u)) pat_fails++;
    }
    if (fails > 0 || pat_fails > 0) {
        printf("SUBMATRIX VERIFY FAILED (preset_fails=%d, pat_fails=%d)\n", fails, pat_fails);
        return 1;
    }
    printf("SUBMATRIX 64-PRESET + 16-PATTERN ACOUSTIC VERIFY: 100%% PASS!\n");
    return 0;
}

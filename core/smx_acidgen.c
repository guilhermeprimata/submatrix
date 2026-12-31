/* SUBMATRIX v2.0.0 - Layered Acid Line Generator & Independent Melody/Rhythm Alterers */
#include "smx/acid.h"
#include <string.h>

const smx_param_info_t smx_param_info[AP_COUNT] = {
    /* GLOBAL */
    [AP_BPM]        = { "BPM",    60, 200, 132 },
    [AP_SWING]      = { "SWING",  50,  75,  54 },
    [AP_LENGTH]     = { "LENGTH",  0,   3,   1 }, /* 0=8, 1=16, 2=32, 3=64 */
    [AP_COMPLEXITY] = { "CMPLX",   0, 100,  42 },
    /* ENVELOPE */
    [AP_ENV_A]      = { "ATTACK",  0, 100,   2 },
    [AP_ENV_D]      = { "DECAY",   0, 100,  58 },
    [AP_ENV_S]      = { "SUSTN",   0, 100,  62 },
    [AP_ENV_R]      = { "RELSE",   0, 100,  22 },
    /* ASPECT */
    [AP_WAVE]       = { "WAVE",    0, 100,   0 }, /* 0=Saw, 100=303 Square */
    [AP_CONTOUR]    = { "CONTUR",  0, 100,  42 },
    [AP_WARM]       = { "WARM",    0, 100,  56 },
    [AP_SATUR]      = { "SATUR",   0, 100,  28 },
    /* PATTERN */
    [AP_DENSITY]    = { "DENSTY", 15, 100,  72 },
    [AP_RANGE]      = { "RANGE",   1,   3,   2 },
    [AP_SLIDE]      = { "SLIDE",   0, 100,  34 },
    [AP_CHAOS]      = { "CHAOS",   0, 100,  20 },
    /* AUDIO */
    [AP_COMP]       = { "COMP",    0, 100,  30 },
    [AP_DIST]       = { "DIST",    0, 100,  22 },
    [AP_REVERB]     = { "REVERB",  0, 100,  14 },
    [AP_DELAY]      = { "DELAY",   0, 100,  18 },
    /* 6 TOP TB-303 KNOBS */
    [AP_CUTOFF]     = { "CUTOFF",  0, 100,  36 },
    [AP_RESO]       = { "RESO",    0, 100,  68 },
    [AP_ENVMOD]     = { "ENVMOD",  0, 100,  62 },
    [AP_DECAY]      = { "F.DEC",   0, 100,  38 },
    [AP_TUNE]       = { "TUNE",  -12,  12,   0 },
    [AP_ACCENT]     = { "ACCENT",  0, 100,  74 }
};

static const int8_t k_scales[SMX_SC_COUNT][7] = {
    { 0, 2, 3, 5, 7,  8, 10 }, /* Minor */
    { 0, 1, 3, 5, 7,  8, 10 }, /* Phrygian (classic dark 303) */
    { 0, 2, 3, 5, 7,  9, 10 }, /* Dorian */
    { 0, 3, 5, 7, 10, 0,  7 }, /* Minor Pentatonic */
    { 0, 3, 5, 6, 7, 10,  7 }, /* Blues */
    { 0, 1, 3, 4, 6,  7, 10 }  /* Acid Chromatic (used only at high Chaos) */
};

static const char *const k_scale_names[SMX_SC_COUNT] = {
    "MINOR", "PHRYG", "DORIAN", "PENTA", "BLUES", "CHROM"
};

const char *smx_scale_name(uint8_t scale)
{
    return k_scale_names[scale % SMX_SC_COUNT];
}

uint8_t smx_track_length_steps(const smx_track_t *t)
{
    static const uint8_t lens[4] = { 8u, 16u, 32u, 64u };
    uint8_t idx = (uint8_t)smx_clampi(t->p[AP_LENGTH], 0, 3);
    return lens[idx];
}

uint8_t smx_step_to_midi(const smx_track_t *t, const smx_step_t *st)
{
    if (st && (st->m_flags & SMX_MF_RAW_MIDI)) return (uint8_t)smx_clampi((int)st->oct, 24, 72);
    uint8_t sc = t->scale % SMX_SC_COUNT;
    int deg = st->degree;
    int oct_wrap = 0;
    while (deg < 0)  { deg += 7; oct_wrap--; }
    while (deg >= 7) { deg -= 7; oct_wrap++; }
    int semi = (int)t->root + (int)k_scales[sc][deg] + 12 * ((int)st->oct + oct_wrap);
    return (uint8_t)smx_clampi(semi, 24, 72);
}

static uint8_t pick_acid_degree(uint32_t *rng, uint8_t range_oct, uint8_t chaos, int8_t *out_oct)
{
    uint32_t r = smx_rng_range(rng, 100u);
    uint8_t deg = 0u;
    int8_t oct = 0;

    /* Classical 303 bias: heavy anchor on Root (~40%), 7th & 5th & 3rd next, rare 2nd/6th */
    if (r < 40u)      deg = 0u;
    else if (r < 58u) deg = 6u; /* b7 / tension */
    else if (r < 74u) deg = 4u; /* 5th */
    else if (r < 86u) deg = 2u; /* b3 */
    else if (r < 93u) deg = 1u; /* b2/2 */
    else if (r < 97u) deg = 3u; /* 4th */
    else              deg = 5u;

    /* Chaos widens degree variety */
    if (chaos > 35u && smx_rng_range(rng, 100u) < (uint32_t)(chaos / 2u)) {
        deg = (uint8_t)smx_rng_range(rng, 7u);
    }

    /* Octave jumping shaped by RANGE (1..3 octaves) */
    uint32_t r_oct = smx_rng_range(rng, 100u);
    if (range_oct <= 1u) {
        oct = 0;
    } else if (range_oct == 2u) {
        oct = (r_oct < 65u) ? 0 : 1;
    } else {
        if (r_oct < 50u)      oct = 0;
        else if (r_oct < 82u) oct = 1;
        else                  oct = 2;
    }
    *out_oct = oct;
    return deg;
}

static void gen_rhythm_layer(smx_track_t *t, uint32_t *rng)
{
    uint8_t len = smx_track_length_steps(t);
    uint8_t density = (uint8_t)smx_clampi(t->p[AP_DENSITY], 15, 100);
    uint8_t cmplx   = (uint8_t)smx_clampi(t->p[AP_COMPLEXITY], 0, 100);
    uint8_t chaos   = (uint8_t)smx_clampi(t->p[AP_CHAOS], 0, 100);

    /* Iconic 16-step acid rhythm templates */
    static const uint16_t k_acid_masks[8] = {
        0xF5B7u, 0xDDBBu, 0xFFFFu, 0x5ADBu,
        0x7775u, 0xD75Du, 0xB5B5u, 0xEEDBu
    };
    uint16_t base_mask = k_acid_masks[smx_rng_range(rng, 8u)];
    uint32_t motif_len = (cmplx < 30u) ? 4u : ((cmplx < 70u) ? 8u : 16u);

    uint8_t m_flags[16];
    uint8_t m_gate[16];
    for (uint8_t i = 0u; i < 16u; ++i) {
        bool hit = false;
        if (i == 0u) {
            hit = true; /* Beat 1 always hits! */
        } else {
            bool templ = ((base_mask >> (i % motif_len)) & 1u) != 0u;
            uint32_t prob = templ ? (density + 18u) : (density > 35u ? (density - 30u) : 8u);
            if (prob > 98u) prob = 98u;
            hit = (smx_rng_range(rng, 100u) < prob);
        }

        uint8_t rf = 0u;
        uint8_t gt = (uint8_t)(46u + smx_rng_range(rng, 22u));
        if (hit) {
            rf |= SMX_RF_ON;
            /* Syncopated offbeat / turnaround accents feel quintessential 303 */
            uint32_t acc_p = ((i & 3u) == 2u || (i & 3u) == 3u) ? 36u : 14u;
            if (chaos > 50u) acc_p += 14u;
            if (smx_rng_range(rng, 100u) < acc_p) rf |= SMX_RF_ACCENT;

            if (i > 0u && (m_flags[i - 1u] & SMX_RF_ON) && smx_rng_range(rng, 100u) < 16u) {
                rf |= SMX_RF_TIE;
                gt = 95u;
            }
        }
        m_flags[i] = rf;
        m_gate[i]  = gt;
    }

    for (uint8_t s = 0u; s < SMX_STEPS; ++s) {
        uint8_t pos = (uint8_t)(s % 16u);
        uint8_t rf  = m_flags[pos];
        uint8_t gt  = m_gate[pos];

        /* Phrase development for 32/64 step loops according to Complexity */
        if (s < len && s >= 16u && smx_rng_range(rng, 100u) < (uint32_t)(cmplx / 2u)) {
            if (s > 0u && (s % 16u) != 0u && smx_rng_range(rng, 3u) == 0u) rf ^= SMX_RF_ACCENT;
            else if (s >= len - 2u) rf |= SMX_RF_ON | SMX_RF_ACCENT; /* turnaround energy */
        }
        if (s == 0u) rf |= SMX_RF_ON;
        t->steps[s].r_flags = rf;
        t->steps[s].gate = gt;
    }
}

static void gen_melody_layer(smx_track_t *t, uint32_t *rng)
{
    uint8_t len   = smx_track_length_steps(t);
    uint8_t range = (uint8_t)smx_clampi(t->p[AP_RANGE], 1, 3);
    uint8_t slide = (uint8_t)smx_clampi(t->p[AP_SLIDE], 0, 100);
    uint8_t chaos = (uint8_t)smx_clampi(t->p[AP_CHAOS], 0, 100);
    uint8_t cmplx = (uint8_t)smx_clampi(t->p[AP_COMPLEXITY], 0, 100);

    /* Root E1..D2 & Scale */
    static const uint8_t k_roots[10] = { 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 38u };
    t->root = k_roots[smx_rng_range(rng, 10u)];
    if (chaos >= 65u && smx_rng_range(rng, 3u) == 0u) {
        t->scale = SMX_SC_ACIDCHROM;
    } else {
        t->scale = (uint8_t)smx_rng_range(rng, SMX_SC_ACIDCHROM);
    }

    uint32_t motif_len = (cmplx < 30u) ? 4u : ((cmplx < 70u) ? 8u : 16u);
    int8_t m_deg[16], m_oct[16];
    uint8_t m_mf[16];

    for (uint8_t i = 0u; i < 16u; ++i) {
        if (i == 0u) {
            m_deg[i] = 0;
            m_oct[i] = 0;
        } else {
            m_deg[i] = (int8_t)pick_acid_degree(rng, range, chaos, &m_oct[i]);
        }
        m_mf[i] = (smx_rng_range(rng, 100u) < slide) ? SMX_MF_SLIDE : 0u;
    }

    /* Bar harmonic lift on A-A'-B-turnaround loops (32/64 steps) */
    static const int8_t bar_shift[4] = { 0, 0, 2, -1 };
    for (uint8_t s = 0u; s < SMX_STEPS; ++s) {
        uint8_t pos = (uint8_t)(s % motif_len);
        uint8_t bar = (uint8_t)(s / 16u);
        int8_t deg = m_deg[pos];
        int8_t oct = m_oct[pos];
        uint8_t mf = m_mf[pos];

        if (len >= 32u && s >= 16u) {
            if (cmplx > 25u && smx_rng_range(rng, 100u) < (uint32_t)(cmplx / 3u)) {
                deg = (int8_t)(deg + bar_shift[bar & 3u]);
            }
            if (s >= len - 2u) {
                deg = (s == len - 1u) ? 6 : 4; /* 5th -> b7 pull back into bar 1 root */
                oct = 0;
            }
        }
        if (s == 0u) { deg = 0; oct = 0; }
        t->steps[s].degree  = deg;
        t->steps[s].oct     = oct;
        t->steps[s].m_flags = mf;
    }
    /* Rule: slide only makes sense into another active step (cleaned cleanly at step firing & explicitly normalized) */
    for (uint8_t s = 0u; s < len; ++s) {
        uint8_t nxt = (uint8_t)((s + 1u) % len);
        if (!(t->steps[s].r_flags & SMX_RF_ON) || !(t->steps[nxt].r_flags & SMX_RF_ON)) {
            t->steps[s].m_flags &= (uint8_t)~SMX_MF_SLIDE;
        }
    }
}

void smx_track_init_default(smx_track_t *t, uint32_t *rng)
{
    if (!t) return;
    memset(t, 0, sizeof(*t));
    for (uint8_t i = 0u; i < AP_COUNT; ++i) t->p[i] = smx_param_info[i].def;
    smx_gen_full(t, rng);
}

void smx_gen_randomize_params(smx_track_t *t, uint32_t *rng)
{
    if (!t || !rng) return;
    /* Randomize production parameters inside musical acid ranges (BPM 118..140!) */
    t->p[AP_BPM]        = (int16_t)(118 + (int)smx_rng_range(rng, 23u));
    t->p[AP_SWING]      = (int16_t)(50 + (int)smx_rng_range(rng, 16u));
    /* Length bias towards 16/32 steps */
    uint32_t lr = smx_rng_range(rng, 100u);
    t->p[AP_LENGTH]     = (lr < 12u) ? 0 : ((lr < 68u) ? 1 : ((lr < 90u) ? 2 : 3));
    t->p[AP_COMPLEXITY] = (int16_t)(15 + (int)smx_rng_range(rng, 75u));

    t->p[AP_ENV_A]      = (int16_t)smx_rng_range(rng, 10u);
    t->p[AP_ENV_D]      = (int16_t)(42 + (int)smx_rng_range(rng, 45u));
    t->p[AP_ENV_S]      = (int16_t)(42 + (int)smx_rng_range(rng, 52u));
    t->p[AP_ENV_R]      = (int16_t)(12 + (int)smx_rng_range(rng, 30u));

    t->p[AP_WAVE]       = (smx_rng_range(rng, 2u) == 0u) ? (int16_t)smx_rng_range(rng, 25u)
                                                         : (int16_t)(75 + (int)smx_rng_range(rng, 26u));
    t->p[AP_CONTOUR]    = (int16_t)(25 + (int)smx_rng_range(rng, 55u));
    t->p[AP_WARM]       = (int16_t)(42 + (int)smx_rng_range(rng, 45u));
    t->p[AP_SATUR]      = (int16_t)(15 + (int)smx_rng_range(rng, 55u));

    t->p[AP_DENSITY]    = (int16_t)(52 + (int)smx_rng_range(rng, 44u));
    t->p[AP_RANGE]      = (int16_t)(1 + (int)smx_rng_range(rng, 3u));
    t->p[AP_SLIDE]      = (int16_t)(18 + (int)smx_rng_range(rng, 50u));
    t->p[AP_CHAOS]      = (int16_t)smx_rng_range(rng, 55u);

    t->p[AP_COMP]       = (int16_t)(18 + (int)smx_rng_range(rng, 45u));
    t->p[AP_DIST]       = (int16_t)smx_rng_range(rng, 65u);
    t->p[AP_REVERB]     = (int16_t)smx_rng_range(rng, 35u);
    t->p[AP_DELAY]      = (int16_t)smx_rng_range(rng, 45u);

    /* Classic TB-303 squelchy sweet-spot ranges */
    t->p[AP_CUTOFF]     = (int16_t)(26 + (int)smx_rng_range(rng, 40u));
    t->p[AP_RESO]       = (int16_t)(50 + (int)smx_rng_range(rng, 42u));
    t->p[AP_ENVMOD]     = (int16_t)(40 + (int)smx_rng_range(rng, 55u));
    t->p[AP_DECAY]      = (int16_t)(20 + (int)smx_rng_range(rng, 58u));
    t->p[AP_TUNE]       = 0;
    t->p[AP_ACCENT]     = (int16_t)(55 + (int)smx_rng_range(rng, 40u));
}

void smx_gen_full(smx_track_t *t, uint32_t *rng)
{
    if (t) t->reserved = SMX_ORIGIN_GEN;
    if (!t || !rng) return;
    gen_rhythm_layer(t, rng);
    gen_melody_layer(t, rng);
    t->used = 1u;
}

void smx_gen_rhythm(smx_track_t *t, uint32_t *rng)
{
    /* GLO tap: generate NEW rhythm (gates/breaks/ties/accents) while preserving existing melody note stream in order! */
    if (!t || !rng) return;
    uint8_t len = smx_track_length_steps(t);
    int8_t  saved_deg[SMX_STEPS];
    int8_t  saved_oct[SMX_STEPS];
    uint8_t saved_mf[SMX_STEPS];
    uint8_t cnt = 0u;
    for (uint8_t s = 0u; s < len; ++s) {
        if (t->steps[s].r_flags & SMX_RF_ON) {
            saved_deg[cnt] = t->steps[s].degree;
            saved_oct[cnt] = t->steps[s].oct;
            saved_mf[cnt]  = t->steps[s].m_flags;
            cnt++;
        }
    }
    if (cnt == 0u) {
        saved_deg[0] = 0; saved_oct[0] = 0; saved_mf[0] = 0u;
        cnt = 1u;
    }

    gen_rhythm_layer(t, rng);

    /* Re-apply saved notes across the newly generated active steps */
    uint8_t idx = 0u;
    for (uint8_t s = 0u; s < len; ++s) {
        if (t->steps[s].r_flags & SMX_RF_ON) {
            t->steps[s].degree  = saved_deg[idx % cnt];
            t->steps[s].oct     = saved_oct[idx % cnt];
            t->steps[s].m_flags = saved_mf[idx % cnt];
            idx++;
        }
    }
    t->used = 1u;
}

void smx_gen_melody(smx_track_t *t, uint32_t *rng)
{
    /* GLO hold: generate NEW melody notes while keeping the current rhythm bit-for-bit intact! */
    if (!t || !rng) return;
    uint8_t saved_rf[SMX_STEPS];
    uint8_t saved_gate[SMX_STEPS];
    for (uint8_t s = 0u; s < SMX_STEPS; ++s) {
        saved_rf[s]   = t->steps[s].r_flags;
        saved_gate[s] = t->steps[s].gate;
    }
    gen_melody_layer(t, rng);
    for (uint8_t s = 0u; s < SMX_STEPS; ++s) {
        t->steps[s].r_flags = saved_rf[s];
        t->steps[s].gate    = saved_gate[s];
    }
    t->used = 1u;
}

void smx_alter_melody(smx_track_t *t, uint8_t level_1_4, uint32_t *rng)
{
    /* Alter melody ONLY on a fraction of steps (8%, 18%, 32%, 55%) — NEVER modifies rhythm/gates/accents! */
    if (!t || !rng) return;
    static const uint8_t k_prob[4] = { 8u, 18u, 32u, 55u };
    uint8_t prob  = k_prob[(level_1_4 > 0u && level_1_4 <= 4u) ? (level_1_4 - 1u) : 0u];
    uint8_t len   = smx_track_length_steps(t);
    uint8_t range = (uint8_t)smx_clampi(t->p[AP_RANGE], 1, 3);
    uint8_t chaos = (uint8_t)smx_clampi(t->p[AP_CHAOS], 0, 100);
    bool touched = false;

    for (uint8_t s = 0u; s < len; ++s) {
        if (smx_rng_range(rng, 100u) < prob) {
            uint32_t op = smx_rng_range(rng, 3u);
            if (op == 0u) {
                int8_t dummy_oct = 0;
                t->steps[s].degree = (int8_t)pick_acid_degree(rng, range, chaos, &dummy_oct);
            } else if (op == 1u && range > 1u) {
                t->steps[s].oct = (int8_t)((t->steps[s].oct + 1) % range);
            } else {
                uint8_t nxt = (uint8_t)((s + 1u) % len);
                if ((t->steps[s].r_flags & SMX_RF_ON) && (t->steps[nxt].r_flags & SMX_RF_ON)) {
                    t->steps[s].m_flags ^= SMX_MF_SLIDE;
                } else {
                    int8_t dummy_oct = 0;
                    t->steps[s].degree = (int8_t)pick_acid_degree(rng, range, chaos, &dummy_oct);
                }
            }
            touched = true;
        }
    }
    /* Guarantee at least 1 subtle melodic change on tap */
    if (!touched && len > 1u) {
        uint8_t s = (uint8_t)(1u + smx_rng_range(rng, len - 1u));
        int8_t dummy_oct = 0;
        t->steps[s].degree = (int8_t)pick_acid_degree(rng, range, chaos, &dummy_oct);
    }
}

void smx_alter_rhythm(smx_track_t *t, uint8_t level_1_4, uint32_t *rng)
{
    /* Alter rhythm ONLY on a fraction of steps (8%, 18%, 32%, 55%) — NEVER modifies degree/oct/slide! */
    if (!t || !rng) return;
    static const uint8_t k_prob[4] = { 8u, 18u, 32u, 55u };
    uint8_t prob = k_prob[(level_1_4 > 0u && level_1_4 <= 4u) ? (level_1_4 - 1u) : 0u];
    uint8_t len  = smx_track_length_steps(t);
    bool touched = false;

    for (uint8_t s = 1u; s < len; ++s) { /* preserve step 0 beat-1 anchor */
        if (smx_rng_range(rng, 100u) < prob) {
            uint32_t op = smx_rng_range(rng, 4u);
            if (op == 0u) {
                t->steps[s].r_flags ^= SMX_RF_ON;
            } else if (op == 1u) {
                t->steps[s].r_flags ^= SMX_RF_ACCENT;
            } else if (op == 2u) {
                t->steps[s].gate = (uint8_t)smx_clampi((int)t->steps[s].gate + (int)smx_rng_range(rng, 41u) - 20, 25, 96);
            } else if (t->steps[s - 1u].r_flags & SMX_RF_ON) {
                t->steps[s].r_flags ^= SMX_RF_TIE;
            }
            touched = true;
        }
    }
    if (!touched && len > 2u) {
        uint8_t s = (uint8_t)(1u + smx_rng_range(rng, len - 1u));
        t->steps[s].r_flags ^= (SMX_RF_ON | SMX_RF_ACCENT);
    }
    t->steps[0].r_flags |= SMX_RF_ON;
}


/* Musical INSPIRE / POLISH: extracts dominant scale & anchors from user recording,
 * preserves ~70% of user's notes & pocket, and elevates slides, accents, passing tones & turnaround! */
void smx_gen_inspire(smx_track_t *t, const smx_track_t *user_src, uint32_t *rng)
{
    if (!t || !user_src || !rng) return;
    *t = *user_src;
    uint8_t len = smx_track_length_steps(t);
    static const uint8_t k_insp_sc[4][7] = {
        { 0u, 2u, 3u, 5u, 7u, 8u, 10u }, /* Minor */
        { 0u, 2u, 3u, 5u, 7u, 9u, 10u }, /* Dorian */
        { 0u, 1u, 3u, 5u, 7u, 8u, 10u }, /* Phrygian */
        { 0u, 2u, 4u, 5u, 7u, 9u, 11u }  /* Major */
    };
    uint8_t pc[12];
    memset(pc, 0, sizeof(pc));
    uint8_t first_m = 33u, active = 0u;
    bool got = false;
    for (uint8_t s = 0u; s < len; ++s) {
        if (!(user_src->steps[s].r_flags & SMX_RF_ON)) continue;
        uint8_t m = smx_step_to_midi(user_src, &user_src->steps[s]);
        if (!got) { first_m = m; got = true; }
        pc[m % 12u]++;
        active++;
    }
    if (active == 0u) {
        smx_gen_full(t, rng);
        t->reserved = SMX_ORIGIN_INSPIRED;
        return;
    }
    uint8_t rpc = first_m % 12u, best_sc = 0u;
    int best_s = -1;
    for (uint8_t sc = 0u; sc < 4u; ++sc) {
        int score = 0;
        for (uint8_t d = 0u; d < 7u; ++d) score += pc[(rpc + k_insp_sc[sc][d]) % 12u];
        if (score > best_s) { best_s = score; best_sc = sc; }
    }
    uint8_t last_m = first_m;
    for (uint8_t s = 0u; s < len; ++s) {
        smx_step_t *st = &t->steps[s];
        bool on = (st->r_flags & SMX_RF_ON) != 0u;
        bool anchor = ((s & 3u) == 0u) || ((st->r_flags & SMX_RF_ACCENT) != 0u);
        if (on) {
            last_m = smx_step_to_midi(t, st);
            if (anchor || smx_rng_range(rng, 100u) < 72u) {
                if (anchor && smx_rng_range(rng, 100u) < 55u) st->r_flags |= SMX_RF_ACCENT;
                if (smx_rng_range(rng, 100u) < 28u && (t->steps[(s + 1u) % len].r_flags & SMX_RF_ON)) {
                    st->m_flags |= SMX_MF_SLIDE;
                }
            } else {
                int deg_pick = (int)smx_rng_range(rng, 7u);
                int near = (int)((33u / 12u) * 12u + rpc + k_insp_sc[best_sc][deg_pick]);
                while (near < (int)last_m - 6) near += 12;
                while (near > (int)last_m + 6) near -= 12;
                st->oct     = (int8_t)smx_clampi(near, 24, 72);
                st->m_flags = (uint8_t)((st->m_flags & ~SMX_MF_SLIDE) | SMX_MF_RAW_MIDI);
            }
        } else {
            bool bar_end = (len >= 16u) && (s >= len - 2u);
            uint32_t add_p = bar_end ? 52u : ((active < len / 4u) ? 26u : 12u);
            if (smx_rng_range(rng, 100u) < add_p) {
                uint8_t di = bar_end ? 4u : (uint8_t)smx_rng_range(rng, 7u);
                int near = (int)((33u / 12u) * 12u + rpc + k_insp_sc[best_sc][di]);
                while (near < (int)last_m - 6) near += 12;
                while (near > (int)last_m + 6) near -= 12;
                st->r_flags = SMX_RF_ON;
                st->gate    = bar_end ? 75u : 55u;
                st->oct     = (int8_t)smx_clampi(near, 24, 72);
                st->m_flags = SMX_MF_RAW_MIDI;
            }
        }
    }
    t->reserved = SMX_ORIGIN_INSPIRED;
}

/* SUBMATRIX - SubTractor-style heavy monophonic bass voice + missing-fundamental psychoacoustic exciter */
#include "smx/synth.h"
#include <string.h>

static const float k_sync_beats[12] = { 0.0f, 4.0f, 2.0f, 1.3333334f, 1.0f, 0.6666667f, 0.5f, 0.3333333f, 0.25f, 0.125f, 8.0f, 16.0f };

#define N(x) ((float)(x) * (1.0f / 127.0f))

static float atk_time(int8_t t) { return 0.0004f * smx_exp2((float)t * 0.0945f); }
static float dec_time(int8_t t) { return 0.006f * smx_exp2((float)t * 0.0866f); }

static float env_c8(float seconds, float sr) /* per-8-sample one-pole coefficient reaching ~95% in `seconds` */
{
    float tau = seconds * (1.0f / 3.0f);
    if (tau < 1e-4f) tau = 1e-4f;
    return 1.0f - smx_exp2(-8.0f * 1.4426950f / (tau * sr));
}

static void env_tick(smx_env_t *e, float ca, float cd, float sus, float cr)
{
    switch (e->stage) {
    case 1:
        e->lvl += (1.3f - e->lvl) * ca;
        if (e->lvl >= 1.0f) { e->lvl = 1.0f; e->stage = 2u; }
        break;
    case 2:
        e->lvl += (sus - e->lvl) * cd;
        if (smx_absf(e->lvl - sus) < 0.002f) { e->lvl = sus; e->stage = 3u; }
        break;
    case 3: e->lvl = sus; break;
    case 4:
        e->lvl += (0.0f - e->lvl) * cr;
        if (e->lvl < 0.0003f) { e->lvl = 0.0f; e->stage = 0u; }
        break;
    default: break;
    }
}

static float lfo_step(smx_lfo_t *l, uint8_t wave, float inc, uint32_t *rng)
{
    l->ph += inc;
    if (l->ph >= 1.0f) {
        l->ph -= (float)(int32_t)l->ph;
        l->rnd0 = l->rnd1;
        l->rnd1 = smx_rng_f(rng) * 2.0f - 1.0f;
    }
    float p = l->ph, v;
    switch (wave) {
    case LW_TRI:   v = (p < 0.5f) ? (4.0f * p - 1.0f) : (3.0f - 4.0f * p); break;
    case LW_SAWDN: v = 1.0f - 2.0f * p; break;
    case LW_SAWUP: v = 2.0f * p - 1.0f; break;
    case LW_SQR:   v = (p < 0.5f) ? 1.0f : -1.0f; break;
    case LW_SH:    v = l->rnd0; break;
    case LW_SMOOTH: v = l->rnd0 + (l->rnd1 - l->rnd0) * (p * p * (3.0f - 2.0f * p)); break;
    case LW_SINE:  v = smx_sin_tab[(uint32_t)(p * 256.0f) & 255u]; break;
    default:       v = (p < 0.25f) ? 1.0f : -1.0f; break;
    }
    l->val = v;
    return v;
}

static float lfo_inc(uint8_t rate, uint8_t sync, float bpm, float sr)
{
    float hz;
    if (sync == 0u || sync >= 12u) hz = 0.05f * smx_exp2((float)rate * 0.0709f);   /* 0.05..25 Hz */
    else hz = (bpm * (1.0f / 60.0f)) / k_sync_beats[sync];
    return 8.0f * hz / sr;
}

static void set_const_filters(smx_synth_t *s)
{
    const float k = 1.4142f;
    smx_svf_set_g(&s->prot, smx_g_of(s->speaker == 0u ? 44.0f : 32.0f, s->inv_sr), k);
    smx_svf_set_g(&s->ex_lp, smx_g_of(115.0f, s->inv_sr), k);
    smx_svf_set_g(&s->ex_hp, smx_g_of(40.0f, s->inv_sr), k);
    smx_svf_set_g(&s->ex_hp2, smx_g_of(90.0f, s->inv_sr), k);
    smx_svf_set_g(&s->ex_lp2, smx_g_of(340.0f, s->inv_sr), k);
    smx_svf_set_g(&s->contour, smx_g_of(330.0f, s->inv_sr), 1.0f);
}

void smx_synth_init(smx_synth_t *s, float sr)
{
    memset(s, 0, sizeof(*s));
    smx_wt_init();
    s->sr = sr; s->inv_sr = 1.0f / sr; s->bpm = 120.0f;
    s->rng = 0xC0FFEE11u;
    s->pitch_cur = s->pitch_tgt = 36.0f;
    s->note = 36u;
    s->speaker = 0u;
    for (uint32_t i = 0u; i < P_COUNT; ++i) s->p.v[i] = 0;
    s->p.v[P_CUT] = 80; s->p.v[P_AS] = 100; s->p.v[P_AD] = 60; s->p.v[P_AR] = 40; s->p.v[P_SUBLVL] = 90;
    s->p.v[P_SUBOCT] = 0; s->p.v[P_LEVEL] = 64; s->p.v[P_VEL] = 60;
    set_const_filters(s);
    s->ctrl_left = 0u;
}

void smx_synth_set_tempo(smx_synth_t *s, float bpm) { s->bpm = smx_clampf(bpm, 30.0f, 300.0f); }

void smx_synth_set_speaker(smx_synth_t *s, uint8_t mode)
{
    s->speaker = mode ? 1u : 0u;
    set_const_filters(s);
}

void smx_synth_load_patch(smx_synth_t *s, const smx_patch_t *p)
{
    s->p = *p;
    for (uint32_t i = 0u; i < P_COUNT; ++i) {
        int lo = smx_param_desc[i].min, hi = smx_param_desc[i].max;
        s->p.v[i] = (int8_t)smx_clampi(s->p.v[i], lo, hi);
    }
}

void smx_synth_note_on(smx_synth_t *s, uint8_t note, uint8_t vel, bool accent, bool legato)
{
    if (note < 8u) note = 8u;
    if (note > 100u) note = 100u;
    bool was_gate = s->gate;
    int gm = s->p.v[P_GMODE];
    bool glide = (legato && s->active) || (gm == GL_ALWAYS && s->active);
    s->note = note;
    s->pitch_tgt = (float)note;
    if (!glide) s->pitch_cur = (float)note;
    s->glide_ms_min = legato ? 60.0f : 0.0f;
    s->vel = (float)smx_clampi(vel, 1, 127) * (1.0f / 127.0f);
    s->accent = accent ? 1.0f : 0.0f;

    int rt = s->p.v[P_RETRIG];
    bool retrig = true;
    if (was_gate) {
        if (rt == 2) retrig = false;
        else if (rt == 0 && legato) retrig = false;
    }
    if (retrig) {
        if (s->aenv.lvl < 0.02f && !legato) { s->ph1 = 0.0f; s->ph2 = 0.0f; s->phs = 0.0f; }
        s->aenv.stage = 1u; s->fenv.stage = 1u; s->menv.stage = 1u;
    }
    s->gate = true;
    s->active = true;
}

void smx_synth_note_off(smx_synth_t *s)
{
    s->gate = false;
    if (s->aenv.stage) s->aenv.stage = 4u;
    if (s->fenv.stage) s->fenv.stage = 4u;
    if (s->menv.stage) s->menv.stage = 4u;
}

void smx_synth_all_off(smx_synth_t *s)
{
    smx_synth_note_off(s);
    s->aenv.lvl = s->fenv.lvl = s->menv.lvl = 0.0f;
    s->aenv.stage = s->fenv.stage = s->menv.stage = 0u;
    s->active = false;
    smx_svf_reset(&s->f1); smx_svf_reset(&s->f2); smx_svf_reset(&s->prot);
    smx_svf_reset(&s->ex_lp); smx_svf_reset(&s->ex_hp); smx_svf_reset(&s->ex_hp2); smx_svf_reset(&s->ex_lp2);
    smx_svf_reset(&s->contour);
    for (int i = 0; i < 4; ++i) s->lad.s[i] = 0.0f;
    s->ex_lvl = s->br_lp1 = s->br_lp2 = s->noise_lp = 0.0f;
}

void smx_synth_set_cv(smx_synth_t *s, uint8_t dest, float val)
{
    s->cv_dest = dest;
    s->cv_val = smx_clampf(val, -1.0f, 1.0f);
}

/* ------------------------------------------------------------------ control rate (every 8 samples) */
static void ctrl_tick(smx_synth_t *s)
{
    const int8_t *v = s->p.v;
    const float sr = s->sr;
    const float acc = s->accent;

    /* envelopes */
    float a_ca = env_c8(atk_time(v[P_AA]), sr);
    float a_cd = env_c8(dec_time(v[P_AD]), sr), a_cr = env_c8(dec_time(v[P_AR]), sr);
    float f_ca = env_c8(atk_time(v[P_FA]), sr);
    float f_cd = env_c8(dec_time(v[P_FD]) * (1.0f - 0.35f * acc), sr), f_cr = env_c8(dec_time(v[P_FR]), sr);
    float m_ca = env_c8(atk_time(v[P_MA]), sr);
    float m_cd = env_c8(dec_time(v[P_MD]), sr), m_cr = env_c8(dec_time(v[P_MR]), sr);
    env_tick(&s->aenv, a_ca, a_cd, N(v[P_AS]), a_cr);
    env_tick(&s->fenv, f_ca, f_cd, N(v[P_FS]), f_cr);
    env_tick(&s->menv, m_ca, m_cd, N(v[P_MS]), m_cr);
    if (s->aenv.stage == 0u && !s->gate) s->active = false;

    /* LFOs */
    float l1 = lfo_step(&s->l1, (uint8_t)v[P_L1W], lfo_inc((uint8_t)v[P_L1RATE], (uint8_t)v[P_L1SYNC], s->bpm, sr), &s->rng);
    float l2 = lfo_step(&s->l2, (uint8_t)v[P_L2W], lfo_inc((uint8_t)v[P_L2RATE], (uint8_t)v[P_L2SYNC], s->bpm, sr), &s->rng);
    float mod[LD_DESTS];
    for (int i = 0; i < LD_DESTS; ++i) mod[i] = 0.0f;
    if (v[P_L1DEST] > 0 && v[P_L1DEST] < LD_DESTS) mod[v[P_L1DEST]] += l1 * ((float)v[P_L1AMT] * (1.0f / 64.0f));
    if (v[P_L2DEST] > 0 && v[P_L2DEST] < LD_DESTS) mod[v[P_L2DEST]] += l2 * ((float)v[P_L2AMT] * (1.0f / 64.0f));

    /* matrix CV lane */
    float cv_cut = 0.0f, cv_ph = 0.0f, cv_res = 0.0f, cv_fm = 0.0f, cv_con = 0.0f, cv_warm = 0.0f, cv_pit = 0.0f;
    switch (s->cv_dest) {
    case SMX_CV_CUTOFF:  cv_cut = s->cv_val; break;
    case SMX_CV_PHASE:   cv_ph = s->cv_val; break;
    case SMX_CV_RESO:    cv_res = s->cv_val; break;
    case SMX_CV_FM:      cv_fm = s->cv_val; break;
    case SMX_CV_CONTOUR: cv_con = s->cv_val; break;
    case SMX_CV_WARM:    cv_warm = s->cv_val; break;
    case SMX_CV_PITCH:   cv_pit = s->cv_val; break;
    default: break;
    }

    /* mod envelope routing */
    float me = s->menv.lvl * ((float)v[P_MAMT] * (1.0f / 64.0f));
    float me_ph = 0.0f, me_fm = 0.0f, me_pit = 0.0f, me_mix = 0.0f, me_c2 = 0.0f, me_res = 0.0f;
    switch (v[P_MDEST]) {
    case MD_PHASE: me_ph = me; break;
    case MD_FM:    me_fm = me; break;
    case MD_PITCH: me_pit = me * 24.0f; break;
    case MD_MIX:   me_mix = me; break;
    case MD_CUT2:  me_c2 = me; break;
    case MD_RESO:  me_res = me; break;
    default: break;
    }

    /* glide */
    {
        float ms = 5.0f * smx_exp2((float)v[P_GLIDE] * 0.0669f);       /* 5..~450 ms */
        if (v[P_GLIDE] == 0) ms = 4.0f;
        if (ms < s->glide_ms_min) ms = s->glide_ms_min;
        float g8 = 1.0f - smx_exp2(-8.0f * 1.4427f / (ms * 0.001f * 0.4f * sr));
        s->pitch_cur += (s->pitch_tgt - s->pitch_cur) * g8;
    }

    float pitch = s->pitch_cur + mod[LD_PITCH] * 2.0f + me_pit + cv_pit * 12.0f;
    float pitch2 = pitch + (float)v[P_O2SEMI] + (float)v[P_O2FINE] * 0.01f + mod[LD_OSC2] * 2.0f;
    float hz1 = smx_midi_hz(pitch), hz2 = smx_midi_hz(pitch2);
    s->c_inc1 = hz1 * s->inv_sr; s->c_inc2 = hz2 * s->inv_sr;
    s->c_incs = s->c_inc1 * (v[P_SUBOCT] == 0 ? 0.5f : 0.25f);
    s->t1 = smx_wt_table((uint8_t)v[P_O1W], hz1, sr);
    s->t2 = smx_wt_table((uint8_t)v[P_O2W], hz2, sr);

    s->c_phase = smx_clampf(N(v[P_PHAMT]) * 0.5f + mod[LD_PHASE] * 0.5f + me_ph * 0.5f + cv_ph * 0.5f, 0.03f, 0.5f);
    s->c_fm    = smx_clampf(N(v[P_FM]) + mod[LD_FM] * 0.5f + me_fm + cv_fm * 0.5f, 0.0f, 1.0f) * 0.5f;
    s->c_mix   = smx_clampf(N(v[P_OMIX]) + mod[LD_MIX] * 0.5f + me_mix, 0.0f, 1.0f);
    s->c_ring  = N(v[P_RING]) * 1.2f;
    s->c_noise = N(v[P_NOISE]) * 0.6f;
    s->c_sub   = N(v[P_SUBLVL]);

    float reso = smx_clampf(N(v[P_RESO]) + mod[LD_RESO] * 0.5f + me_res * 0.5f + cv_res * 0.5f + acc * 0.12f, 0.0f, 1.0f);
    float warm = smx_clampf(N(v[P_WARM]) + mod[LD_WARM] * 0.5f + cv_warm * 0.5f, 0.0f, 1.0f);
    float cont = smx_clampf(N(v[P_CONTOUR]) + cv_con * 0.5f, 0.0f, 1.0f);
    s->c_warm = warm;
    s->c_contour = cont * 1.4f;
    s->c_bright = N(v[P_BRIGHT]);

    /* filter 1 */
    float fenv_amt = (float)v[P_FENV] * (1.0f / 64.0f) * 6.0f * (1.0f + 0.4f * acc);
    float oct1 = (float)v[P_CUT] * 0.0748f + fenv_amt * s->fenv.lvl
               + N(v[P_KBD]) * (s->pitch_cur - 60.0f) * (1.0f / 12.0f)
               + mod[LD_CUT1] * 3.0f + cv_cut * 3.0f;
    float fc1 = smx_clampf(25.0f * smx_exp2(oct1), 20.0f, 18000.0f);
    uint8_t ft = (uint8_t)v[P_F1TYPE];
    s->f1type = ft;
    float drive = N(v[P_FDRV]);
    s->c_fdrive = 1.0f + drive * 4.0f + acc * 0.6f;
    if (ft == F1_LP24) {
        float g = smx_g_of(fc1, s->inv_sr);
        float G = g / (1.0f + g);
        float k = 3.92f * reso;
        float G2 = G * G;
        s->lad.G = G; s->lad.k = k;
        s->lad.inv = 1.0f / (1.0f + k * G2 * G2);
        s->lad.comp = 1.0f + 0.6f * k;
    } else {
        float g = smx_g_of(fc1, s->inv_sr);
        smx_svf_set_g(&s->f1, g, 2.0f * (1.0f - 0.98f * reso));
    }
    s->c_sub_bypass = (ft == F1_LP24 || ft == F1_LP12) ? 0.0f : 0.6f;

    /* filter 2 (+contour) */
    s->f2type = (uint8_t)v[P_F2TYPE];
    if (s->f2type != F2_OFF) {
        float oct2 = (float)v[P_F2CUT] * 0.0748f + mod[LD_CUT2] * 3.0f + me_c2 * 4.0f
                   + cont * 1.5f * s->fenv.lvl;
        float fc2 = smx_clampf(25.0f * smx_exp2(oct2), 20.0f, 18000.0f);
        smx_svf_set_g(&s->f2, smx_g_of(fc2, s->inv_sr), 1.3f - 0.6f * reso);
    }

    /* output gain */
    float velg = (1.0f - N(v[P_VEL])) + N(v[P_VEL]) * s->vel;
    float lvl = smx_db_to_lin(((float)v[P_LEVEL] - 64.0f) * 0.375f);
    float tremolo = smx_maxf(0.0f, 1.0f + 0.5f * mod[LD_AMP]);
    s->c_amp_target = s->aenv.lvl * velg * lvl * tremolo * (1.0f + 0.2f * acc) * 1.35f;
    s->c_sat = 1.0f + warm * 1.6f + N(v[P_DRIVE]) * 3.0f + acc * 0.5f;
    s->c_sat_comp = 1.0f / (1.0f + 0.4f * (s->c_sat - 1.0f));
    s->c_exc = warm * 0.85f + (s->speaker == 0u ? 0.40f : 0.12f);
}

/* ------------------------------------------------------------------ audio rate */
static inline float sub_wave(uint8_t w, float p)
{
    if (w == 0u) {
        float idx = p * 256.0f; int32_t i0 = (int32_t)idx; float fr = idx - (float)i0; i0 &= 255;
        float a = smx_sin_tab[i0], b = smx_sin_tab[(i0 + 1) & 255];
        return a + (b - a) * fr;
    }
    if (w == 1u) return (p < 0.5f) ? (4.0f * p - 1.0f) : (3.0f - 4.0f * p);
    float idx = p * 256.0f; int32_t i0 = (int32_t)idx & 255;
    return smx_tanh(5.0f * smx_sin_tab[i0]);
}

static void render_chunk(smx_synth_t *s, float *out, uint32_t m, uint32_t rem)
{
    if (!s->active) {
        for (uint32_t i = 0u; i < m; ++i) out[i] = 0.0f;
        s->amp_prev = 0.0f;
        s->peak *= 0.999f;
        return;
    }
    const float amp0 = s->amp_prev;
    const float damp = (s->c_amp_target - amp0) * (1.0f / (float)(rem ? rem : 1u));
    float amp = amp0;
    const uint8_t phmode = (uint8_t)s->p.v[P_PHMODE];
    const uint8_t subw = (uint8_t)s->p.v[P_SUBW];
    const float mix = s->c_mix, imix = 1.0f - s->c_mix;
    const float exc = s->c_exc;
    const float br_a1 = 0.2603f, br_a2 = 0.6290f;   /* ~2.0 kHz / ~6.5 kHz one-poles @44.1k */
    float pk = s->peak;

    for (uint32_t i = 0u; i < m; ++i) {
        amp += damp;
        s->ph1 += s->c_inc1; if (s->ph1 >= 1.0f) s->ph1 -= 1.0f;
        s->ph2 += s->c_inc2; if (s->ph2 >= 1.0f) s->ph2 -= 1.0f;
        s->phs += s->c_incs; if (s->phs >= 1.0f) s->phs -= 1.0f;

        float o2 = smx_wt_read(s->t2, s->ph2);
        float p1 = s->ph1 + s->c_fm * o2;
        p1 -= (float)(int32_t)p1; if (p1 < 0.0f) p1 += 1.0f;
        float o1 = smx_wt_read(s->t1, p1);
        if (phmode != PH_OFF) {
            float pb = p1 + s->c_phase; if (pb >= 1.0f) pb -= 1.0f;
            float ob = smx_wt_read(s->t1, pb);
            o1 = (phmode == PH_SUB) ? (o1 - ob) * 0.65f : o1 * ob * 1.5f;
        }
        float core = o1 * imix + o2 * mix;
        core += s->c_ring * o1 * o2;
        if (s->c_noise > 0.0f) {
            float w = smx_rng_f(&s->rng) * 2.0f - 1.0f;
            s->noise_lp += 0.18f * (w - s->noise_lp);
            core += s->c_noise * s->noise_lp * 2.2f;
        }
        float sub = s->c_sub * sub_wave(subw, s->phs);
        float y;
        if (s->c_sub_bypass == 0.0f) { core += sub; sub = 0.0f; } else sub *= s->c_sub_bypass;

        /* filter 1 */
        float x = core * s->c_fdrive;
        switch (s->f1type) {
        case F1_LP24: {
            smx_ladder_t *L = &s->lad;
            float G = L->G;
            float S = (1.0f - G) * (G * G * G * L->s[0] + G * G * L->s[1] + G * L->s[2] + L->s[3]);
            float u = (x - L->k * S) * L->inv;
            u = smx_tanh(u);
            float in = u;
            for (int st = 0; st < 4; ++st) {
                float vv = G * (in - L->s[st]);
                float yy = vv + L->s[st];
                L->s[st] = yy + vv + SMX_DENORM;
                in = yy;
            }
            y = in * L->comp;
            break; }
        case F1_LP12: smx_svf_run(&s->f1, x); y = s->f1.lp; break;
        case F1_BP:   smx_svf_run(&s->f1, x); y = s->f1.bp * s->f1.k * 1.4f; break;
        case F1_HP:   smx_svf_run(&s->f1, x); y = s->f1.hp; break;
        default:      smx_svf_run(&s->f1, x); y = s->f1.lp + s->f1.hp; break;
        }
        y += sub;

        /* filter 2 */
        switch (s->f2type) {
        case F2_LP:    smx_svf_run(&s->f2, y); y = s->f2.lp; break;
        case F2_HP:    smx_svf_run(&s->f2, y); y = s->f2.hp; break;
        case F2_NOTCH: smx_svf_run(&s->f2, y); y = s->f2.lp + s->f2.hp; break;
        case F2_BP:    smx_svf_run(&s->f2, y); y = s->f2.bp * s->f2.k * 1.4f; break;
        default: break;
        }

        y *= amp;

        /* warmth / drive saturation */
        y = smx_tanh(y * s->c_sat) * s->c_sat_comp;

        /* cone protection HPF */
        smx_svf_run(&s->prot, y);
        y = s->prot.hp;

        /* missing-fundamental exciter: 40-115 Hz -> level-normalised asymmetric NL -> 90-340 Hz */
        smx_svf_run(&s->ex_lp, y);
        smx_svf_run(&s->ex_hp, s->ex_lp.lp);
        float e = s->ex_hp.hp;
        float ae = smx_absf(e);
        s->ex_lvl += (ae - s->ex_lvl) * (ae > s->ex_lvl ? 0.02f : 0.0015f);
        float en = e / (s->ex_lvl + 0.02f);
        float nl = smx_tanh(1.4f * en + 0.45f * en * en) * s->ex_lvl;
        smx_svf_run(&s->ex_hp2, nl);
        smx_svf_run(&s->ex_lp2, s->ex_hp2.hp);
        y += s->ex_lp2.lp * exc * 1.3f;

        /* contour (low-mid body bell) */
        if (s->c_contour > 0.001f) {
            smx_svf_run(&s->contour, y);
            y += s->c_contour * s->contour.k * s->contour.bp;
        }
        /* brightness (presence shelf, tamed above 6.5 kHz) */
        if (s->c_bright > 0.001f) {
            s->br_lp1 += br_a1 * (y - s->br_lp1);
            float hi = y - s->br_lp1;
            s->br_lp2 += br_a2 * (hi - s->br_lp2);
            y += s->c_bright * 1.1f * s->br_lp2;
        }

        float ay = smx_absf(y);
        pk = (ay > pk) ? ay : pk * 0.9997f;
        out[i] = y;

        if (++s->scope_div >= 6u) {
            s->scope_div = 0u;
            s->scope[s->scope_w] = (int8_t)smx_clampf(y * 100.0f, -127.0f, 127.0f);
            s->scope_w = (s->scope_w + 1u) % SMX_SCOPE_LEN;
        }
    }
    s->peak = pk;
    s->amp_prev = amp;
}

void smx_synth_render(smx_synth_t *s, float *out, uint32_t n)
{
    uint32_t done = 0u;
    while (done < n) {
        if (s->ctrl_left == 0u) { ctrl_tick(s); s->ctrl_left = SMX_CTRL_BLOCK; }
        uint32_t m = n - done;
        if (m > s->ctrl_left) m = s->ctrl_left;
        render_chunk(s, out + done, m, s->ctrl_left);
        s->ctrl_left -= m;
        done += m;
    }
}

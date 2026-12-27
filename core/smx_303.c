/* SUBMATRIX v2.0.0 - Authentic TB-303 Voice Engine (PolyBLEP + Transistor Square + 4-pole ZDF Diode Ladder + RC Accent/Slide + Missing-Fundamental) */
#include "smx/acid.h"
#include <string.h>

float smx_sin_tab[256];
static bool g_dsp_inited = false;

void smx_dsp_tables_init(void)
{
    if (g_dsp_inited) return;
    for (uint32_t i = 0u; i < 256u; ++i) {
        smx_sin_tab[i] = sinf(SMX_TWO_PI * (float)i * (1.0f / 256.0f));
    }
    g_dsp_inited = true;
}

static void set_voice_filters(smx_303_t *v)
{
    const float k = 1.4142f;
    smx_svf_set_g(&v->prot,    smx_g_of(v->speaker_mode == 0u ? 46.0f : 32.0f, v->inv_sr), k);
    smx_svf_set_g(&v->ex_lp,   smx_g_of(118.0f, v->inv_sr), k);
    smx_svf_set_g(&v->ex_hp,   smx_g_of(40.0f,  v->inv_sr), k);
    smx_svf_set_g(&v->ex_hp2,  smx_g_of(92.0f,  v->inv_sr), k);
    smx_svf_set_g(&v->ex_lp2,  smx_g_of(350.0f, v->inv_sr), k);
    smx_svf_set_g(&v->contour, smx_g_of(320.0f, v->inv_sr), 0.95f);
}

void smx_303_init(smx_303_t *v, float sr)
{
    if (!v) return;
    smx_dsp_tables_init();
    memset(v, 0, sizeof(*v));
    v->sr = (sr >= 8000.0f) ? sr : 44118.0f;
    v->inv_sr = 1.0f / v->sr;
    v->pitch_cur = 33.0f;
    v->pitch_tgt = 33.0f;
    v->sm_cut  = 0.36f;
    v->sm_res  = 0.62f;
    v->sm_envm = 0.60f;
    v->sm_dec  = 0.35f;
    v->sm_acc  = 0.72f;
    v->sm_wave = 0.0f;
    v->sm_warm = 0.55f;
    v->sm_cont = 0.42f;
    v->sm_sat  = 0.28f;
    v->sm_tune = 0.0f;
    set_voice_filters(v);
}

void smx_303_set_speaker(smx_303_t *v, uint8_t mode)
{
    if (!v) return;
    v->speaker_mode = mode ? 1u : 0u;
    set_voice_filters(v);
}

void smx_303_note_on(smx_303_t *v, uint8_t midi_note, bool accent, bool slide)
{
    if (!v) return;
    if (midi_note < 12u) midi_note = 12u;
    if (midi_note > 96u) midi_note = 96u;

    v->pitch_tgt = (float)midi_note;
    if (!slide || !v->active) {
        v->pitch_cur = (float)midi_note;
        v->ui_slide_amt = 0.0f;
    } else {
        v->ui_slide_amt = 1.0f;
    }

    if (!slide || !v->gate) {
        /* Fresh trigger: retrigger MEG + VCA; accumulate Accent RC capacitor on consecutive accents! */
        v->meg_lvl = 1.0f;
        v->accented_note = accent;
        if (accent) {
            v->acc_env = smx_clampf(v->acc_env * 0.55f + 1.0f, 0.0f, 1.55f);
            v->accent_cur = 1.0f;
            v->ui_accent_flash = 1.0f;
        } else {
            v->accent_cur = 0.0f;
        }
        v->vca_stage = 1u;
    } else {
        /* Slide transition: keep VCA & MEG sweeping cleanly; accent still boosts softly if marked */
        if (accent) {
            v->acc_env = smx_clampf(v->acc_env + 0.45f, 0.0f, 1.55f);
            v->accent_cur = 1.0f;
            v->ui_accent_flash = 0.8f;
        }
    }
    v->gate = true;
    v->active = true;
}

void smx_303_note_off(smx_303_t *v)
{
    if (!v) return;
    v->gate = false;
    if (v->vca_stage != 0u) v->vca_stage = 4u;
}

void smx_303_all_off(smx_303_t *v)
{
    if (!v) return;
    v->gate = false;
    v->active = false;
    v->vca_stage = 0u;
    v->vca_lvl = 0.0f;
    v->meg_lvl = 0.0f;
    v->acc_env = 0.0f;
    v->accent_cur = 0.0f;
    v->s[0] = v->s[1] = v->s[2] = v->s[3] = 0.0f;
    v->sqr_dc_x = v->sqr_dc_y = 0.0f;
    smx_svf_reset(&v->prot);
    smx_svf_reset(&v->ex_lp);
    smx_svf_reset(&v->ex_hp);
    smx_svf_reset(&v->ex_hp2);
    smx_svf_reset(&v->ex_lp2);
    smx_svf_reset(&v->contour);
    v->ex_lvl = 0.0f;
}

static void ctrl_update(smx_303_t *v, const smx_track_t *trk, float *out_amp, float *out_inc, float *out_sat, float *out_warm, float *out_cont)
{
    const int16_t *p = trk->p;
    const float sr = v->sr;

    /* Smooth knob targets (time constant ~12 ms -> zero zipper noise) */
    const float ks = 0.018f;
    v->sm_cut  += ((float)p[AP_CUTOFF]  * 0.01f - v->sm_cut)  * ks;
    v->sm_res  += ((float)p[AP_RESO]    * 0.01f - v->sm_res)  * ks;
    v->sm_envm += ((float)p[AP_ENVMOD]  * 0.01f - v->sm_envm) * ks;
    v->sm_dec  += ((float)p[AP_DECAY]   * 0.01f - v->sm_dec)  * ks;
    v->sm_acc  += ((float)p[AP_ACCENT]  * 0.01f - v->sm_acc)  * ks;
    v->sm_wave += ((float)p[AP_WAVE]    * 0.01f - v->sm_wave) * ks;
    v->sm_warm += ((float)p[AP_WARM]    * 0.01f - v->sm_warm) * ks;
    v->sm_cont += ((float)p[AP_CONTOUR] * 0.01f - v->sm_cont) * ks;
    v->sm_sat  += ((float)p[AP_SATUR]   * 0.01f - v->sm_sat)  * ks;
    v->sm_tune += ((float)p[AP_TUNE]            - v->sm_tune) * ks;

    /* Constant ~60 ms exponential Slide RC glide */
    float glide_c = 1.0f - smx_exp2(-8.0f * 1.442695f / (0.024f * sr));
    v->pitch_cur += (v->pitch_tgt - v->pitch_cur) * glide_c;
    v->ui_slide_amt *= 0.96f;
    v->ui_accent_flash *= 0.93f;

    float hz = smx_midi_hz(v->pitch_cur + v->sm_tune);
    *out_inc = smx_clampf(hz * v->inv_sr, 0.0001f, 0.40f);

    /* Filter MEG decay: 200 ms..2.5 s normal, fixed crisp ~200 ms on accented notes (classic 303 circuit) */
    float dec_sec = v->accented_note ? 0.19f : (0.19f * smx_exp2(v->sm_dec * 3.70f));
    float meg_c = 1.0f - smx_exp2(-8.0f * 1.442695f / (dec_sec * sr));
    v->meg_lvl += (0.0f - v->meg_lvl) * meg_c;

    /* Accent RC decay capacitor (~240 ms) */
    float acc_c = 1.0f - smx_exp2(-8.0f * 1.442695f / (0.24f * sr));
    v->acc_env += (0.0f - v->acc_env) * acc_c;

    /* VCA ADSR (from ENVELOPE page) */
    float a_sec = 0.0015f + 0.080f * ((float)p[AP_ENV_A] * 0.01f);
    float d_sec = 0.040f  * smx_exp2((float)p[AP_ENV_D] * 0.065f);
    float s_lvl = (float)p[AP_ENV_S] * 0.01f;
    float r_sec = 0.006f  * smx_exp2((float)p[AP_ENV_R] * 0.060f);

    float ca = 1.0f - smx_exp2(-8.0f * 1.442695f / (a_sec * 0.35f * sr));
    float cd = 1.0f - smx_exp2(-8.0f * 1.442695f / (d_sec * 0.35f * sr));
    float cr = 1.0f - smx_exp2(-8.0f * 1.442695f / (r_sec * 0.35f * sr));

    switch (v->vca_stage) {
    case 1u:
        v->vca_lvl += (1.25f - v->vca_lvl) * ca;
        if (v->vca_lvl >= 1.0f) { v->vca_lvl = 1.0f; v->vca_stage = 2u; }
        break;
    case 2u:
        v->vca_lvl += (s_lvl - v->vca_lvl) * cd;
        if (smx_absf(v->vca_lvl - s_lvl) < 0.002f) { v->vca_lvl = s_lvl; v->vca_stage = 3u; }
        break;
    case 3u:
        v->vca_lvl = s_lvl;
        break;
    case 4u:
        v->vca_lvl += (0.0f - v->vca_lvl) * cr;
        if (v->vca_lvl < 0.0003f) { v->vca_lvl = 0.0f; v->vca_stage = 0u; v->active = false; }
        break;
    default:
        v->vca_lvl = 0.0f;
        break;
    }

    /* Diode ladder cutoff: 20 Hz..5.5 kHz base + EnvMod sweep + Accent RC sweep! */
    float env_oct = v->sm_envm * 5.2f * v->meg_lvl;
    float acc_sweep = v->sm_acc * (0.45f + 1.15f * v->sm_res) * v->acc_env * 2.2f;
    float base_oct = v->sm_cut * 7.8f + env_oct + acc_sweep;
    float fc = smx_clampf(22.0f * smx_exp2(base_oct), 20.0f, 16000.0f);

    /* Iconic 303 diode ladder mismatch: first stage cutoff is ~1.45x higher -> 18 dB/oct upper slope */
    float t0 = smx_g_of(smx_minf(fc * 1.45f, 18500.0f), v->inv_sr);
    float t1 = smx_g_of(fc, v->inv_sr);
    v->g0   = t0 / (1.0f + t0);
    v->g123 = t1 / (1.0f + t1);
    /* Self-oscillation safely capped just below runaway */
    v->k_res = 3.72f * smx_clampf(v->sm_res, 0.0f, 1.0f);

    v->ui_cutoff_norm = smx_clampf(v->sm_cut + 0.35f * v->meg_lvl * v->sm_envm, 0.0f, 1.0f);
    v->ui_reso_norm   = v->sm_res;

    /* Accent boosts VCA cleanly */
    float acc_amp = 1.0f + v->accent_cur * v->sm_acc * 0.42f;
    *out_amp  = v->vca_lvl * acc_amp * (1.0f + 0.32f * v->sm_res);
    *out_sat  = 1.0f + v->sm_sat * 3.6f;
    *out_warm = v->sm_warm * 0.85f + (v->speaker_mode == 0u ? 0.38f : 0.10f);
    *out_cont = v->sm_cont * 1.25f;
}

void smx_303_render(smx_303_t *v, const smx_track_t *trk, float *out_mono, uint32_t n)
{
    if (!v || !trk || !out_mono || n == 0u) return;

    float amp = 0.0f, inc = 0.002f, sat = 1.0f, warm = 0.4f, cont = 0.4f;
    uint32_t done = 0u;

    while (done < n) {
        if (v->ctrl_left == 0u) {
            ctrl_update(v, trk, &amp, &inc, &sat, &warm, &cont);
            v->ctrl_left = SMX_CTRL_BLOCK;
        } else {
            ctrl_update(v, trk, &amp, &inc, &sat, &warm, &cont);
        }
        uint32_t m = n - done;
        if (m > v->ctrl_left) m = v->ctrl_left;

        if (!v->active) {
            for (uint32_t i = 0u; i < m; ++i) out_mono[done + i] = 0.0f;
            v->peak *= 0.992f;
            v->ctrl_left -= m;
            done += m;
            continue;
        }

        const float g0 = v->g0;
        const float g1 = v->g123;
        const float k  = v->k_res;
        const float wave = v->sm_wave;
        float pk = v->peak;

        for (uint32_t i = 0u; i < m; ++i) {
            v->phase += inc;
            if (v->phase >= 1.0f) v->phase -= 1.0f;

            /* 1. PolyBLEP Sawtooth (descending/ascending linear ramp with band-limited edge) */
            float saw = (2.0f * v->phase - 1.0f) - smx_polyblep(v->phase, inc);

            /* 2. Authentic TB-303 Transistor Square: feed saw through asymmetric clipping transistor! */
            float sq_raw = smx_tanh((saw + 0.16f) * 6.5f);
            float sq = sq_raw - v->sqr_dc_x + 0.996f * v->sqr_dc_y;
            v->sqr_dc_x = sq_raw;
            v->sqr_dc_y = sq;

            float osc = saw * (1.0f - wave) + sq * wave;

            /* 3. Pre-filter Analog Saturation (ASPECT -> SATUR) */
            float in = smx_tanh(osc * sat * 0.85f);

            /* 4. 4-Pole ZDF Diode Ladder Filter (303 character: asymmetric nonlinear feedback + decoupled g0) */
            float g1_2 = g1 * g1;
            float g1_3 = g1_2 * g1;
            float s_fb = g1_3 * (1.0f - g0) * v->s[0]
                       + g1_2 * (1.0f - g1) * v->s[1]
                       + g1   * (1.0f - g1) * v->s[2]
                       +        (1.0f - g1) * v->s[3];
            float denom = 1.0f + k * g0 * g1_3;
            float u = (in - k * s_fb) / denom;
            u = smx_tanh(u * 1.15f);

            /* Stage 1 (mismatched diode cutoff g0) */
            float v0 = g0 * (u - v->s[0]);
            float y0 = v0 + v->s[0];
            v->s[0] = y0 + v0;

            /* Stage 2 */
            float v1 = g1 * (smx_tanh(y0) - v->s[1]);
            float y1 = v1 + v->s[1];
            v->s[1] = y1 + v1;

            /* Stage 3 */
            float v2 = g1 * (y1 - v->s[2]);
            float y2 = v2 + v->s[2];
            v->s[2] = y2 + v2;

            /* Stage 4 */
            float v3 = g1 * (y2 - v->s[3]);
            float y3 = v3 + v->s[3];
            v->s[3] = y3 + v3;

            /* Mild low-end compensation so squelchy high-reso lines remain audible & fat on FM-1 */
            float y = y3 * amp * 1.65f;

            /* 5. Cone-Protection HPF + Missing Fundamental FM-1 Psychoacoustic Weight */
            smx_svf_run(&v->prot, y);
            y = v->prot.hp;

            smx_svf_run(&v->ex_lp, y);
            smx_svf_run(&v->ex_hp, v->ex_lp.lp);
            float e = v->ex_hp.hp;
            float ae = smx_absf(e);
            v->ex_lvl += (ae - v->ex_lvl) * (ae > v->ex_lvl ? 0.02f : 0.0015f);
            float en = e / (v->ex_lvl + 0.02f);
            float nl = smx_tanh(1.35f * en + 0.42f * en * en) * v->ex_lvl;
            smx_svf_run(&v->ex_hp2, nl);
            smx_svf_run(&v->ex_lp2, v->ex_hp2.hp);
            y += v->ex_lp2.lp * warm * 1.25f;

            /* 6. Low-mid Body Contour (220-550 Hz) */
            if (cont > 0.001f) {
                smx_svf_run(&v->contour, y);
                y += cont * v->contour.k * v->contour.bp;
            }

            float ay = smx_absf(y);
            if (ay > pk) pk = ay; else pk *= 0.9997f;
            out_mono[done + i] = y;

            if (++v->scope_div >= 4u) {
                v->scope_div = 0u;
                v->scope[v->scope_w] = (int8_t)smx_clampf(y * 110.0f, -127.0f, 127.0f);
                v->scope_w = (v->scope_w + 1u) % SMX_SCOPE_LEN;
            }
        }

        v->peak = pk;
        v->ctrl_left -= m;
        done += m;
    }
}

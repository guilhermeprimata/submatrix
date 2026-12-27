/* SUBMATRIX v2.0.0 - 1-Knob Audio FX Macros (Distortion, Compressor, Delay, Reverb) + Speaker Limiter */
#include "smx/fx.h"
#include <string.h>

static const uint16_t k_rev_len[SMX_REV_LINES] = { 1031u, 1483u, 1931u, 2357u };

static void set_fx_filters(smx_fx_t *f)
{
    const float k = 1.4142f;
    smx_svf_set_g(&f->hp34, smx_g_of(f->speaker == 0u ? 49.0f : 32.0f, f->inv_sr), k);
    for (int i = 0; i < 2; ++i) {
        smx_svf_set_g(&f->dly_hp[i], smx_g_of(180.0f, f->inv_sr), k);
        smx_svf_set_g(&f->rev_hp[i], smx_g_of(220.0f, f->inv_sr), k);
    }
}

void smx_fx_set_tempo(smx_fx_t *f, float bpm) { f->bpm = smx_clampf(bpm, 40.0f, 220.0f); }
void smx_fx_set_speaker(smx_fx_t *f, uint8_t mode) { f->speaker = mode ? 1u : 0u; set_fx_filters(f); }

void smx_fx_reset(smx_fx_t *f)
{
    memset(f->dly_buf, 0, sizeof(f->dly_buf));
    memset(f->rev_buf, 0, sizeof(f->rev_buf));
    memset(f->rev_lp,  0, sizeof(f->rev_lp));
    f->dist_lp = 0.0f;
    f->comp_env = 0.0f;
    f->dly_lp[0] = f->dly_lp[1] = 0.0f;
    smx_svf_reset(&f->hp34);
    for (int i = 0; i < 2; ++i) {
        smx_svf_reset(&f->dly_hp[i]);
        smx_svf_reset(&f->rev_hp[i]);
    }
    f->lim_gain = 1.0f; f->auto_env = 0.0f; f->auto_gain = 1.0f;
    f->dc_x[0] = f->dc_x[1] = f->dc_y[0] = f->dc_y[1] = 0.0f;
}

void smx_fx_init(smx_fx_t *f, float sr)
{
    memset(f, 0, sizeof(*f));
    f->sr = (sr >= 8000.0f) ? sr : 44118.0f;
    f->inv_sr = 1.0f / f->sr;
    f->bpm = 132.0f;
    f->dly_len_cur = 11000.0f;
    smx_fx_reset(f);
    set_fx_filters(f);
}

static inline float dly_read(const int16_t *buf, float pos)
{
    int32_t i0 = (int32_t)pos;
    float fr = pos - (float)i0;
    float a = (float)buf[(uint32_t)i0 & (SMX_DLY_LEN - 1u)];
    float b = (float)buf[(uint32_t)(i0 + 1) & (SMX_DLY_LEN - 1u)];
    return (a + (b - a) * fr) * (1.0f / 32768.0f);
}

static inline int16_t to_i16(float x)
{
    float v = x * 32000.0f;
    if (v >  32760.0f) v =  32760.0f;
    if (v < -32760.0f) v = -32760.0f;
    return (int16_t)v;
}

void smx_fx_pre_chop(smx_fx_t *f, const smx_track_t *trk, const float *mono_in, float *out_l, float *out_r, uint32_t n)
{
    const float dist_amt = (float)smx_clampi(trk->p[AP_DIST], 0, 100) * 0.01f;
    const float comp_amt = (float)smx_clampi(trk->p[AP_COMP], 0, 100) * 0.01f;

    const float dist_drive = 1.0f + dist_amt * 9.5f;
    const float dist_comp  = 1.0f / (1.0f + 0.34f * (dist_drive - 1.0f));
    const float dist_lpa   = smx_onepole_a(4800.0f - dist_amt * 1400.0f, f->inv_sr);

    const float comp_thresh = 0.45f - comp_amt * 0.25f;
    const float comp_makeup = 1.0f + comp_amt * 0.72f;

    for (uint32_t i = 0u; i < n; ++i) {
        float x = mono_in[i];

        /* 1. Classic Acid Overdrive / Distortion Pedal (real bypass at 0%) */
        if (dist_amt > 0.001f) {
            float d = x * dist_drive;
            /* Asymmetric diode-pedal waveshaper */
            float w = smx_tanh(d + 0.18f) - 0.178f;
            w = w * dist_comp * 1.18f;
            f->dist_lp += dist_lpa * (w - f->dist_lp);
            x = x * (1.0f - dist_amt * 0.85f) + f->dist_lp * (dist_amt * 0.85f);
        }

        /* Gentle always-on presence/level consistency + 1-knob pumping compressor */
        {
            float ax = smx_absf(x);
            f->comp_env += (ax - f->comp_env) * (ax > f->comp_env ? 0.025f : 0.0005f);
            float g = 1.0f;
            if (f->comp_env > comp_thresh) {
                float over = f->comp_env / comp_thresh;
                g = (1.0f + (over - 1.0f) * 0.25f) / over;
            }
            float y = x * (1.0f - comp_amt + comp_amt * g * comp_makeup);
            x = y * 1.32f;
        }

        smx_svf_run(&f->hp34, x);
        x = f->hp34.hp;
        out_l[i] = x;
        out_r[i] = x;
    }
}

void smx_fx_post_chop(smx_fx_t *f, const smx_track_t *trk, float *io_l, float *io_r, float *out_lr, uint32_t n)
{
    const float dly_amt = (float)smx_clampi(trk->p[AP_DELAY],  0, 100) * 0.01f;
    const float rev_amt = (float)smx_clampi(trk->p[AP_REVERB], 0, 100) * 0.01f;

    /* 1/8 dotted ping-pong synced delay */
    float dly_target = f->sr * 60.0f / f->bpm * 0.75f;
    while (dly_target > (float)(SMX_DLY_LEN - 8u)) dly_target *= 0.5f;
    const float dly_mix = dly_amt * 0.52f;
    const float dly_fb  = 0.22f + dly_amt * 0.42f;
    const float dly_lpa = smx_onepole_a(5200.0f, f->inv_sr);

    /* Compact FDN reverb */
    const float rev_g   = 0.56f + rev_amt * 0.34f;
    const float rev_da  = 0.36f;
    const float rev_mix = rev_amt * 0.38f;

    for (uint32_t i = 0u; i < n; ++i) {
        float l = io_l[i];
        float r = io_r[i];

        if (dly_amt > 0.001f) {
            f->dly_len_cur += (dly_target - f->dly_len_cur) * 0.001f;
            float rp = (float)f->dly_w + (float)SMX_DLY_LEN - f->dly_len_cur;
            float dl = dly_read(f->dly_buf[0], rp);
            float dr = dly_read(f->dly_buf[1], rp);
            f->dly_lp[0] += dly_lpa * (dl - f->dly_lp[0]);
            f->dly_lp[1] += dly_lpa * (dr - f->dly_lp[1]);
            smx_svf_run(&f->dly_hp[0], f->dly_lp[0]);
            smx_svf_run(&f->dly_hp[1], f->dly_lp[1]);
            float fl = f->dly_hp[0].hp;
            float fr = f->dly_hp[1].hp;
            float in = (l + r) * 0.5f;
            f->dly_buf[0][f->dly_w] = to_i16(smx_tanh(fr * dly_fb + in));
            f->dly_buf[1][f->dly_w] = to_i16(smx_tanh(fl * dly_fb));
            f->dly_w = (f->dly_w + 1u) & (SMX_DLY_LEN - 1u);
            l += fl * dly_mix;
            r += fr * dly_mix;
        }

        if (rev_amt > 0.001f) {
            float in = (l + r) * 0.25f;
            float v[SMX_REV_LINES];
            for (uint32_t k = 0u; k < SMX_REV_LINES; ++k) {
                uint32_t rd = (f->rev_w[k] + (uint32_t)(SMX_REV_MAX - k_rev_len[k])) % SMX_REV_MAX;
                v[k] = f->rev_buf[k][rd];
                f->rev_lp[k] += rev_da * (v[k] - f->rev_lp[k]);
                v[k] = f->rev_lp[k];
            }
            float h0 = 0.5f * (v[0] + v[1] + v[2] + v[3]);
            float h1 = 0.5f * (v[0] - v[1] + v[2] - v[3]);
            float h2 = 0.5f * (v[0] + v[1] - v[2] - v[3]);
            float h3 = 0.5f * (v[0] - v[1] - v[2] + v[3]);
            f->rev_buf[0][f->rev_w[0]] = in + h0 * rev_g;
            f->rev_buf[1][f->rev_w[1]] = in + h1 * rev_g;
            f->rev_buf[2][f->rev_w[2]] = in + h2 * rev_g;
            f->rev_buf[3][f->rev_w[3]] = in + h3 * rev_g;
            for (uint32_t k = 0u; k < SMX_REV_LINES; ++k) f->rev_w[k] = (f->rev_w[k] + 1u) % SMX_REV_MAX;
            smx_svf_run(&f->rev_hp[0], v[0] + v[2]);
            smx_svf_run(&f->rev_hp[1], v[1] + v[3]);
            l += f->rev_hp[0].hp * rev_mix;
            r += f->rev_hp[1].hp * rev_mix;
        }

        /* Gentle RMS auto-leveller so sparser/darker 303 patches match loud/open ones cleanly */
        float m2 = 0.5f * (l * l + r * r);
        f->auto_env += (m2 - f->auto_env) * (m2 > f->auto_env ? 0.0006f : 0.00006f);
        if (f->auto_env > 1e-6f) {
            float tg = smx_exp2(-0.28f * smx_log2(f->auto_env * (1.0f / (0.43f * 0.43f))));
            tg = smx_clampf(tg, 0.85f, 1.95f);
            f->auto_gain += (tg - f->auto_gain) * 0.0008f;
        }
        l *= f->auto_gain; r *= f->auto_gain;

        /* Master speaker-safe limiter + knee ceiling @ 0.982 */
        float pk = smx_maxf(smx_absf(l), smx_absf(r));
        float need = (pk > 0.92f) ? (0.92f / pk) : 1.0f;
        if (need < f->lim_gain) f->lim_gain = need;
        else f->lim_gain += (1.0f - f->lim_gain) * 0.0014f;
        l *= f->lim_gain;
        r *= f->lim_gain;

        float al = smx_absf(l), ar = smx_absf(r);
        if (al > 0.88f) l = (l < 0.0f ? -1.0f : 1.0f) * (0.88f + 0.102f * smx_tanh((al - 0.88f) * (1.0f / 0.102f)));
        if (ar > 0.88f) r = (r < 0.0f ? -1.0f : 1.0f) * (0.88f + 0.102f * smx_tanh((ar - 0.88f) * (1.0f / 0.102f)));

        /* Speaker-coil DC blocker */
        float yl = l - f->dc_x[0] + 0.9990f * f->dc_y[0];
        float yr = r - f->dc_x[1] + 0.9990f * f->dc_y[1];
        f->dc_x[0] = l; f->dc_y[0] = yl;
        f->dc_x[1] = r; f->dc_y[1] = yr;
        l = smx_clampf(yl, -0.982f, 0.982f);
        r = smx_clampf(yr, -0.982f, 0.982f);

        out_lr[2u * i]      = l;
        out_lr[2u * i + 1u] = r;
        f->peak_l = smx_maxf(f->peak_l * 0.9998f, smx_absf(l));
        f->peak_r = smx_maxf(f->peak_r * 0.9998f, smx_absf(r));
    }
    f->gr_meter = 1.0f - f->lim_gain;
}

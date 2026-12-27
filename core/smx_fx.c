/* SUBMATRIX - Reason half-rack FX chain (bass-safe: every wet path is high-passed, low end stays mono) */
#include "smx/fx.h"
#include <string.h>

static const uint16_t k_rev_len[SMX_REV_LINES] = { 1087u, 1559u, 2089u, 2677u };
static const float k_dly_beats[6] = { 0.25f, 0.3333333f, 0.5f, 0.75f, 1.0f, 1.5f };

void smx_fx_set_cfg(smx_fx_t *f, const smx_fx_cfg_t *c) { f->cfg = *c; }
void smx_fx_set_tempo(smx_fx_t *f, float bpm) { f->bpm = smx_clampf(bpm, 30.0f, 300.0f); }

static void set_filters(smx_fx_t *f)
{
    const float k = 1.4142f;
    smx_svf_set_g(&f->hp34, smx_g_of(f->speaker == 0u ? 44.0f : 32.0f, f->inv_sr), k);
    for (int i = 0; i < 2; ++i) {
        smx_svf_set_g(&f->cho_hp[i], smx_g_of(140.0f, f->inv_sr), k);
        smx_svf_set_g(&f->dly_hp[i], smx_g_of(180.0f, f->inv_sr), k);
        smx_svf_set_g(&f->rev_hp[i], smx_g_of(220.0f, f->inv_sr), k);
    }
}

void smx_fx_set_speaker(smx_fx_t *f, uint8_t mode) { f->speaker = mode ? 1u : 0u; set_filters(f); }

void smx_fx_reset(smx_fx_t *f)
{
    memset(f->cho_buf, 0, sizeof(f->cho_buf));
    memset(f->dly_buf, 0, sizeof(f->dly_buf));
    memset(f->rev_buf, 0, sizeof(f->rev_buf));
    memset(f->rev_lp, 0, sizeof(f->rev_lp));
    f->scr_lp = f->scr_low = 0.0f;
    f->cho_lp[0] = f->cho_lp[1] = 0.0f; f->dly_lp[0] = f->dly_lp[1] = 0.0f;
    smx_svf_reset(&f->hp34);
    for (int i = 0; i < 2; ++i) { smx_svf_reset(&f->cho_hp[i]); smx_svf_reset(&f->dly_hp[i]); smx_svf_reset(&f->rev_hp[i]); }
    f->lim_gain = 1.0f; f->auto_gain = 1.0f; f->auto_env = 0.0f;
    f->dc_x[0] = f->dc_x[1] = f->dc_y[0] = f->dc_y[1] = 0.0f;
}

void smx_fx_init(smx_fx_t *f, float sr)
{
    memset(f, 0, sizeof(*f));
    f->sr = sr; f->inv_sr = 1.0f / sr; f->bpm = 120.0f;
    f->dly_len_cur = 11000.0f;
    smx_fx_reset(f);
    set_filters(f);
}

static inline float cho_read(const float *buf, float pos)
{
    int32_t i0 = (int32_t)pos;
    float fr = pos - (float)i0;
    float a = buf[(uint32_t)i0 & (SMX_CHO_LEN - 1u)], b = buf[(uint32_t)(i0 + 1) & (SMX_CHO_LEN - 1u)];
    return a + (b - a) * fr;
}

static inline float dly_read(const int16_t *buf, float pos)
{
    int32_t i0 = (int32_t)pos;
    float fr = pos - (float)i0;
    float a = (float)buf[(uint32_t)i0 & (SMX_DLY_LEN - 1u)], b = (float)buf[(uint32_t)(i0 + 1) & (SMX_DLY_LEN - 1u)];
    return (a + (b - a) * fr) * (1.0f / 32768.0f);
}

static inline int16_t to_i16(float x)
{
    float v = x * 32000.0f;
    if (v > 32760.0f) v = 32760.0f;
    if (v < -32760.0f) v = -32760.0f;
    return (int16_t)v;
}

void smx_fx_process(smx_fx_t *f, const float *mono, float *out, uint32_t n)
{
    const smx_fx_cfg_t *c = &f->cfg;
    const bool scr_on = c->scr_mix > 0u, cho_on = c->cho_mix > 0u, dly_on = c->dly_mix > 0u, rev_on = c->rev_mix > 0u;

    /* parameter derivation (once per block) */
    const float scr_mix = (float)c->scr_mix * (1.0f / 127.0f);
    const float scr_g = 1.0f + (float)c->scr_drive * (7.0f / 127.0f);
    const float scr_comp = 1.0f / (1.0f + 0.25f * (scr_g - 1.0f));
    const float scr_a = smx_onepole_a(600.0f * smx_exp2((float)c->scr_tone * (4.3f / 127.0f)), f->inv_sr);
    const float low_a = smx_onepole_a(120.0f, f->inv_sr);

    const float cho_mix = (float)c->cho_mix * (0.6f / 127.0f);
    const float cho_inc = 0.1f * smx_exp2((float)c->cho_rate * (5.3f / 127.0f)) * f->inv_sr;
    const float cho_depth = (float)c->cho_depth * (0.005f / 127.0f) * f->sr;   /* up to 5 ms */
    const float cho_base = 0.011f * f->sr;
    const float cho_lpa = smx_onepole_a(6500.0f, f->inv_sr);

    float dly_target = f->sr * 60.0f / f->bpm * k_dly_beats[c->dly_div % 6u];
    while (dly_target > (float)(SMX_DLY_LEN - 8u)) dly_target *= 0.5f;
    const float dly_mix = (float)c->dly_mix * (0.8f / 127.0f);
    const float dly_fb = (float)c->dly_fb * (0.85f / 127.0f);
    const bool pp = c->dly_pp != 0u;
    const float dly_lpa = smx_onepole_a(5500.0f, f->inv_sr);

    const float rev_g = 0.55f + 0.42f * (float)c->rev_decay * (1.0f / 127.0f);
    const float rev_da = 0.12f + 0.78f * (1.0f - (float)c->rev_damp * (1.0f / 127.0f));
    const float rev_mix = (float)c->rev_mix * (0.5f / 127.0f);

    const float auto_target = 0.42f;

    for (uint32_t i = 0u; i < n; ++i) {
        float x = mono[i];

        /* ---- SCREAM saturation ---- */
        if (scr_on) {
            float d = x * scr_g, w;
            switch (c->scr_algo & 3u) {
            case 0u: w = smx_tanh(d + 0.15f) - 0.1488f; break;                          /* tube (asymmetric) */
            case 1u: w = smx_tanh(d) * 0.92f; break;                                    /* tape */
            case 2u: { float t = smx_clampf(d * 1.3f, -1.5f, 1.5f); w = t * (1.0f - 0.1481f * t * t); } break; /* overdrive */
            default: f->scr_low += low_a * (x - f->scr_low);
                     w = smx_tanh(d) + 0.4f * smx_tanh(f->scr_low * scr_g * 2.2f); w *= 0.8f; break;  /* sub-punch */
            }
            w *= scr_comp * 1.15f;
            f->scr_lp += scr_a * (w - f->scr_lp);
            x = x * (1.0f - scr_mix) + f->scr_lp * scr_mix;
        }

        /* ---- cone-protection high-pass (post-saturation so asymmetric curves leave no DC / infra) ---- */
        smx_svf_run(&f->hp34, x);
        x = f->hp34.hp;

        float l = x, r = x;

        /* ---- CF-101 chorus ---- */
        if (cho_on) {
            f->cho_buf[0][f->cho_w] = x; f->cho_buf[1][f->cho_w] = x;
            f->cho_ph += cho_inc; if (f->cho_ph >= 1.0f) f->cho_ph -= 1.0f;
            float s0 = smx_sin_tab[(uint32_t)(f->cho_ph * 256.0f) & 255u];
            float s1 = smx_sin_tab[(uint32_t)((f->cho_ph + 0.25f) * 256.0f) & 255u];
            float d0 = cho_base + cho_depth * s0, d1 = cho_base + cho_depth * s1;
            float wl = cho_read(f->cho_buf[0], (float)f->cho_w + (float)SMX_CHO_LEN - d0);
            float wr = cho_read(f->cho_buf[1], (float)f->cho_w + (float)SMX_CHO_LEN - d1);
            f->cho_lp[0] += cho_lpa * (wl - f->cho_lp[0]);
            f->cho_lp[1] += cho_lpa * (wr - f->cho_lp[1]);
            smx_svf_run(&f->cho_hp[0], f->cho_lp[0]); smx_svf_run(&f->cho_hp[1], f->cho_lp[1]);
            l += f->cho_hp[0].hp * cho_mix; r += f->cho_hp[1].hp * cho_mix;
            f->cho_w = (f->cho_w + 1u) & (SMX_CHO_LEN - 1u);
        }

        /* ---- DDL-1 synced ping-pong delay ---- */
        if (dly_on) {
            f->dly_len_cur += (dly_target - f->dly_len_cur) * 0.0008f;
            float rp = (float)f->dly_w + (float)SMX_DLY_LEN - f->dly_len_cur;
            float dl = dly_read(f->dly_buf[0], rp), dr = dly_read(f->dly_buf[1], rp);
            f->dly_lp[0] += dly_lpa * (dl - f->dly_lp[0]);
            f->dly_lp[1] += dly_lpa * (dr - f->dly_lp[1]);
            smx_svf_run(&f->dly_hp[0], f->dly_lp[0]); smx_svf_run(&f->dly_hp[1], f->dly_lp[1]);
            float fl = f->dly_hp[0].hp, fr = f->dly_hp[1].hp;
            float in = (l + r) * 0.5f;
            float wl = smx_tanh((pp ? fr : fl) * dly_fb + in);
            float wr = smx_tanh((pp ? fl : fr) * dly_fb);
            f->dly_buf[0][f->dly_w] = to_i16(wl);
            f->dly_buf[1][f->dly_w] = to_i16(wr);
            f->dly_w = (f->dly_w + 1u) & (SMX_DLY_LEN - 1u);
            l += fl * dly_mix; r += fr * dly_mix;
        }

        /* ---- RV-7 FDN reverb ---- */
        if (rev_on) {
            float in = (l + r) * 0.25f;
            float v[SMX_REV_LINES];
            for (uint32_t k = 0u; k < SMX_REV_LINES; ++k) {
                uint32_t rd = (f->rev_w[k] + (uint32_t)(2800u - k_rev_len[k] + 0u)) % 2800u;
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
            for (uint32_t k = 0u; k < SMX_REV_LINES; ++k) f->rev_w[k] = (f->rev_w[k] + 1u) % 2800u;
            smx_svf_run(&f->rev_hp[0], v[0] + v[2]); smx_svf_run(&f->rev_hp[1], v[1] + v[3]);
            l += f->rev_hp[0].hp * rev_mix; r += f->rev_hp[1].hp * rev_mix;
        }

        /* ---- master: gentle auto-leveller -> peak limiter -> soft ceiling @ 0.982 ---- */
        float m2 = 0.5f * (l * l + r * r);
        f->auto_env += (m2 - f->auto_env) * (m2 > f->auto_env ? 0.0006f : 0.00006f);
        {
            float ms = f->auto_env;
            float tg = 1.0f;
            if (ms > 1e-6f) {
                /* gentle leveller: ~50% of the deviation from the target loudness is corrected */
                tg = smx_exp2(-0.25f * smx_log2(ms * (1.0f / (auto_target * auto_target))));
                tg = smx_clampf(tg, 0.72f, 1.85f);
            }
            f->auto_gain += (tg - f->auto_gain) * 0.0006f;
        }
        l *= f->auto_gain * 1.18f; r *= f->auto_gain * 1.18f;

        float pk = smx_maxf(smx_absf(l), smx_absf(r));
        float need = (pk > 0.94f) ? (0.94f / pk) : 1.0f;
        if (need < f->lim_gain) f->lim_gain = need;
        else f->lim_gain += (1.0f - f->lim_gain) * 0.0018f;
        l *= f->lim_gain; r *= f->lim_gain;

        {   /* smooth ceiling: knee at 0.88, hard asymptote 0.982 */
            float a;
            a = smx_absf(l); if (a > 0.88f) l = (l < 0.0f ? -1.0f : 1.0f) * (0.88f + 0.102f * smx_tanh((a - 0.88f) * (1.0f / 0.102f)));
            a = smx_absf(r); if (a > 0.88f) r = (r < 0.0f ? -1.0f : 1.0f) * (0.88f + 0.102f * smx_tanh((a - 0.88f) * (1.0f / 0.102f)));
        }
        /* Final speaker-coil DC blocker (~7 Hz) ensures zero DC bias on the FM-1 DAC/speaker */
        {
            float yl = l - f->dc_x[0] + 0.9990f * f->dc_y[0];
            float yr = r - f->dc_x[1] + 0.9990f * f->dc_y[1];
            f->dc_x[0] = l; f->dc_y[0] = yl;
            f->dc_x[1] = r; f->dc_y[1] = yr;
            l = smx_clampf(yl, -0.982f, 0.982f);
            r = smx_clampf(yr, -0.982f, 0.982f);
        }
        out[2u * i] = l; out[2u * i + 1u] = r;
        f->peak_l = smx_maxf(f->peak_l * 0.9998f, smx_absf(l));
        f->peak_r = smx_maxf(f->peak_r * 0.9998f, smx_absf(r));
    }
    f->gr_meter = 1.0f - f->lim_gain;
}

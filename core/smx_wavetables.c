/* SUBMATRIX - 32 band-limited wavetables x 4 mip levels, generated at boot (no ROM, no samples) */
#include "smx/dsp.h"
#include <string.h>

float smx_sin_tab[256];
static int16_t g_wt[SMX_NUM_WAVES][SMX_WT_MIPS][SMX_WT_LEN];
static bool    g_wt_ready = false;

static const uint8_t k_mip_h[SMX_WT_MIPS] = { 64u, 24u, 8u, 3u };

const char *const smx_wave_names[SMX_NUM_WAVES] = {
    "SAW", "SQUARE", "TRI", "SINE", "PULSE25", "PULSE12", "SAWPAIR", "ACIDRMP",
    "HOLLOW", "ORGAN", "NASAL", "WOODY", "REED", "CLAV", "METAL", "SUBCLK",
    "DXSOLID", "LATELY", "BELLOW", "DIGISAW", "SAW+3RD", "GROWL", "TXHARSH", "SYNCSWP",
    "TRIFOLD", "OCTSAW", "FIFTH", "PUNCH", "TAPESAW", "ACIDSUB", "DARKFMT", "GRIT"
};

static void add_h(float *b, uint32_t h, float amp, uint32_t ph)
{
    if (h == 0u || h > 127u || amp == 0.0f) return;
    for (uint32_t n = 0u; n < SMX_WT_LEN; ++n) b[n] += amp * smx_sin_tab[(h * n + ph) & 255u];
}

static float fold(float y)
{
    int guard = 0;
    while ((y > 1.0f || y < -1.0f) && guard++ < 8) y = (y > 1.0f) ? (2.0f - y) : (-2.0f - y);
    return y;
}

static float saw_t(float t) { t -= (float)(int32_t)t; if (t < 0.0f) t += 1.0f; return 2.0f * t - 1.0f; }

static void pulse(float *b, float duty)
{
    for (uint32_t h = 1u; h <= 96u; ++h) {
        float a = sinf(SMX_PI * (float)h * duty) / (float)h;
        int32_t ph = 64 - (int32_t)((float)h * duty * 128.0f + 0.5f);
        add_h(b, h, a, (uint32_t)(ph & 255));
    }
}

static void render_base(uint8_t id, float *b)
{
    memset(b, 0, SMX_WT_LEN * sizeof(float));
    switch (id) {
    case 0: for (uint32_t h = 1u; h <= 100u; ++h) add_h(b, h, 1.0f / (float)h, 0u); break;
    case 1: for (uint32_t h = 1u; h <= 100u; h += 2u) add_h(b, h, 1.0f / (float)h, 0u); break;
    case 2: for (uint32_t h = 1u; h <= 61u; h += 2u) add_h(b, h, 1.0f / (float)(h * h), (h % 4u == 1u) ? 0u : 128u); break;
    case 3: add_h(b, 1u, 1.0f, 0u); break;
    case 4: pulse(b, 0.25f); break;
    case 5: pulse(b, 0.125f); break;
    case 6: for (uint32_t h = 1u; h <= 90u; ++h) { add_h(b, h, 1.0f / (float)h, 0u); add_h(b, h, 0.9f / (float)h, (h * 20u) & 255u); } break;
    case 7: for (uint32_t n = 0u; n < SMX_WT_LEN; ++n) { float t = (float)n * (1.0f / 256.0f); b[n] = (smx_exp2(t * 4.3f) - 1.0f) / 19.6f * 2.0f - 1.0f; } break;
    case 8: for (uint32_t h = 1u; h <= 80u; h += 2u) add_h(b, h, (h == 3u ? 0.2f : (h == 5u ? 0.6f : 1.0f)) / (float)h, 0u); break;
    case 9: { static const float da[11] = { 1.0f, 0.8f, 0.6f, 0.5f, 0.0f, 0.3f, 0.0f, 0.25f, 0.0f, 0.15f, 0.0f };
              for (uint32_t h = 1u; h <= 10u; ++h) add_h(b, h, da[h - 1u], 0u); } break;
    case 10: for (uint32_t h = 1u; h <= 60u; ++h) { float d = (float)h - 6.0f; add_h(b, h, (1.0f + 3.5f * expf(-d * d * 0.25f)) / (float)h, 0u); } break;
    case 11: for (uint32_t h = 1u; h <= 60u; ++h) {
                 float a = sinf(SMX_PI * (float)h * 0.33f) / powf((float)h, 1.35f);
                 int32_t ph = 64 - (int32_t)((float)h * 0.33f * 128.0f + 0.5f);
                 add_h(b, h, a, (uint32_t)(ph & 255)); } break;
    case 12: for (uint32_t h = 1u; h <= 70u; ++h) add_h(b, h, ((h & 1u) ? 1.0f : 0.5f) / (float)h, (h * 7u) & 255u); break;
    case 13: for (uint32_t h = 1u; h <= 28u; ++h) add_h(b, h, ((h % 5u == 0u) ? 0.1f : 1.0f) / powf((float)h, 0.8f), 64u); break;
    case 14: { static const uint8_t hh[7] = { 1, 2, 5, 7, 9, 13, 17 }; static const float aa[7] = { 1.0f, 0.7f, 0.8f, 0.6f, 0.5f, 0.4f, 0.3f };
               for (uint32_t i = 0u; i < 7u; ++i) add_h(b, hh[i], aa[i], 0u); } break;
    case 15: add_h(b, 1u, 1.0f, 0u); add_h(b, 3u, 0.25f, 0u); add_h(b, 5u, 0.12f, 0u); add_h(b, 11u, 0.1f, 0u); add_h(b, 17u, 0.08f, 0u); break;
    case 16: for (uint32_t n = 0u; n < SMX_WT_LEN; ++n) { float th = SMX_TWO_PI * (float)n / 256.0f; b[n] = sinf(th + 2.2f * sinf(th)); } break;
    case 17: for (uint32_t n = 0u; n < SMX_WT_LEN; ++n) { float th = SMX_TWO_PI * (float)n / 256.0f; b[n] = sinf(th + 1.8f * sinf(2.0f * th + 0.5f)); } break;
    case 18: for (uint32_t n = 0u; n < SMX_WT_LEN; ++n) { float th = SMX_TWO_PI * (float)n / 256.0f; b[n] = sinf(th + 1.6f * sinf(3.0f * th)); } break;
    case 19: for (uint32_t n = 0u; n < SMX_WT_LEN; ++n) { float s = (float)n * (1.0f / 128.0f) - 1.0f; b[n] = (float)(int32_t)(s * 6.0f) * (1.0f / 6.0f); } break;
    case 20: for (uint32_t h = 1u; h <= 90u; ++h) add_h(b, h, (h == 2u ? 1.5f : (h == 3u ? 1.8f : 1.0f)) / (float)h, 0u); break;
    case 21: for (uint32_t n = 0u; n < SMX_WT_LEN; ++n) { float th = SMX_TWO_PI * (float)n / 256.0f; b[n] = sinf(2.6f * sinf(th) + 0.3f * sinf(2.0f * th)); } break;
    case 22: for (uint32_t n = 0u; n < SMX_WT_LEN; ++n) { float th = SMX_TWO_PI * (float)n / 256.0f; b[n] = 0.7f * sinf(th + 3.2f * sinf(2.0f * th)) + 0.3f * sinf(th); } break;
    case 23: for (uint32_t n = 0u; n < SMX_WT_LEN; ++n) b[n] = saw_t(2.5f * (float)n * (1.0f / 256.0f)); break;
    case 24: for (uint32_t n = 0u; n < SMX_WT_LEN; ++n) { float t = (float)n * (1.0f / 256.0f); float tr = (t < 0.5f) ? (4.0f * t - 1.0f) : (3.0f - 4.0f * t); b[n] = fold(tr * 2.2f); } break;
    case 25: for (uint32_t h = 1u; h <= 90u; ++h) { add_h(b, h, 1.0f / (float)h, 0u); if (h * 2u <= 127u) add_h(b, h * 2u, 0.7f / (float)h, 0u); } break;
    case 26: add_h(b, 1u, 1.0f, 0u); add_h(b, 3u, 0.55f, 0u); add_h(b, 2u, 0.1f, 0u); break;
    case 27: for (uint32_t n = 0u; n < SMX_WT_LEN; ++n) { float th = SMX_TWO_PI * (float)n / 256.0f; b[n] = smx_tanh(2.0f * sinf(th) + 0.4f); } break;
    case 28: for (uint32_t h = 1u; h <= 80u; ++h) add_h(b, h, 1.0f / powf((float)h, 1.6f), 0u); break;
    case 29: for (uint32_t h = 1u; h <= 90u; h += 2u) add_h(b, h, 1.0f / powf((float)h, 1.4f), 0u); add_h(b, 2u, 0.35f, 0u); break;
    case 30: for (uint32_t h = 1u; h <= 60u; ++h) { float d1 = (float)h - 3.0f, d2 = (float)h - 5.5f;
                 add_h(b, h, (1.0f + 2.5f * expf(-d1 * d1 * 0.5f) + 1.5f * expf(-d2 * d2 * 0.33f)) / (float)h, 0u); } break;
    default: for (uint32_t n = 0u; n < SMX_WT_LEN; ++n) { float s = saw_t((float)n * (1.0f / 256.0f)) * 3.5f; b[n] = smx_clampf(s, -1.0f, 1.0f); } break;
    }
}

void smx_wt_init(void)
{
    if (g_wt_ready) return;
    for (uint32_t i = 0u; i < 256u; ++i) smx_sin_tab[i] = sinf(SMX_TWO_PI * (float)i * (1.0f / 256.0f));

    static float base[SMX_WT_LEN];
    static float re[128], im[128];
    for (uint8_t w = 0u; w < SMX_NUM_WAVES; ++w) {
        render_base(w, base);
        float mean = 0.0f;
        for (uint32_t n = 0u; n < SMX_WT_LEN; ++n) mean += base[n];
        mean *= (1.0f / 256.0f);
        for (uint32_t n = 0u; n < SMX_WT_LEN; ++n) base[n] -= mean;
        /* DFT bins 1..127 via the sine table (exact period) */
        for (uint32_t k = 1u; k < 128u; ++k) {
            float sr_ = 0.0f, si_ = 0.0f;
            for (uint32_t n = 0u; n < SMX_WT_LEN; ++n) {
                sr_ += base[n] * smx_sin_tab[(k * n + 64u) & 255u];
                si_ += base[n] * smx_sin_tab[(k * n) & 255u];
            }
            re[k] = sr_ * (2.0f / 256.0f);
            im[k] = si_ * (2.0f / 256.0f);
        }
        float scale = 0.0f;
        for (uint32_t m = 0u; m < SMX_WT_MIPS; ++m) {
            static float tmp[SMX_WT_LEN];
            float pk = 0.0f;
            for (uint32_t n = 0u; n < SMX_WT_LEN; ++n) {
                float s = 0.0f;
                for (uint32_t k = 1u; k <= k_mip_h[m]; ++k)
                    s += re[k] * smx_sin_tab[(k * n + 64u) & 255u] + im[k] * smx_sin_tab[(k * n) & 255u];
                tmp[n] = s;
                if (smx_absf(s) > pk) pk = smx_absf(s);
            }
            if (m == 0u) scale = (pk > 1e-6f) ? (0.9f / pk) : 1.0f;
            for (uint32_t n = 0u; n < SMX_WT_LEN; ++n)
                g_wt[w][m][n] = (int16_t)smx_clampf(tmp[n] * scale * 32767.0f, -32767.0f, 32767.0f);
        }
    }
    g_wt_ready = true;
}

const int16_t *smx_wt_table(uint8_t wave, float freq_hz, float sr)
{
    if (wave >= SMX_NUM_WAVES) wave = 0u;
    float nyq = 0.45f * sr;
    uint32_t m = 0u;
    if (freq_hz * 64.0f > nyq) m = 1u;
    if (freq_hz * 24.0f > nyq) m = 2u;
    if (freq_hz * 8.0f > nyq) m = 3u;
    return g_wt[wave][m];
}

/* SUBMATRIX - Reason half-rack FX: SCREAM saturation, CF-101 chorus, DDL-1 delay, RV-7 reverb, speaker-safe master limiter */
#ifndef SMX_FX_H
#define SMX_FX_H

#include "smx/dsp.h"

#define SMX_CHO_LEN 1024u
#define SMX_DLY_LEN 16384u
#define SMX_REV_LINES 4u

typedef struct {
    float sr, inv_sr, bpm;
    smx_fx_cfg_t cfg;
    uint8_t speaker;

    /* SCREAM */
    float scr_lp, scr_low;
    smx_svf_t hp34;
    /* CF-101 */
    float cho_buf[2][SMX_CHO_LEN]; uint32_t cho_w; float cho_ph, cho_lp[2];
    smx_svf_t cho_hp[2];
    /* DDL-1 */
    int16_t dly_buf[2][SMX_DLY_LEN]; uint32_t dly_w; float dly_len_cur, dly_lp[2];
    smx_svf_t dly_hp[2];
    /* RV-7 */
    float rev_buf[SMX_REV_LINES][2800]; uint32_t rev_w[SMX_REV_LINES]; float rev_lp[SMX_REV_LINES];
    smx_svf_t rev_hp[2];
    /* master */
    float lim_gain, auto_env, auto_gain;
    float dc_x[2], dc_y[2];
    float peak_l, peak_r, gr_meter;
} smx_fx_t;

void smx_fx_init(smx_fx_t *f, float sr);
void smx_fx_reset(smx_fx_t *f);
void smx_fx_set_cfg(smx_fx_t *f, const smx_fx_cfg_t *c);
void smx_fx_set_tempo(smx_fx_t *f, float bpm);
void smx_fx_set_speaker(smx_fx_t *f, uint8_t mode);
void smx_fx_process(smx_fx_t *f, const float *mono, float *out_lr, uint32_t n);

#endif

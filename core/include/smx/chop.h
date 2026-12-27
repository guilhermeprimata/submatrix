/* SUBMATRIX 27-Key Live CHOP Performance Engine (ported from Moon Series CHOP) */
#ifndef SMX_CHOP_H
#define SMX_CHOP_H

#include "smx/dsp.h"

#define SMX_CHOP_BUF_LEN 16384u
#define SMX_CHOP_BUF_MASK (SMX_CHOP_BUF_LEN - 1u)

typedef struct {
    int16_t       buf_l[SMX_CHOP_BUF_LEN];
    int16_t       buf_r[SMX_CHOP_BUF_LEN];
    uint32_t      write_pos;
    uint8_t       decim;

    uint32_t      key_mask;
    uint8_t       active_white; /* 0..15 or 255 */
    uint8_t       active_black; /* 0..10 or 255 */
    uint8_t       prev_white;
    uint8_t       prev_black;

    float         read_pos;
    float         loop_start;
    float         loop_len;
    float         speed;
    uint32_t      hold_samples;
    uint32_t      gate_phase;
    uint32_t      rng;

    smx_svf_t     dj_l, dj_r;
    float         ring_ph;
    float         crush_l, crush_r;
    uint8_t       crush_cnt;
    float         dub_fb_l, dub_fb_r;
    float         sr;
} smx_chop_t;

void        smx_chop_init(smx_chop_t *c, float sr);
void        smx_chop_set_keys(smx_chop_t *c, uint32_t key_mask, uint8_t white_idx, uint8_t black_idx);
void        smx_chop_process(smx_chop_t *c, float *io_l, float *io_r, uint32_t frames, float bpm);
const char *smx_chop_white_name(uint8_t white_idx);
const char *smx_chop_black_name(uint8_t black_idx);
int8_t      smx_key_to_white_idx(uint16_t key_id);
int8_t      smx_key_to_black_idx(uint16_t key_id);

#endif

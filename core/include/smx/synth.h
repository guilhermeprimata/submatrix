/* SUBMATRIX - SubTractor-style heavy monophonic bass voice */
#ifndef SMX_SYNTH_H
#define SMX_SYNTH_H

#include "smx/dsp.h"

typedef struct { float lvl; uint8_t stage; } smx_env_t;   /* 0 idle 1 atk 2 dec 3 sus 4 rel */

typedef struct {
    float ph;       /* 0..1 */
    float val;      /* current output -1..1 */
    float rnd0, rnd1;
} smx_lfo_t;

typedef struct { float s[4]; float G, k, inv, comp; } smx_ladder_t;

#define SMX_SCOPE_LEN 128u

typedef struct {
    smx_patch_t p;
    float sr, inv_sr, bpm;
    uint8_t speaker;        /* 0 FM1 SPK, 1 LINE */

    /* note state */
    bool    gate, active;
    uint8_t note;
    float   pitch_cur, pitch_tgt;
    float   vel, accent;
    float   ph1, ph2, phs;
    float   amp_prev;

    smx_env_t aenv, fenv, menv;
    smx_lfo_t l1, l2;

    smx_ladder_t lad;
    smx_svf_t    f1, f2;
    smx_svf_t    prot;                  /* cone-protection HPF */
    smx_svf_t    ex_lp, ex_hp, ex_hp2, ex_lp2;  /* missing-fundamental exciter */
    smx_svf_t    contour;
    float        ex_lvl, br_lp1, br_lp2, noise_lp;

    /* Matrix CV */
    uint8_t cv_dest;
    float   cv_val;                     /* -1..1 */

    /* cached control-rate values (per 8-sample block) */
    uint32_t ctrl_left;
    float   glide_ms_min;
    float   c_inc1, c_inc2, c_incs;
    const int16_t *t1, *t2;
    float   c_phase, c_mix, c_fm, c_warm, c_contour, c_bright;
    float   c_ring, c_noise, c_sub, c_sub_bypass, c_fdrive;
    float   c_amp_target, c_sat, c_sat_comp, c_exc;
    uint8_t f1type, f2type;

    uint32_t rng;
    float    peak;                      /* meter */
    int8_t   scope[SMX_SCOPE_LEN];
    uint32_t scope_w, scope_div;
} smx_synth_t;

void smx_synth_init(smx_synth_t *s, float sr);
void smx_synth_set_tempo(smx_synth_t *s, float bpm);
void smx_synth_set_speaker(smx_synth_t *s, uint8_t mode);
void smx_synth_load_patch(smx_synth_t *s, const smx_patch_t *p);
void smx_synth_note_on(smx_synth_t *s, uint8_t note, uint8_t vel, bool accent, bool legato);
void smx_synth_note_off(smx_synth_t *s);
void smx_synth_all_off(smx_synth_t *s);
void smx_synth_set_cv(smx_synth_t *s, uint8_t dest, float val);
void smx_synth_render(smx_synth_t *s, float *out, uint32_t n);

#endif

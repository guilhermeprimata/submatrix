/* SUBMATRIX v2.0.0 - TB-303 Voice, Layered Acid Generator, Mutators & Parameter Metadata */
#ifndef SMX_ACID_H
#define SMX_ACID_H

#include "smx/dsp.h"

#define SMX_SCOPE_LEN 128u

/* ---------- TB-303 Monophonic Voice ---------- */
typedef struct {
    float sr, inv_sr;
    uint8_t speaker_mode;

    /* Oscillator */
    float phase;
    float pitch_cur, pitch_tgt;
    float sqr_dc_x, sqr_dc_y;

    /* 4-pole ZDF Diode Ladder Filter (18 dB/oct TB-303 mismatched first stage) */
    float s[4];
    float g0, g123, k_res;

    /* Main Filter Envelope (MEG) + RC Accent Capacitor Sweep + VCA ADSR */
    float meg_lvl;
    float acc_env;       /* Capacitor charge accumulating on consecutive accents! */
    float accent_cur;
    float vca_lvl;
    uint8_t vca_stage;   /* 0=idle 1=atk 2=dec 3=sus 4=rel */
    bool gate, active, accented_note;

    /* Psychoacoustic Missing-Fundamental & Body Contour */
    smx_svf_t prot;
    smx_svf_t ex_lp, ex_hp, ex_hp2, ex_lp2;
    smx_svf_t contour;
    float ex_lvl;

    /* Smoothed control-rate knobs (no zipper noise!) */
    float sm_cut, sm_res, sm_envm, sm_dec, sm_acc, sm_wave, sm_warm, sm_cont, sm_sat, sm_tune;
    uint32_t ctrl_left;

    /* UI & Reactive Mascot telemetry (atomic read from UI thread) */
    float ui_cutoff_norm;
    float ui_reso_norm;
    float ui_accent_flash;
    float ui_slide_amt;
    float peak;
    int8_t scope[SMX_SCOPE_LEN];
    uint32_t scope_w, scope_div;
} smx_303_t;

void smx_303_init(smx_303_t *v, float sr);
void smx_303_set_speaker(smx_303_t *v, uint8_t mode);
void smx_303_note_on(smx_303_t *v, uint8_t midi_note, bool accent, bool slide);
void smx_303_note_off(smx_303_t *v);
void smx_303_all_off(smx_303_t *v);
void smx_303_render(smx_303_t *v, const smx_track_t *trk, float *out_mono, uint32_t n);

/* ---------- Acid Line Generator & Alterers ---------- */
uint8_t     smx_track_length_steps(const smx_track_t *t);
uint8_t     smx_step_to_midi(const smx_track_t *t, const smx_step_t *st);
const char *smx_scale_name(uint8_t scale);
void        smx_track_init_default(smx_track_t *t, uint32_t *rng);

void smx_gen_randomize_params(smx_track_t *t, uint32_t *rng);
void smx_gen_full(smx_track_t *t, uint32_t *rng);               /* REC tap: new rhythm + melody using current params */
void smx_gen_rhythm(smx_track_t *t, uint32_t *rng);             /* GLO tap: new rhythm, preserves melody note sequence */
void smx_gen_inspire(smx_track_t *t, const smx_track_t *user_src, uint32_t *rng);
void smx_gen_melody(smx_track_t *t, uint32_t *rng);             /* GLO hold: new melody, preserves rhythm bit-by-bit */

void smx_alter_melody(smx_track_t *t, uint8_t level_1_4, uint32_t *rng); /* FX/SEL/ENV/LFO: alter melody 8..55% */
void smx_alter_rhythm(smx_track_t *t, uint8_t level_1_4, uint32_t *rng); /* HOME/SAVE/ARP/SEQ: alter rhythm 8..55% */

#endif

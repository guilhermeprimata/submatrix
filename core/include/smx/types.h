/* SUBMATRIX - shared types, constants and the patch parameter map (FM-1_730) */
#ifndef SMX_TYPES_H
#define SMX_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SMX_MAGIC          0x31584D53u /* 'SMX1' */
#define SMX_FORMAT_VERSION 3u
#define SMX_MAX_BLOCK      256u
#define SMX_CTRL_BLOCK     8u          /* control-rate block (samples) */

#define SMX_STEPS          64u
#define SMX_SLOTS          32u         /* A1..D8 */
#define SMX_STACK_MAX      32u
#define SMX_PRESETS        64u
#define SMX_USER_PATCHES   16u
#define SMX_NUM_WAVES      32u
#define SMX_NUM_ARP_MODES  9u

/* ---- Patch parameters: every value is an int8 so UI / mutate / presets are generic ---- */
typedef enum {
    P_O1W = 0, P_O2W, P_O2SEMI, P_O2FINE, P_OMIX,
    P_PHMODE, P_PHAMT,
    P_SUBW, P_SUBOCT, P_SUBLVL,
    P_FM, P_RING, P_NOISE,
    P_F1TYPE, P_CUT, P_RESO, P_KBD, P_FENV, P_FDRV,
    P_F2TYPE, P_F2CUT,
    P_AA, P_AD, P_AS, P_AR,
    P_FA, P_FD, P_FS, P_FR,
    P_MA, P_MD, P_MS, P_MR, P_MDEST, P_MAMT,
    P_L1W, P_L1RATE, P_L1SYNC, P_L1AMT, P_L1DEST,
    P_L2W, P_L2RATE, P_L2SYNC, P_L2AMT, P_L2DEST,
    P_GLIDE, P_GMODE,
    P_WARM, P_BRIGHT, P_CONTOUR, P_DRIVE, P_LEVEL, P_VEL, P_RETRIG,
    P_COUNT
} smx_param_t;

typedef enum { PH_OFF = 0, PH_SUB, PH_MUL, PH_MODES } smx_phase_mode_t;
typedef enum { F1_LP24 = 0, F1_LP12, F1_BP, F1_HP, F1_NOTCH, F1_TYPES } smx_f1_type_t;
typedef enum { F2_OFF = 0, F2_LP, F2_HP, F2_NOTCH, F2_BP, F2_TYPES } smx_f2_type_t;
typedef enum { MD_OFF = 0, MD_PHASE, MD_FM, MD_PITCH, MD_MIX, MD_CUT2, MD_RESO, MD_DESTS } smx_mod_dest_t;
typedef enum { LD_OFF = 0, LD_PITCH, LD_OSC2, LD_CUT1, LD_CUT2, LD_PHASE, LD_MIX, LD_FM, LD_AMP, LD_RESO, LD_WARM, LD_DESTS } smx_lfo_dest_t;
typedef enum { LW_TRI = 0, LW_SAWDN, LW_SAWUP, LW_SQR, LW_SH, LW_SMOOTH, LW_SINE, LW_PULSE, LW_WAVES } smx_lfo_wave_t;
typedef enum { GL_OFF = 0, GL_LEGATO, GL_ALWAYS, GL_MODES } smx_glide_mode_t;

typedef struct {
    char   name[12];
    int8_t v[P_COUNT];
} smx_patch_t;

/* ---- Sequencer data ---- */
#define SMX_SF_ACTIVE 0x01u
#define SMX_SF_TIE    0x02u
#define SMX_SF_SLIDE  0x04u
#define SMX_SF_ACCENT 0x08u

typedef struct {
    uint8_t note;   /* MIDI note */
    uint8_t gate;   /* 5..100 % of the step */
    uint8_t vel;    /* 1..127 */
    uint8_t flags;  /* SMX_SF_* */
    uint8_t cv;     /* 0..127 Matrix curve lane */
} smx_step_t;

typedef enum { SMX_CV_OFF = 0, SMX_CV_CUTOFF, SMX_CV_PHASE, SMX_CV_RESO, SMX_CV_FM, SMX_CV_CONTOUR, SMX_CV_WARM, SMX_CV_PITCH, SMX_CV_DESTS } smx_cv_dest_t;
typedef enum { SMX_RES_8TH = 0, SMX_RES_16TH, SMX_RES_16T, SMX_RES_32ND, SMX_RES_COUNT } smx_res_t;

typedef struct {
    uint8_t length;     /* 8, 16, 32 or 64 */
    uint8_t res;        /* smx_res_t */
    uint8_t swing;      /* 50..75 */
    uint8_t cv_dest;    /* smx_cv_dest_t */
    uint8_t cv_smooth;  /* 0 stepped, 1 smooth */
    uint8_t preset;     /* 0xFF = free, else linked factory preset */
    uint8_t used;       /* has content */
    uint8_t pad;
    smx_step_t steps[SMX_STEPS];
} smx_pattern_t;

typedef struct {
    uint8_t slot;       /* 0..31 */
    uint8_t repeats;    /* 1..16 */
    int8_t  transpose;  /* -12..+12 */
} smx_stack_entry_t;

typedef enum { SMX_STACK_OFF = 0, SMX_STACK_LOOP, SMX_STACK_HOLD, SMX_STACK_MODES } smx_stack_mode_t;

/* ---- Arpeggiator ---- */
typedef enum {
    ARP_UP = 0, ARP_DOWN, ARP_UPDOWN, ARP_DOWNUP, ARP_RANDOM,
    ARP_ASPLAYED, ARP_OCTBOUNCE, ARP_BASSWALK, ARP_ACIDBOUNCE
} smx_arp_mode_t;

typedef struct {
    uint8_t on;
    uint8_t mode;     /* smx_arp_mode_t */
    uint8_t octaves;  /* 1..4 */
    uint8_t rate;     /* 0..5: 1/4 1/8 1/8T 1/16 1/16T 1/32 */
    uint8_t gate;     /* 10..100 */
    uint8_t latch;
} smx_arp_cfg_t;

/* ---- FX ---- */
typedef struct {
    uint8_t scr_algo, scr_drive, scr_tone, scr_mix;      /* SCREAM saturation */
    uint8_t cho_rate, cho_depth, cho_mix;                /* CF-101 chorus     */
    uint8_t dly_div, dly_fb, dly_pp, dly_mix;            /* DDL-1 delay       */
    uint8_t rev_decay, rev_damp, rev_mix;                /* RV-7 reverb       */
} smx_fx_cfg_t;

typedef struct {
    uint8_t bpm;           /* 40..220 */
    uint8_t speaker_mode;  /* 0 = FM1 SPK, 1 = LINE/PHONES */
    uint8_t midi_ch;       /* 0..15 */
    uint8_t sync;          /* 0 internal, 1 external MIDI clock */
    uint8_t preset;        /* last factory preset 0..63 */
    uint8_t slot;          /* current pattern slot */
    uint8_t stack_mode;    /* smx_stack_mode_t */
    uint8_t stack_count;   /* 0..32 */
    int8_t  oct;           /* keyboard octave offset -1..+2 */
    uint8_t user_patch;    /* last user patch, 0xFF if factory */
    uint8_t pad[2];
    smx_fx_cfg_t  fx;
    smx_arp_cfg_t arp;
    smx_patch_t   patch;   /* current edited patch */
} smx_global_t;

typedef struct {
    uint32_t           magic;
    smx_global_t       g;
    smx_stack_entry_t  stack[SMX_STACK_MAX];
    smx_patch_t        user[SMX_USER_PATCHES];
    smx_pattern_t      pat[SMX_SLOTS];
} smx_save_t;

/* ---- Parameter descriptors (generic UI/editing) ---- */
typedef struct {
    const char *name;   /* <= 6 chars for knob labels */
    int8_t      min;
    int8_t      max;
} smx_param_desc_t;

extern const smx_param_desc_t smx_param_desc[P_COUNT];

#endif

/* SUBMATRIX v2.0.0 - Acid Line Generator Types, Parameters & Layered Pattern Model (FM-1_730) */
#ifndef SMX_TYPES_H
#define SMX_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SMX_MAGIC          0x35584D53u /* 'SMX5' (v2.1.0 int16 params & editing during play) */
#define SMX_FORMAT_VERSION 5u
#define SMX_MAX_BLOCK      256u
#define SMX_CTRL_BLOCK     8u

#define SMX_STEPS          64u
#define SMX_SLOTS          32u
#define SMX_UNDO_MAX       8u

/* Editable parameters (0..25):
 * Pages (0..19, 4 per page on K1..K4 when stopped) + 6 TB-303 Performance Knobs (20..25) */
typedef enum {
    /* Page 0: GLOBAL */
    AP_BPM = 0,     /* 60..200 BPM */
    AP_SWING,       /* 50..75 % */
    AP_LENGTH,      /* 0..3 -> 8, 16, 32, 64 steps */
    AP_COMPLEXITY,  /* 0..100 % */
    /* Page 1: ENVELOPE (VCA ADSR) */
    AP_ENV_A,       /* 0..100 */
    AP_ENV_D,       /* 0..100 */
    AP_ENV_S,       /* 0..100 */
    AP_ENV_R,       /* 0..100 */
    /* Page 2: ASPECT (303 Tone Character) */
    AP_WAVE,        /* 0..100 (0=Saw, 100=303 Square) */
    AP_CONTOUR,     /* 0..100 (220-550 Hz body sculpt) */
    AP_WARM,        /* 0..100 (Missing-Fundamental FM-1 speaker weight) */
    AP_SATUR,       /* 0..100 (Pre-filter analog saturation) */
    /* Page 3: PATTERN (Generator Controls) */
    AP_DENSITY,     /* 15..100 % */
    AP_RANGE,       /* 1..3 octaves */
    AP_SLIDE,       /* 0..100 % */
    AP_CHAOS,       /* 0..100 % */
    /* Page 4: AUDIO (Single-Knob FX Macros, 0=bypass) */
    AP_COMP,        /* 0..100 % Compressor */
    AP_DIST,        /* 0..100 % Acid Distortion */
    AP_REVERB,      /* 0..100 % Reverb */
    AP_DELAY,       /* 0..100 % Synced 1/8D Delay */
    /* 6 Classic TB-303 Top Panel Performance Knobs */
    AP_CUTOFF,      /* 0..100 % */
    AP_RESO,        /* 0..100 % */
    AP_ENVMOD,      /* 0..100 % */
    AP_DECAY,       /* 0..100 % (Filter MEG Decay) */
    AP_TUNE,        /* -12..+12 semitones */
    AP_ACCENT,      /* 0..100 % Accent intensity */
    AP_COUNT
} smx_acid_param_t;

typedef enum {
    PG_GLOBAL = 0,
    PG_ENVELOPE,
    PG_ASPECT,
    PG_PATTERN,
    PG_AUDIO,
    PG_COUNT
} smx_param_page_t;

/* Layered Step: Rhythm and Melody are strictly decoupled so GLO & 4+4 Alterers preserve the untouched layer! */
#define SMX_RF_ON      0x01u
#define SMX_RF_TIE     0x02u
#define SMX_RF_ACCENT  0x04u
#define SMX_MF_SLIDE   0x01u

typedef struct {
    uint8_t r_flags;   /* SMX_RF_ON | SMX_RF_TIE | SMX_RF_ACCENT */
    uint8_t gate;      /* 20..100 % of step duration */
    int8_t  degree;    /* scale degree offset or chromatic offset if chaos */
    int8_t  oct;       /* octave offset (-1..+3) relative to track root */
    uint8_t m_flags;   /* SMX_MF_SLIDE */
} smx_step_t; /* 5 bytes */

typedef enum {
    SMX_SC_MINOR = 0,
    SMX_SC_PHRYGIAN,
    SMX_SC_DORIAN,
    SMX_SC_PENTAMIN,
    SMX_SC_BLUES,
    SMX_SC_ACIDCHROM,
    SMX_SC_COUNT
} smx_scale_t;

typedef struct {
    uint8_t    used;
    uint8_t    root;          /* MIDI root E1..D2 (28..38) */
    uint8_t    scale;         /* smx_scale_t */
    uint8_t    reserved;
    int16_t    p[AP_COUNT];   /* All 26 parameters stored per track (supports BPM 60..200!) */
    smx_step_t steps[SMX_STEPS];
} smx_track_t; /* 4 + 52 + 320 = 376 bytes */

typedef struct {
    uint32_t    magic;
    uint8_t     active_slot;
    uint8_t     speaker_mode; /* 0 = FM1 SPK (internal speaker psychoacoustic boost), 1 = LINE/PHONES */
    uint8_t     midi_ch;      /* 0..15 */
    uint8_t     reserved;
    smx_track_t slots[SMX_SLOTS]; /* 32 savable Acid Tracks = 12,032 bytes! */
} smx_save_t; /* 12,040 bytes -> fits cleanly inside 16 KiB A/B Flash slots! */

typedef struct {
    const char *name;
    int16_t     min;
    int16_t     max;
    int16_t     def;
} smx_param_info_t;

extern const smx_param_info_t smx_param_info[AP_COUNT];


/* Track Origin & Safe Live/Step/Arp Keyboard Recording Modes (v2) */
#define SMX_ORIGIN_GEN      0u
#define SMX_ORIGIN_USER     1u
#define SMX_ORIGIN_INSPIRED 2u
#define SMX_KBD_CHOP        0u
#define SMX_KBD_PLAY        1u
#define SMX_MF_RAW_MIDI     0x80u

typedef enum {
    SMX_PMODE_LIVE = 0,
    SMX_PMODE_STEP,
    SMX_PMODE_ARP_UP,
    SMX_PMODE_ARP_DN,
    SMX_PMODE_ARP_UD,
    SMX_PMODE_ARP_RND,
    SMX_PMODE_COUNT
} smx_play_mode_t;

#endif

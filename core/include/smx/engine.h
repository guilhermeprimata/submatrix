/* SUBMATRIX v2.0.0 - Top-level Acid Line Generator Engine (TB-303 + Sequencer + CHOP + FX + Undo) */
#ifndef SMX_ENGINE_H
#define SMX_ENGINE_H

#include "smx/types.h"
#include "smx/spsc.h"
#include "smx/acid.h"
#include "smx/fx.h"
#include "smx/chop.h"

typedef enum {
    SMX_CMD_NONE = 0,
    SMX_CMD_PLAY,
    SMX_CMD_STOP,
    SMX_CMD_GEN_FULL,
    SMX_CMD_GEN_RHYTHM,
    SMX_CMD_GEN_MELODY,
    SMX_CMD_GEN_INSPIRE,
    SMX_CMD_LIVE_KEY,
    SMX_CMD_CLEAR_USER,
    SMX_CMD_ALTER_MELODY,
    SMX_CMD_ALTER_RHYTHM,
    SMX_CMD_UNDO,
    SMX_CMD_CHOP_KEYS,
    SMX_CMD_LOAD_SLOT,
    SMX_CMD_MIDI_BYTE,
    SMX_CMD_PANIC,
    SMX_CMD_SET_SPEAKER
} smx_cmd_type_t;

typedef enum {
    SMX_OP_NONE = 0,
    SMX_OP_GEN_FULL_PARAMS,
    SMX_OP_GEN_FULL_RAND,
    SMX_OP_GEN_RHYTHM,
    SMX_OP_GEN_MELODY,
    SMX_OP_GEN_INSPIRE,
    SMX_OP_ALT_MELODY,
    SMX_OP_ALT_RHYTHM,
    SMX_OP_LOAD_SLOT
} smx_pending_op_t;

typedef struct {
    uint32_t     sr;
    uint32_t     rng;
    uint32_t     dirty_gen;
    bool         flash_ok;
    uint32_t     flash_saves;

    smx_track_t  live;                  /* Active playing/editing track (double-buffered from UI ops) */
    smx_track_t  user_seed;
    bool         has_user_seed;
    uint8_t      kbd_mode;
    uint8_t      play_mode;
    uint8_t      arp_rate;
    int8_t       rec_oct;
    bool         rec_arm;
    bool         rec_replace;
    uint8_t      step_cursor;
    uint32_t     arp_sample_acc;
    uint8_t      arp_idx;
    int8_t       arp_dir;
    smx_save_t   bank;                  /* 32 savable slots + global device settings */

    /* 8-level Undo ring buffer */
    smx_track_t  undo_ring[SMX_UNDO_MAX];
    uint8_t      undo_head;
    uint8_t      undo_count;

    /* Sequencer transport & bar-quantized pending op */
    bool         playing;
    uint8_t      step;
    uint32_t     sample_in_step;
    uint32_t     step_len;
    uint32_t     gate_off_at;
    bool         fired;
    bool         gate_open;
    uint8_t      cur_midi;              /* Currently active MIDI note (for central-octave key LEDs) */
    uint32_t     wraps;

    uint8_t      pending_op;
    uint8_t      pending_arg;
    uint32_t     pending_seed;

    /* Audio engines */
    smx_303_t    voice;
    smx_fx_t     fx;
    smx_chop_t   chop;
    smx_spsc_t   cmd_q;

    /* Live CHOP key state mirrored for UI/LEDs */
    uint32_t     key_mask;
    uint8_t      chop_white;
    uint8_t      chop_black;

    /* MIDI I/O */
    uint8_t      midi_status;
    uint8_t      midi_d0;
    uint8_t      midi_need;
    uint8_t      midi_tx_buf[32];
    uint8_t      midi_tx_r;
    uint8_t      midi_tx_w;

    float        mono_buf[SMX_MAX_BLOCK];
    float        buf_l[SMX_MAX_BLOCK];
    float        buf_r[SMX_MAX_BLOCK];
} smx_engine_t;

void   smx_engine_init(smx_engine_t *eng, uint32_t sample_rate);
void   smx_engine_sync_hardware(smx_engine_t *eng);
void   smx_engine_process(smx_engine_t *eng, float *out_lr, uint32_t frames);

/* Command posting (UI -> Audio ISR) */
bool   smx_engine_post_play(smx_engine_t *eng, bool start);
bool   smx_engine_post_gen(smx_engine_t *eng, uint8_t cmd_type, uint8_t arg, uint32_t seed);
bool   smx_engine_post_undo(smx_engine_t *eng);
bool   smx_engine_post_live_key(smx_engine_t *eng, uint8_t key_id, bool pressed);
bool   smx_engine_post_clear_user(smx_engine_t *eng);
bool   smx_engine_post_chop_keys(smx_engine_t *eng, uint32_t key_mask, uint8_t white_idx, uint8_t black_idx);
bool   smx_engine_post_load_slot(smx_engine_t *eng, uint8_t slot);
bool   smx_engine_post_midi_byte(smx_engine_t *eng, uint8_t byte);
bool   smx_engine_post_panic(smx_engine_t *eng);
bool   smx_engine_post_speaker(smx_engine_t *eng, uint8_t mode);
size_t smx_engine_pop_midi_tx(smx_engine_t *eng, uint8_t *dst, size_t max_len);

/* Synchronous helpers for unit tests & UI direct ops */
void   smx_engine_push_undo(smx_engine_t *eng);
bool   smx_engine_pop_undo(smx_engine_t *eng);
void   smx_engine_save_to_slot(smx_engine_t *eng, uint8_t slot);
void   smx_engine_load_from_slot(smx_engine_t *eng, uint8_t slot);
uint32_t smx_engine_step_len_for(const smx_engine_t *eng, uint8_t s);

#endif

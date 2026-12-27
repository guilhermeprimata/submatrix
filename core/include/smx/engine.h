/* SUBMATRIX - Top-level portable audio engine (SubTractor + Matrix + Arp + Live Keys + FX + MIDI) */
#ifndef SMX_ENGINE_H
#define SMX_ENGINE_H

#include "smx/types.h"
#include "smx/spsc.h"
#include "smx/synth.h"
#include "smx/seq.h"
#include "smx/fx.h"
#include "smx/presets.h"

typedef enum {
    SMX_CMD_NONE = 0,
    SMX_CMD_PLAY_TOGGLE,
    SMX_CMD_KEY_DOWN,
    SMX_CMD_KEY_UP,
    SMX_CMD_MIDI_BYTE,
    SMX_CMD_PANIC,
    SMX_CMD_SYNC_PARAMS,
    SMX_CMD_SELECT_SLOT
} smx_cmd_type_t;

typedef struct {
    uint32_t     sr;
    uint32_t     rng;
    uint32_t     dirty_gen;
    bool         flash_ok;
    uint32_t     flash_saves;

    smx_save_t   data;          /* complete persistent state: global + stack + 16 user patches + 32 patterns */
    smx_synth_t  synth;
    smx_seq_t    seq;
    smx_arp_t    arp;
    smx_fx_t     fx;
    smx_spsc_t   cmd_q;

    /* Live monophonic last-note priority stack */
    uint8_t      live_stack[SMX_HELD_MAX];
    uint8_t      live_n;
    uint32_t     key_mask;      /* 27-key pressed bitmask */

    /* External MIDI parser */
    uint8_t      midi_status;
    uint8_t      midi_d0;
    uint8_t      midi_need;
    uint8_t      midi_tx_buf[32];
    uint8_t      midi_tx_r;
    uint8_t      midi_tx_w;
    uint32_t     midi_clk_count;

    float        mono_buf[SMX_MAX_BLOCK];
} smx_engine_t;

void   smx_engine_init(smx_engine_t *eng, uint32_t sample_rate);
void   smx_engine_load_factory(smx_engine_t *eng);
void   smx_engine_sync_params(smx_engine_t *eng);
void   smx_engine_load_preset(smx_engine_t *eng, uint8_t preset_idx);
void   smx_engine_mutate_patch(smx_engine_t *eng, uint8_t amount_pct);
void   smx_engine_process(smx_engine_t *eng, float *out_lr, uint32_t frames);

/* Lock-free UI -> Audio command posting */
bool   smx_engine_post_play_toggle(smx_engine_t *eng);
bool   smx_engine_post_key(smx_engine_t *eng, uint8_t midi_note, uint8_t vel, bool down);
bool   smx_engine_post_midi_byte(smx_engine_t *eng, uint8_t byte);
bool   smx_engine_post_panic(smx_engine_t *eng);
bool   smx_engine_post_sync(smx_engine_t *eng);
bool   smx_engine_post_select_slot(smx_engine_t *eng, uint8_t slot, bool immediate);
size_t smx_engine_pop_midi_tx(smx_engine_t *eng, uint8_t *dst, size_t max_len);

/* Helpers for direct/synchronous host tests */
void   smx_engine_apply_key(smx_engine_t *eng, uint8_t midi_note, uint8_t vel, bool down);

#endif

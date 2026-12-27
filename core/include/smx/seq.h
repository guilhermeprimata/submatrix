/* SUBMATRIX - Matrix pattern sequencer, live loop recorder, RPG-8 arpeggiator, pattern bank & pattern stack */
#ifndef SMX_SEQ_H
#define SMX_SEQ_H

#include "smx/synth.h"

#define SMX_NONE_U32 0xFFFFFFFFu
#define SMX_HELD_MAX 8u

typedef enum { SMX_OWN_NONE = 0, SMX_OWN_SEQ, SMX_OWN_LIVE, SMX_OWN_ARP } smx_owner_t;

/* ---- arpeggiator ---- */
typedef struct {
    uint8_t  notes[SMX_HELD_MAX];     /* in played order */
    uint8_t  n;
    uint8_t  phys;                    /* physically held count (for latch) */
    uint32_t idx;                     /* arp step counter */
    uint32_t sample, step_len, gate_off_at;
    bool     gate_open, fired, running;
    uint8_t  cur_note;
    uint32_t rng;
} smx_arp_t;

uint8_t smx_arp_pick(const smx_arp_cfg_t *c, const uint8_t *notes, uint8_t n, uint32_t idx,
                     uint32_t *rng, bool *accent, bool *slide);
float   smx_arp_rate_beats(uint8_t rate);

/* ---- sequencer ---- */
typedef struct {
    smx_synth_t        *syn;
    smx_pattern_t      *pat;          /* [SMX_SLOTS] */
    smx_stack_entry_t  *stack;        /* [SMX_STACK_MAX] */
    smx_global_t       *g;
    float               sr;

    bool     playing, rec;
    uint8_t  cur_slot, pending_slot, stack_idx, stack_rep;
    int8_t   transpose;
    uint8_t  step, edit_step;
    uint32_t sample_in_step, step_len, gate_off_at;
    bool     fired, gate_open;
    uint8_t  owner;
    bool     suppress;                /* live keys / arp own the voice */
    uint32_t abs_step;
    uint32_t wraps;                   /* completed pattern loops (UI/tests) */

    /* live recording */
    bool     rec_active; uint8_t rec_step; uint32_t rec_start_abs; uint32_t rec_start_frac; uint8_t rec_note;

    uint32_t rng;
} smx_seq_t;

void  smx_seq_init(smx_seq_t *q, smx_synth_t *syn, smx_pattern_t *pat, smx_stack_entry_t *stack, smx_global_t *g, float sr);
void  smx_seq_start(smx_seq_t *q);
void  smx_seq_stop(smx_seq_t *q);
void  smx_seq_events(smx_seq_t *q);                 /* fire everything due at the current sample */
uint32_t smx_seq_next_dist(const smx_seq_t *q);     /* samples until the next event */
void  smx_seq_advance(smx_seq_t *q, uint32_t n);
void  smx_seq_update_cv(smx_seq_t *q);
void  smx_seq_select_slot(smx_seq_t *q, uint8_t slot, bool immediate);
uint32_t smx_seq_step_len_for(const smx_seq_t *q, uint8_t step);

/* live record */
void  smx_seq_rec_key_down(smx_seq_t *q, uint8_t note, uint8_t vel, bool overlap);
void  smx_seq_rec_key_up(smx_seq_t *q);
void  smx_seq_step_record(smx_seq_t *q, uint8_t note, uint8_t vel);

/* editing helpers shared with UI */
void  smx_pattern_transpose(smx_pattern_t *p, int semis);
void  smx_pattern_double(smx_pattern_t *p);                 /* 8->16->32->64, duplicates content */
void  smx_pattern_mutate(smx_pattern_t *p, uint32_t *rng, uint8_t amount);
void  smx_pattern_set_length(smx_pattern_t *p, uint8_t len);
uint8_t smx_step_rate_div(uint8_t res);                     /* steps per beat */

int   smx_stack_add(smx_global_t *g, smx_stack_entry_t *st, uint8_t slot, uint8_t reps, int8_t tr);
void  smx_stack_delete(smx_global_t *g, smx_stack_entry_t *st, uint8_t idx);
void  smx_stack_insert(smx_global_t *g, smx_stack_entry_t *st, uint8_t idx, uint8_t slot, uint8_t reps, int8_t tr);

/* arp */
void  smx_arp_init(smx_arp_t *a);
void  smx_arp_key_down(smx_arp_t *a, const smx_arp_cfg_t *c, uint8_t note);
void  smx_arp_key_up(smx_arp_t *a, const smx_arp_cfg_t *c, uint8_t note);
void  smx_arp_clear(smx_arp_t *a);
void  smx_arp_events(smx_arp_t *a, const smx_arp_cfg_t *c, smx_synth_t *syn, float bpm, float sr, uint8_t *owner);
uint32_t smx_arp_next_dist(const smx_arp_t *a);
void  smx_arp_advance(smx_arp_t *a, uint32_t n);
void  smx_arp_capture(const smx_arp_t *a, const smx_arp_cfg_t *c, smx_pattern_t *dst, uint8_t len);

#endif

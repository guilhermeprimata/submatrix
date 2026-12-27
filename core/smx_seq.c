/* SUBMATRIX - Matrix-style pattern sequencer with Gate/Tie/Slide/Accent/CV lane, live loop recording and Pattern Stack */
#include "smx/seq.h"
#include <string.h>

uint8_t smx_step_rate_div(uint8_t res)
{
    static const uint8_t d[4] = { 2u, 4u, 6u, 8u };
    return d[res & 3u];
}

void smx_seq_init(smx_seq_t *q, smx_synth_t *syn, smx_pattern_t *pat, smx_stack_entry_t *stack, smx_global_t *g, float sr)
{
    memset(q, 0, sizeof(*q));
    q->syn = syn; q->pat = pat; q->stack = stack; q->g = g; q->sr = sr;
    q->pending_slot = 0xFFu; q->gate_off_at = SMX_NONE_U32;
    q->cur_slot = g->slot % SMX_SLOTS;
    q->step_len = 6000u; q->rng = 0xA5F00D1u;
}

uint32_t smx_seq_step_len_for(const smx_seq_t *q, uint8_t step)
{
    const smx_pattern_t *p = &q->pat[q->cur_slot];
    float bpm = (float)q->g->bpm;
    if (bpm < 30.0f) bpm = 30.0f;
    float base = q->sr * 60.0f / (bpm * (float)smx_step_rate_div(p->res));
    float sw = (float)smx_clampi(p->swing, 50, 75) * 0.01f;
    float len = (step & 1u) ? base * 2.0f * (1.0f - sw) : base * 2.0f * sw;
    if (len < 8.0f) len = 8.0f;
    return (uint32_t)len;
}

static void set_owner_off(smx_seq_t *q)
{
    if (q->gate_open && q->owner == SMX_OWN_SEQ) smx_synth_note_off(q->syn);
    q->gate_open = false;
}

void smx_seq_start(smx_seq_t *q)
{
    if (q->g->stack_mode != SMX_STACK_OFF && q->g->stack_count > 0u) {
        q->stack_idx = 0u; q->stack_rep = 0u;
        q->cur_slot = q->stack[0].slot % SMX_SLOTS;
        q->transpose = q->stack[0].transpose;
    } else if (q->pending_slot != 0xFFu) {
        q->cur_slot = q->pending_slot; q->pending_slot = 0xFFu; q->transpose = 0;
    }
    q->step = 0u; q->sample_in_step = 0u; q->fired = false; q->gate_open = false;
    q->gate_off_at = SMX_NONE_U32; q->abs_step = 0u;
    q->step_len = smx_seq_step_len_for(q, 0u);
    q->playing = true;
}

void smx_seq_stop(smx_seq_t *q)
{
    if (q->owner == SMX_OWN_SEQ && q->gate_open) smx_synth_note_off(q->syn);
    q->gate_open = false;
    q->playing = false; q->rec_active = false; q->gate_off_at = SMX_NONE_U32;
    smx_synth_set_cv(q->syn, SMX_CV_OFF, 0.0f);
}

void smx_seq_select_slot(smx_seq_t *q, uint8_t slot, bool immediate)
{
    slot %= SMX_SLOTS;
    if (immediate || !q->playing) {
        q->cur_slot = slot; q->pending_slot = 0xFFu; q->transpose = 0;
        if (q->step >= q->pat[slot].length) q->step = 0u;
        q->g->slot = slot;
    } else {
        q->pending_slot = slot;
    }
}

static void fire_step(smx_seq_t *q)
{
    const smx_pattern_t *p = &q->pat[q->cur_slot];
    const uint8_t len = p->length;
    const smx_step_t *st = &p->steps[q->step];
    q->step_len = smx_seq_step_len_for(q, q->step);
    smx_seq_update_cv(q);

    if (!(st->flags & SMX_SF_ACTIVE)) {
        set_owner_off(q);
        q->gate_off_at = SMX_NONE_U32;
        return;
    }
    if (q->suppress) { q->gate_open = false; q->gate_off_at = SMX_NONE_U32; return; }

    int nt = (int)st->note + (int)q->transpose;
    nt = smx_clampi(nt, 12, 100);
    bool accent = (st->flags & SMX_SF_ACCENT) != 0u;
    if (st->flags & SMX_SF_TIE) {
        if (!q->gate_open || q->owner != SMX_OWN_SEQ) smx_synth_note_on(q->syn, (uint8_t)nt, st->vel, accent, false);
    } else if ((st->flags & SMX_SF_SLIDE) && q->gate_open && q->owner == SMX_OWN_SEQ) {
        smx_synth_note_on(q->syn, (uint8_t)nt, st->vel, accent, true);
    } else {
        smx_synth_note_on(q->syn, (uint8_t)nt, st->vel, accent, false);
    }
    q->gate_open = true; q->owner = SMX_OWN_SEQ;

    uint8_t next = (uint8_t)((q->step + 1u) % len);
    uint8_t nf = p->steps[next].flags;
    bool hold = (nf & SMX_SF_ACTIVE) && (nf & (SMX_SF_TIE | SMX_SF_SLIDE)) && len > 1u;
    if (hold || st->gate >= 100u) q->gate_off_at = SMX_NONE_U32;
    else {
        uint32_t g = (q->step_len * (uint32_t)smx_clampi(st->gate, 5, 99)) / 100u;
        if (g < 2u) g = 2u;
        q->gate_off_at = g;
    }
}

void smx_seq_events(smx_seq_t *q)
{
    if (!q->playing) return;
    if (!q->fired && q->sample_in_step == 0u) { fire_step(q); q->fired = true; }
    if (q->gate_off_at != SMX_NONE_U32 && q->sample_in_step >= q->gate_off_at) {
        set_owner_off(q);
        q->gate_off_at = SMX_NONE_U32;
    }
}

uint32_t smx_seq_next_dist(const smx_seq_t *q)
{
    if (!q->playing) return SMX_NONE_U32;
    if (!q->fired) return 0u;
    uint32_t d = (q->step_len > q->sample_in_step) ? (q->step_len - q->sample_in_step) : 1u;
    if (q->gate_off_at != SMX_NONE_U32 && q->gate_off_at > q->sample_in_step) {
        uint32_t g = q->gate_off_at - q->sample_in_step;
        if (g < d) d = g;
    }
    return d ? d : 1u;
}

static void pattern_wrap(smx_seq_t *q)
{
    q->wraps++;
    const smx_global_t *g = q->g;
    if (g->stack_mode != SMX_STACK_OFF && g->stack_count > 0u) {
        const smx_stack_entry_t *e = &q->stack[q->stack_idx % SMX_STACK_MAX];
        q->stack_rep++;
        if (q->stack_rep >= (e->repeats ? e->repeats : 1u)) {
            q->stack_rep = 0u;
            q->stack_idx++;
            if (q->stack_idx >= g->stack_count) q->stack_idx = (g->stack_mode == SMX_STACK_LOOP) ? 0u : (uint8_t)(g->stack_count - 1u);
        }
        const smx_stack_entry_t *n = &q->stack[q->stack_idx % SMX_STACK_MAX];
        q->cur_slot = n->slot % SMX_SLOTS;
        q->transpose = n->transpose;
    } else if (q->pending_slot != 0xFFu) {
        q->cur_slot = q->pending_slot; q->pending_slot = 0xFFu; q->transpose = 0;
        q->g->slot = q->cur_slot;
    }
}

void smx_seq_advance(smx_seq_t *q, uint32_t n)
{
    if (!q->playing) return;
    q->sample_in_step += n;
    if (q->sample_in_step >= q->step_len) {
        q->sample_in_step = 0u;
        q->fired = false;
        q->abs_step++;
        q->step++;
        if (q->step >= q->pat[q->cur_slot].length) {
            q->step = 0u;
            pattern_wrap(q);
        }
        q->step_len = smx_seq_step_len_for(q, q->step);
    }
}

void smx_seq_update_cv(smx_seq_t *q)
{
    const smx_pattern_t *p = &q->pat[q->cur_slot];
    if (p->cv_dest == SMX_CV_OFF) { smx_synth_set_cv(q->syn, SMX_CV_OFF, 0.0f); return; }
    float a = ((float)p->steps[q->step].cv - 64.0f) * (1.0f / 64.0f);
    if (p->cv_smooth) {
        uint8_t nx = (uint8_t)((q->step + 1u) % p->length);
        float b = ((float)p->steps[nx].cv - 64.0f) * (1.0f / 64.0f);
        float t = (q->step_len > 0u) ? ((float)q->sample_in_step / (float)q->step_len) : 0.0f;
        a += (b - a) * t;
    }
    smx_synth_set_cv(q->syn, p->cv_dest, a);
}

/* ------------------------------------------------------------ live recording */
void smx_seq_rec_key_down(smx_seq_t *q, uint8_t note, uint8_t vel, bool overlap)
{
    if (!q->rec || !q->playing) return;
    smx_pattern_t *p = &q->pat[q->cur_slot];
    bool late = (q->sample_in_step * 2u) >= q->step_len;
    uint8_t tgt = late ? (uint8_t)((q->step + 1u) % p->length) : q->step;
    smx_step_t *st = &p->steps[tgt];
    int nn = (int)note - (int)q->transpose;
    st->note = (uint8_t)smx_clampi(nn, 0, 127);
    st->vel = vel ? vel : 100u;
    st->flags = (uint8_t)(SMX_SF_ACTIVE | (vel >= 110u ? SMX_SF_ACCENT : 0u) | (overlap ? SMX_SF_SLIDE : 0u));
    st->gate = 62u;
    p->used = 1u;
    q->rec_active = true; q->rec_step = tgt; q->rec_start_abs = q->abs_step + (late ? 1u : 0u);
    q->rec_note = st->note;
}

void smx_seq_rec_key_up(smx_seq_t *q)
{
    if (!q->rec_active) return;
    q->rec_active = false;
    smx_pattern_t *p = &q->pat[q->cur_slot];
    bool late = (q->sample_in_step * 2u) >= q->step_len;
    uint32_t now_abs = q->abs_step + (late ? 1u : 0u);
    uint32_t n = (now_abs > q->rec_start_abs) ? (now_abs - q->rec_start_abs) : 1u;
    if (n > p->length) n = p->length;
    smx_step_t *st = &p->steps[q->rec_step];
    if (n == 1u) { st->gate = 55u; return; }
    st->gate = 98u;
    for (uint32_t j = 1u; j < n; ++j) {
        smx_step_t *t = &p->steps[(q->rec_step + j) % p->length];
        t->note = q->rec_note; t->vel = st->vel;
        t->flags = SMX_SF_ACTIVE | SMX_SF_TIE;
        t->gate = (j == n - 1u) ? 70u : 98u;
    }
}

void smx_seq_step_record(smx_seq_t *q, uint8_t note, uint8_t vel)
{
    smx_pattern_t *p = &q->pat[q->cur_slot];
    uint8_t s = (uint8_t)(q->edit_step % p->length);
    smx_step_t *st = &p->steps[s];
    st->note = note; st->vel = vel ? vel : 100u; st->gate = 62u;
    st->flags = (uint8_t)(SMX_SF_ACTIVE | (vel >= 110u ? SMX_SF_ACCENT : 0u));
    p->used = 1u;
    q->edit_step = (uint8_t)((s + 1u) % p->length);
}

/* ------------------------------------------------------------ pattern editing */
void smx_pattern_transpose(smx_pattern_t *p, int semis)
{
    for (uint32_t i = 0u; i < SMX_STEPS; ++i)
        if (p->steps[i].flags & SMX_SF_ACTIVE) p->steps[i].note = (uint8_t)smx_clampi((int)p->steps[i].note + semis, 12, 100);
}

void smx_pattern_set_length(smx_pattern_t *p, uint8_t len)
{
    if (len <= 8u) len = 8u; else if (len <= 16u) len = 16u; else if (len <= 32u) len = 32u; else len = 64u;
    p->length = len;
}

void smx_pattern_double(smx_pattern_t *p)
{
    if (p->length >= 64u) return;
    for (uint32_t i = 0u; i < p->length; ++i) p->steps[p->length + i] = p->steps[i];
    p->length = (uint8_t)(p->length * 2u);
}

void smx_pattern_mutate(smx_pattern_t *p, uint32_t *rng, uint8_t amount)
{
    static const int8_t scale[6] = { 0, 3, 5, 7, 10, 12 };
    int root = 127;
    for (uint32_t i = 0u; i < p->length; ++i)
        if ((p->steps[i].flags & SMX_SF_ACTIVE) && p->steps[i].note < root) root = p->steps[i].note;
    if (root == 127) root = 33;
    float pr = (float)amount * 0.0015f;                 /* amount 0..100 -> 0..15% per step */
    for (uint32_t i = 0u; i < p->length; ++i) {
        smx_step_t *s = &p->steps[i];
        if (s->flags & SMX_SF_ACTIVE) {
            if (s->flags & SMX_SF_TIE) continue;
            if (smx_rng_f(rng) < pr) {
                uint32_t r = smx_rng_range(rng, 4u);
                if (r == 0u) s->note = (uint8_t)smx_clampi(root + scale[smx_rng_range(rng, 6u)] + ((smx_rng_range(rng, 4u) == 0u) ? 12 : 0), 24, 84);
                else if (r == 1u) s->flags ^= SMX_SF_ACCENT;
                else if (r == 2u) { if (i > 0u && (p->steps[i - 1u].flags & SMX_SF_ACTIVE)) s->flags ^= SMX_SF_SLIDE; }
                else s->gate = (uint8_t)smx_clampi((int)s->gate + (int)smx_rng_range(rng, 41u) - 20, 20, 98);
            }
        } else if (smx_rng_f(rng) < pr * 0.35f) {
            s->flags = SMX_SF_ACTIVE; s->note = (uint8_t)root; s->gate = 30u; s->vel = 70u;
        }
    }
    p->used = 1u;
}

/* ------------------------------------------------------------ pattern stack */
int smx_stack_add(smx_global_t *g, smx_stack_entry_t *st, uint8_t slot, uint8_t reps, int8_t tr)
{
    if (g->stack_count >= SMX_STACK_MAX) return -1;
    uint8_t i = g->stack_count++;
    st[i].slot = (uint8_t)(slot % SMX_SLOTS);
    st[i].repeats = (uint8_t)smx_clampi(reps, 1, 16);
    st[i].transpose = (int8_t)smx_clampi(tr, -12, 12);
    return i;
}

void smx_stack_delete(smx_global_t *g, smx_stack_entry_t *st, uint8_t idx)
{
    if (idx >= g->stack_count) return;
    for (uint8_t i = idx; i + 1u < g->stack_count; ++i) st[i] = st[i + 1u];
    g->stack_count--;
    memset(&st[g->stack_count], 0, sizeof(st[0]));
}

void smx_stack_insert(smx_global_t *g, smx_stack_entry_t *st, uint8_t idx, uint8_t slot, uint8_t reps, int8_t tr)
{
    if (g->stack_count >= SMX_STACK_MAX) return;
    if (idx > g->stack_count) idx = g->stack_count;
    for (uint8_t i = g->stack_count; i > idx; --i) st[i] = st[i - 1u];
    st[idx].slot = (uint8_t)(slot % SMX_SLOTS);
    st[idx].repeats = (uint8_t)smx_clampi(reps, 1, 16);
    st[idx].transpose = (int8_t)smx_clampi(tr, -12, 12);
    g->stack_count++;
}

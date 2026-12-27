/* SUBMATRIX - RPG-8 style arpeggiator (9 modes, 1-4 octaves, latch, capture-to-Matrix) */
#include "smx/seq.h"
#include <string.h>

float smx_arp_rate_beats(uint8_t rate)
{
    static const float b[6] = { 1.0f, 0.5f, 0.3333333f, 0.25f, 0.1666667f, 0.125f };
    return b[rate % 6u];
}

static void sort_asc(uint8_t *a, uint8_t n)
{
    for (uint8_t i = 1u; i < n; ++i) {
        uint8_t v = a[i]; int j = (int)i - 1;
        while (j >= 0 && a[j] > v) { a[j + 1] = a[j]; --j; }
        a[j + 1] = v;
    }
}

static uint8_t cap_note(int n) { return (uint8_t)smx_clampi(n, 12, 100); }

uint8_t smx_arp_pick(const smx_arp_cfg_t *c, const uint8_t *notes, uint8_t n, uint32_t idx,
                     uint32_t *rng, bool *accent, bool *slide)
{
    *accent = false; *slide = false;
    if (n == 0u) return 0u;
    uint8_t asc[SMX_HELD_MAX];
    memcpy(asc, notes, n);
    sort_asc(asc, n);
    uint32_t oct = c->octaves < 1u ? 1u : (c->octaves > 4u ? 4u : c->octaves);
    uint32_t M = (uint32_t)n * oct;
    uint8_t low = asc[0];
#define UPN(j)  cap_note((int)asc[(j) % n] + 12 * (int)((j) / n))
#define ASPN(j) cap_note((int)notes[(j) % n] + 12 * (int)((j) / n))
    switch (c->mode) {
    case ARP_UP:   { uint32_t j = idx % M; *accent = (j % n) == 0u && j != 0u; return UPN(j); }
    case ARP_DOWN: { uint32_t j = M - 1u - (idx % M); return UPN(j); }
    case ARP_UPDOWN:
    case ARP_DOWNUP: {
        uint32_t P = (M > 1u) ? (2u * M - 2u) : 1u, k = idx % P, j = (k < M) ? k : (P - k);
        if (c->mode == ARP_DOWNUP) j = M - 1u - j;
        return UPN(j); }
    case ARP_RANDOM: { uint32_t j = smx_rng_range(rng, M); *accent = (smx_rng_range(rng, 4u) == 0u); return UPN(j); }
    case ARP_ASPLAYED: { uint32_t j = idx % M; return ASPN(j); }
    case ARP_OCTBOUNCE: {
        if ((idx & 1u) == 0u) return low;
        uint32_t j = (idx / 2u) % M; *accent = true; return cap_note((int)UPN(j) + 12); }
    case ARP_BASSWALK: {
        static const uint8_t off[8] = { 0, 0, 7, 0, 10, 0, 12, 7 };
        uint32_t k = idx & 7u; *accent = (k == 2u || k == 4u); return cap_note((int)low + off[k]); }
    default: {
        static const uint8_t off[8] = { 0, 12, 0, 12, 3, 0, 12, 10 };
        uint32_t k = idx & 7u; *accent = (off[k] == 12u); *slide = (k == 4u || k == 7u); return cap_note((int)low + off[k]); }
    }
#undef UPN
#undef ASPN
}

void smx_arp_init(smx_arp_t *a)
{
    memset(a, 0, sizeof(*a));
    a->rng = 0x13572468u; a->step_len = 6000u; a->gate_off_at = SMX_NONE_U32;
}

void smx_arp_clear(smx_arp_t *a)
{
    a->n = 0u; a->phys = 0u; a->running = false;
}

void smx_arp_key_down(smx_arp_t *a, const smx_arp_cfg_t *c, uint8_t note)
{
    if (c->latch && a->phys == 0u) { a->n = 0u; }   /* new chord replaces the latched one */
    a->phys++;
    for (uint8_t i = 0u; i < a->n; ++i) if (a->notes[i] == note) return;
    if (a->n < SMX_HELD_MAX) a->notes[a->n++] = note;
    else { memmove(a->notes, a->notes + 1, SMX_HELD_MAX - 1u); a->notes[SMX_HELD_MAX - 1u] = note; }
    if (!a->running) { a->running = true; a->idx = 0u; a->sample = 0u; a->fired = false; }
}

void smx_arp_key_up(smx_arp_t *a, const smx_arp_cfg_t *c, uint8_t note)
{
    if (a->phys) a->phys--;
    if (c->latch) return;
    for (uint8_t i = 0u; i < a->n; ++i) {
        if (a->notes[i] == note) {
            for (uint8_t j = i; j + 1u < a->n; ++j) a->notes[j] = a->notes[j + 1u];
            a->n--;
            break;
        }
    }
    if (a->n == 0u) a->running = false;
}

void smx_arp_events(smx_arp_t *a, const smx_arp_cfg_t *c, smx_synth_t *syn, float bpm, float sr, uint8_t *owner)
{
    if (!c->on || !a->running || a->n == 0u) {
        if (a->gate_open) { smx_synth_note_off(syn); a->gate_open = false; if (*owner == SMX_OWN_ARP) *owner = SMX_OWN_NONE; }
        return;
    }
    float beats = smx_arp_rate_beats(c->rate);
    float len = sr * 60.0f / (bpm < 30.0f ? 30.0f : bpm) * beats;
    a->step_len = (len < 16.0f) ? 16u : (uint32_t)len;
    if (!a->fired && a->sample == 0u) {
        bool acc, sl;
        uint8_t nt = smx_arp_pick(c, a->notes, a->n, a->idx, &a->rng, &acc, &sl);
        bool leg = a->gate_open && sl;
        smx_synth_note_on(syn, nt, acc ? 120u : 100u, acc, leg);
        a->cur_note = nt; a->gate_open = true; a->fired = true; *owner = SMX_OWN_ARP;
        uint32_t g = (a->step_len * (uint32_t)smx_clampi(c->gate, 10, 100)) / 100u;
        a->gate_off_at = (c->gate >= 100u || g >= a->step_len) ? SMX_NONE_U32 : (g < 2u ? 2u : g);
    }
    if (a->gate_off_at != SMX_NONE_U32 && a->sample >= a->gate_off_at) {
        smx_synth_note_off(syn); a->gate_open = false; a->gate_off_at = SMX_NONE_U32;
    }
}

uint32_t smx_arp_next_dist(const smx_arp_t *a)
{
    if (!a->running) return SMX_NONE_U32;
    if (!a->fired) return 0u;
    uint32_t d = (a->step_len > a->sample) ? (a->step_len - a->sample) : 1u;
    if (a->gate_off_at != SMX_NONE_U32 && a->gate_off_at > a->sample) {
        uint32_t g = a->gate_off_at - a->sample;
        if (g < d) d = g;
    }
    return d ? d : 1u;
}

void smx_arp_advance(smx_arp_t *a, uint32_t n)
{
    if (!a->running) return;
    a->sample += n;
    if (a->sample >= a->step_len) { a->sample = 0u; a->fired = false; a->idx++; }
}

void smx_arp_capture(const smx_arp_t *a, const smx_arp_cfg_t *c, smx_pattern_t *dst, uint8_t len)
{
    if (a->n == 0u) return;
    smx_pattern_set_length(dst, len);
    dst->res = SMX_RES_16TH;
    uint32_t rng = a->rng;
    for (uint32_t i = 0u; i < dst->length; ++i) {
        bool acc, sl;
        uint8_t nt = smx_arp_pick(c, a->notes, a->n, i, &rng, &acc, &sl);
        smx_step_t *s = &dst->steps[i];
        s->note = nt; s->vel = acc ? 120u : 100u; s->gate = (uint8_t)smx_clampi(c->gate, 10, 98);
        s->flags = (uint8_t)(SMX_SF_ACTIVE | (acc ? SMX_SF_ACCENT : 0u) | (sl && i > 0u ? SMX_SF_SLIDE : 0u));
    }
    dst->used = 1u;
}

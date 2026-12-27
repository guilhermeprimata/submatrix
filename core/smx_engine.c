/* SUBMATRIX - Top-level portable audio engine implementation */
#include "smx/engine.h"
#include <string.h>

static void midi_tx_push(smx_engine_t *eng, uint8_t b)
{
    uint8_t next = (uint8_t)((eng->midi_tx_w + 1u) & 31u);
    if (next != eng->midi_tx_r) {
        eng->midi_tx_buf[eng->midi_tx_w] = b;
        eng->midi_tx_w = next;
    }
}

void smx_engine_load_factory(smx_engine_t *eng)
{
    if (!eng) return;
    memset(&eng->data, 0, sizeof(eng->data));
    eng->data.magic = SMX_MAGIC;
    smx_default_global(&eng->data.g);
    smx_default_stack(eng->data.stack, &eng->data.g.stack_count);

    /* Slots A1..B8 (0..15): 16 curated factory bass patterns; C1..D8 (16..31): clean empty user slots */
    for (uint8_t i = 0u; i < SMX_SLOTS; ++i) {
        if (i < SMX_NUM_FACTORY_PATTERNS) {
            smx_factory_pattern_get(i, &eng->data.pat[i]);
        } else {
            smx_pattern_clear(&eng->data.pat[i]);
        }
    }
    /* Initialize 16 user patch slots with a curated starter set */
    for (uint8_t u = 0u; u < SMX_USER_PATCHES; ++u) {
        smx_preset_get((uint8_t)(u * 4u), &eng->data.user[u]);
    }
}

void smx_engine_sync_params(smx_engine_t *eng)
{
    if (!eng) return;
    const smx_global_t *g = &eng->data.g;
    smx_synth_set_tempo(&eng->synth, (float)g->bpm);
    smx_synth_set_speaker(&eng->synth, g->speaker_mode);
    smx_synth_load_patch(&eng->synth, &g->patch);
    smx_fx_set_tempo(&eng->fx, (float)g->bpm);
    smx_fx_set_speaker(&eng->fx, g->speaker_mode);
    smx_fx_set_cfg(&eng->fx, &g->fx);
}

void smx_engine_init(smx_engine_t *eng, uint32_t sample_rate)
{
    if (!eng) return;
    memset(eng, 0, sizeof(*eng));
    eng->sr = (sample_rate >= 8000u && sample_rate <= 96000u) ? sample_rate : 44118u;
    eng->rng = 0x50B4A71Du;

    smx_wt_init();
    smx_spsc_init(&eng->cmd_q);
    smx_engine_load_factory(eng);

    float sr = (float)eng->sr;
    smx_synth_init(&eng->synth, sr);
    smx_seq_init(&eng->seq, &eng->synth, eng->data.pat, eng->data.stack, &eng->data.g, sr);
    smx_arp_init(&eng->arp);
    smx_fx_init(&eng->fx, sr);
    smx_engine_sync_params(eng);
}

void smx_engine_load_preset(smx_engine_t *eng, uint8_t preset_idx)
{
    if (!eng) return;
    preset_idx %= SMX_PRESETS;
    eng->data.g.preset = preset_idx;
    eng->data.g.user_patch = 0xFFu;
    smx_preset_get(preset_idx, &eng->data.g.patch);
    smx_synth_load_patch(&eng->synth, &eng->data.g.patch);
    eng->dirty_gen++;
}

void smx_engine_mutate_patch(smx_engine_t *eng, uint8_t amount_pct)
{
    if (!eng) return;
    smx_patch_mutate(&eng->data.g.patch, &eng->rng, amount_pct);
    smx_synth_load_patch(&eng->synth, &eng->data.g.patch);
    eng->dirty_gen++;
}

void smx_engine_apply_key(smx_engine_t *eng, uint8_t midi_note, uint8_t vel, bool down)
{
    if (!eng) return;
    if (vel == 0u) vel = 104u;

    /* Arpeggiator intercepts live keyboard when ARP is ON */
    if (eng->data.g.arp.on) {
        if (down) smx_arp_key_down(&eng->arp, &eng->data.g.arp, midi_note);
        else      smx_arp_key_up(&eng->arp, &eng->data.g.arp, midi_note);
        eng->seq.suppress = eng->arp.running;
        return;
    }

    if (down) {
        bool overlap = (eng->live_n > 0u);
        /* Remove duplicate if already in stack */
        for (uint8_t i = 0u; i < eng->live_n; ++i) {
            if (eng->live_stack[i] == midi_note) {
                for (uint8_t j = i; j + 1u < eng->live_n; ++j) eng->live_stack[j] = eng->live_stack[j + 1u];
                eng->live_n--;
                break;
            }
        }
        if (eng->live_n < SMX_HELD_MAX) {
            eng->live_stack[eng->live_n++] = midi_note;
        } else {
            memmove(eng->live_stack, eng->live_stack + 1, SMX_HELD_MAX - 1u);
            eng->live_stack[SMX_HELD_MAX - 1u] = midi_note;
        }
        bool accent = (vel >= 112u);
        smx_synth_note_on(&eng->synth, midi_note, vel, accent, overlap);
        eng->seq.owner = SMX_OWN_LIVE;
        eng->seq.suppress = true;

        /* Recording hooks: live overdub if playing, step-record if stopped */
        if (eng->seq.rec) {
            if (eng->seq.playing) {
                smx_seq_rec_key_down(&eng->seq, midi_note, vel, overlap);
            } else {
                smx_seq_step_record(&eng->seq, midi_note, vel);
            }
            eng->dirty_gen++;
        }
    } else {
        for (uint8_t i = 0u; i < eng->live_n; ++i) {
            if (eng->live_stack[i] == midi_note) {
                for (uint8_t j = i; j + 1u < eng->live_n; ++j) eng->live_stack[j] = eng->live_stack[j + 1u];
                eng->live_n--;
                break;
            }
        }
        if (eng->live_n > 0u) {
            /* Return legato to previous held note */
            uint8_t prev = eng->live_stack[eng->live_n - 1u];
            smx_synth_note_on(&eng->synth, prev, 100u, false, true);
        } else {
            if (eng->seq.owner == SMX_OWN_LIVE) {
                smx_synth_note_off(&eng->synth);
                eng->seq.owner = SMX_OWN_NONE;
            }
            eng->seq.suppress = false;
            if (eng->seq.rec_active) {
                smx_seq_rec_key_up(&eng->seq);
                eng->dirty_gen++;
            }
        }
    }
}

static void handle_midi_byte(smx_engine_t *eng, uint8_t b)
{
    /* Real-time messages (can appear anywhere) */
    if (b >= 0xF8u) {
        if (b == 0xFAu) { /* Start */
            smx_seq_start(&eng->seq);
            eng->midi_clk_count = 0u;
        } else if (b == 0xFCu) { /* Stop */
            smx_seq_stop(&eng->seq);
        } else if (b == 0xFBu) { /* Continue */
            eng->seq.playing = true;
        } else if (b == 0xF8u) { /* Clock */
            eng->midi_clk_count++;
        }
        return;
    }
    if (b & 0x80u) {
        if (b >= 0xF0u) { eng->midi_status = 0u; eng->midi_need = 0u; return; }
        eng->midi_status = b;
        uint8_t hi = (uint8_t)(b & 0xF0u);
        eng->midi_need = (hi == 0xC0u || hi == 0xD0u) ? 1u : 2u;
        return;
    }
    if (eng->midi_status == 0u || eng->midi_need == 0u) return;

    uint8_t ch = (uint8_t)(eng->midi_status & 0x0Fu);
    uint8_t hi = (uint8_t)(eng->midi_status & 0xF0u);
    if (eng->midi_need == 2u) {
        eng->midi_d0 = b;
        eng->midi_need = 1u;
        return;
    }
    /* Complete message */
    eng->midi_need = (hi == 0xC0u || hi == 0xD0u) ? 1u : 2u;
    if (ch != eng->data.g.midi_ch) return;

    if (hi == 0x90u) {
        if (b > 0u) smx_engine_apply_key(eng, eng->midi_d0, b, true);
        else        smx_engine_apply_key(eng, eng->midi_d0, 0u, false);
    } else if (hi == 0x80u) {
        smx_engine_apply_key(eng, eng->midi_d0, 0u, false);
    } else if (hi == 0xB0u) {
        /* Standard Bass Synth MIDI CCs */
        uint8_t cc = eng->midi_d0;
        if (cc == 74u)      { eng->data.g.patch.v[P_CUT] = (int8_t)b; smx_synth_load_patch(&eng->synth, &eng->data.g.patch); }
        else if (cc == 71u) { eng->data.g.patch.v[P_RESO] = (int8_t)b; smx_synth_load_patch(&eng->synth, &eng->data.g.patch); }
        else if (cc == 1u)  { eng->data.g.patch.v[P_WARM] = (int8_t)b; smx_synth_load_patch(&eng->synth, &eng->data.g.patch); }
        else if (cc == 72u) { eng->data.g.patch.v[P_CONTOUR] = (int8_t)b; smx_synth_load_patch(&eng->synth, &eng->data.g.patch); }
        else if (cc == 120u || cc == 123u) {
            eng->live_n = 0u;
            smx_arp_clear(&eng->arp);
            smx_synth_all_off(&eng->synth);
        }
    } else if (hi == 0xC0u) {
        smx_engine_load_preset(eng, (uint8_t)(b % SMX_PRESETS));
    }
}

static void drain_commands(smx_engine_t *eng)
{
    smx_msg_t msg;
    while (smx_spsc_pop(&eng->cmd_q, &msg)) {
        switch (msg.type) {
        case SMX_CMD_PLAY_TOGGLE:
            if (eng->seq.playing) {
                smx_seq_stop(&eng->seq);
                midi_tx_push(eng, 0xFCu);
            } else {
                smx_seq_start(&eng->seq);
                midi_tx_push(eng, 0xFAu);
            }
            break;
        case SMX_CMD_KEY_DOWN:
            smx_engine_apply_key(eng, msg.a, msg.b, true);
            break;
        case SMX_CMD_KEY_UP:
            smx_engine_apply_key(eng, msg.a, msg.b, false);
            break;
        case SMX_CMD_MIDI_BYTE:
            handle_midi_byte(eng, msg.a);
            break;
        case SMX_CMD_PANIC:
            eng->live_n = 0u;
            eng->seq.suppress = false;
            smx_arp_clear(&eng->arp);
            smx_seq_stop(&eng->seq);
            smx_synth_all_off(&eng->synth);
            smx_fx_reset(&eng->fx);
            break;
        case SMX_CMD_SYNC_PARAMS:
            smx_engine_sync_params(eng);
            break;
        case SMX_CMD_SELECT_SLOT:
            smx_seq_select_slot(&eng->seq, msg.a, msg.b != 0u);
            break;
        default:
            break;
        }
    }
}

void smx_engine_process(smx_engine_t *eng, float *out_lr, uint32_t frames)
{
    if (!eng || !out_lr || frames == 0u) return;
    drain_commands(eng);

    uint32_t done = 0u;
    while (done < frames) {
        uint32_t chunk = frames - done;
        if (chunk > SMX_MAX_BLOCK) chunk = SMX_MAX_BLOCK;

        /* Sample-accurate sub-block splitting across both Matrix Sequencer and RPG-8 Arpeggiator */
        smx_seq_events(&eng->seq);
        smx_arp_events(&eng->arp, &eng->data.g.arp, &eng->synth, (float)eng->data.g.bpm, (float)eng->sr, &eng->seq.owner);
        eng->seq.suppress = (eng->live_n > 0u) || (eng->data.g.arp.on && eng->arp.running);

        uint32_t sub = chunk;
        uint32_t d_seq = smx_seq_next_dist(&eng->seq);
        uint32_t d_arp = smx_arp_next_dist(&eng->arp);
        if (d_seq > 0u && d_seq < sub) sub = d_seq;
        if (d_arp > 0u && d_arp < sub) sub = d_arp;
        if (sub == 0u) sub = 1u;

        if (eng->seq.playing) smx_seq_update_cv(&eng->seq);

        smx_synth_render(&eng->synth, eng->mono_buf, sub);
        smx_fx_process(&eng->fx, eng->mono_buf, &out_lr[done * 2u], sub);

        smx_seq_advance(&eng->seq, sub);
        smx_arp_advance(&eng->arp, sub);
        done += sub;
    }
}

bool smx_engine_post_play_toggle(smx_engine_t *eng)
{
    if (!eng) return false;
    smx_msg_t m = { .type = SMX_CMD_PLAY_TOGGLE };
    return smx_spsc_push(&eng->cmd_q, &m);
}

bool smx_engine_post_key(smx_engine_t *eng, uint8_t midi_note, uint8_t vel, bool down)
{
    if (!eng) return false;
    smx_msg_t m = { .type = (uint8_t)(down ? SMX_CMD_KEY_DOWN : SMX_CMD_KEY_UP), .a = midi_note, .b = vel };
    return smx_spsc_push(&eng->cmd_q, &m);
}

bool smx_engine_post_midi_byte(smx_engine_t *eng, uint8_t byte)
{
    if (!eng) return false;
    smx_msg_t m = { .type = SMX_CMD_MIDI_BYTE, .a = byte };
    return smx_spsc_push(&eng->cmd_q, &m);
}

bool smx_engine_post_panic(smx_engine_t *eng)
{
    if (!eng) return false;
    smx_msg_t m = { .type = SMX_CMD_PANIC };
    return smx_spsc_push(&eng->cmd_q, &m);
}

bool smx_engine_post_sync(smx_engine_t *eng)
{
    if (!eng) return false;
    smx_msg_t m = { .type = SMX_CMD_SYNC_PARAMS };
    return smx_spsc_push(&eng->cmd_q, &m);
}

bool smx_engine_post_select_slot(smx_engine_t *eng, uint8_t slot, bool immediate)
{
    if (!eng) return false;
    smx_msg_t m = { .type = SMX_CMD_SELECT_SLOT, .a = slot, .b = (uint8_t)(immediate ? 1u : 0u) };
    return smx_spsc_push(&eng->cmd_q, &m);
}

size_t smx_engine_pop_midi_tx(smx_engine_t *eng, uint8_t *dst, size_t max_len)
{
    if (!eng || !dst || max_len == 0u) return 0u;
    size_t n = 0u;
    while (n < max_len && eng->midi_tx_r != eng->midi_tx_w) {
        dst[n++] = eng->midi_tx_buf[eng->midi_tx_r];
        eng->midi_tx_r = (uint8_t)((eng->midi_tx_r + 1u) & 31u);
    }
    return n;
}

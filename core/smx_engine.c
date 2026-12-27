/* SUBMATRIX v2.0.0 - Top-level Audio Engine (Bar-Quantized Acid Ops, Undo, CHOP & MIDI) */
#include "smx/engine.h"
#include <string.h>

#define SMX_NONE_U32 0xFFFFFFFFu

static void midi_tx_push(smx_engine_t *eng, uint8_t b)
{
    uint8_t next = (uint8_t)((eng->midi_tx_w + 1u) & 31u);
    if (next != eng->midi_tx_r) {
        eng->midi_tx_buf[eng->midi_tx_w] = b;
        eng->midi_tx_w = next;
    }
}

void smx_engine_push_undo(smx_engine_t *eng)
{
    if (!eng) return;
    eng->undo_ring[eng->undo_head] = eng->live;
    eng->undo_head = (uint8_t)((eng->undo_head + 1u) % SMX_UNDO_MAX);
    if (eng->undo_count < SMX_UNDO_MAX) eng->undo_count++;
}

bool smx_engine_pop_undo(smx_engine_t *eng)
{
    if (!eng || eng->undo_count == 0u) return false;
    eng->undo_head = (uint8_t)((eng->undo_head + SMX_UNDO_MAX - 1u) % SMX_UNDO_MAX);
    eng->undo_count--;
    eng->live = eng->undo_ring[eng->undo_head];
    uint8_t len = smx_track_length_steps(&eng->live);
    if (eng->step >= len) eng->step = 0u;
    smx_engine_sync_hardware(eng);
    eng->dirty_gen++;
    return true;
}

uint32_t smx_engine_step_len_for(const smx_engine_t *eng, uint8_t s)
{
    float bpm = (float)smx_clampi(eng->live.p[AP_BPM], 60, 200);
    float base = (float)eng->sr * 60.0f / (bpm * 4.0f); /* 16th-note step */
    float sw = (float)smx_clampi(eng->live.p[AP_SWING], 50, 75) * 0.01f;
    float len = (s & 1u) ? base * 2.0f * (1.0f - sw) : base * 2.0f * sw;
    return (len < 16.0f) ? 16u : (uint32_t)len;
}

void smx_engine_sync_hardware(smx_engine_t *eng)
{
    if (!eng) return;
    smx_303_set_speaker(&eng->voice, eng->bank.speaker_mode);
    smx_fx_set_speaker(&eng->fx, eng->bank.speaker_mode);
    smx_fx_set_tempo(&eng->fx, (float)smx_clampi(eng->live.p[AP_BPM], 60, 200));
}

void smx_engine_init(smx_engine_t *eng, uint32_t sample_rate)
{
    if (!eng) return;
    memset(eng, 0, sizeof(*eng));
    smx_dsp_tables_init();
    eng->sr = (sample_rate >= 8000u && sample_rate <= 96000u) ? sample_rate : 44118u;
    eng->rng = 0x303AC1D5u;
    eng->gate_off_at = SMX_NONE_U32;
    eng->chop_white = 255u;
    eng->chop_black = 255u;

    smx_spsc_init(&eng->cmd_q);
    eng->bank.magic = SMX_MAGIC;
    eng->bank.speaker_mode = 0u; /* FM-1 internal speaker balanced psychoacoustic mode */
    eng->bank.midi_ch = 0u;
    smx_track_init_default(&eng->live, &eng->rng);

    float sr = (float)eng->sr;
    smx_303_init(&eng->voice, sr);
    smx_fx_init(&eng->fx, sr);
    smx_chop_init(&eng->chop, sr);
    eng->step_len = smx_engine_step_len_for(eng, 0u);
    smx_engine_sync_hardware(eng);
}

void smx_engine_save_to_slot(smx_engine_t *eng, uint8_t slot)
{
    if (!eng) return;
    slot %= SMX_SLOTS;
    eng->bank.slots[slot] = eng->live;
    eng->bank.slots[slot].used = 1u;
    eng->bank.active_slot = slot;
    eng->dirty_gen++;
}

void smx_engine_load_from_slot(smx_engine_t *eng, uint8_t slot)
{
    if (!eng) return;
    slot %= SMX_SLOTS;
    if (eng->bank.slots[slot].used) {
        smx_engine_push_undo(eng);
        eng->live = eng->bank.slots[slot];
        eng->bank.active_slot = slot;
        uint8_t len = smx_track_length_steps(&eng->live);
        if (eng->step >= len) eng->step = 0u;
        smx_engine_sync_hardware(eng);
        eng->dirty_gen++;
    }
}

static void apply_track_op(smx_engine_t *eng, uint8_t op, uint8_t arg, uint32_t seed)
{
    uint32_t rng = seed ? seed : (eng->rng ^ 0xA55A1234u);
    smx_engine_push_undo(eng);
    switch (op) {
    case SMX_OP_GEN_FULL_PARAMS: smx_gen_full(&eng->live, &rng); break;
    case SMX_OP_GEN_FULL_RAND:   smx_gen_randomize_params(&eng->live, &rng); smx_gen_full(&eng->live, &rng); break;
    case SMX_OP_GEN_RHYTHM:      smx_gen_rhythm(&eng->live, &rng); break;
    case SMX_OP_GEN_MELODY:      smx_gen_melody(&eng->live, &rng); break;
    case SMX_OP_ALT_MELODY:      smx_alter_melody(&eng->live, arg, &rng); break;
    case SMX_OP_ALT_RHYTHM:      smx_alter_rhythm(&eng->live, arg, &rng); break;
    case SMX_OP_LOAD_SLOT:       smx_engine_load_from_slot(eng, arg); break;
    default: break;
    }
    eng->rng = rng;
    smx_engine_sync_hardware(eng);
    eng->dirty_gen++;
}

static void seq_start(smx_engine_t *eng)
{
    eng->step = 0u;
    eng->sample_in_step = 0u;
    eng->fired = false;
    eng->gate_open = false;
    eng->gate_off_at = SMX_NONE_U32;
    eng->step_len = smx_engine_step_len_for(eng, 0u);
    eng->playing = true;
}

static void seq_stop(smx_engine_t *eng)
{
    if (eng->gate_open) smx_303_note_off(&eng->voice);
    eng->gate_open = false;
    eng->playing = false;
    eng->gate_off_at = SMX_NONE_U32;
    eng->pending_op = SMX_OP_NONE;
}

static void fire_step(smx_engine_t *eng)
{
    const uint8_t len = smx_track_length_steps(&eng->live);
    const smx_step_t *st = &eng->live.steps[eng->step];
    eng->step_len = smx_engine_step_len_for(eng, eng->step);

    if (!(st->r_flags & SMX_RF_ON)) {
        if (eng->gate_open) {
            smx_303_note_off(&eng->voice);
            eng->gate_open = false;
        }
        eng->gate_off_at = SMX_NONE_U32;
        return;
    }

    uint8_t midi = smx_step_to_midi(&eng->live, st);
    eng->cur_midi = midi;
    bool acc = (st->r_flags & SMX_RF_ACCENT) != 0u;
    uint8_t prev = (uint8_t)((eng->step + len - 1u) % len);
    bool prev_slid = (eng->live.steps[prev].r_flags & SMX_RF_ON) && (eng->live.steps[prev].m_flags & SMX_MF_SLIDE);

    if (st->r_flags & SMX_RF_TIE) {
        if (!eng->gate_open) smx_303_note_on(&eng->voice, midi, acc, false);
    } else if (prev_slid && eng->gate_open) {
        smx_303_note_on(&eng->voice, midi, acc, true);
    } else {
        smx_303_note_on(&eng->voice, midi, acc, false);
    }
    eng->gate_open = true;

    uint8_t nxt = (uint8_t)((eng->step + 1u) % len);
    bool hold = (eng->live.steps[nxt].r_flags & SMX_RF_ON) &&
                ((eng->live.steps[nxt].r_flags & SMX_RF_TIE) || (st->m_flags & SMX_MF_SLIDE)) && len > 1u;
    if (hold || st->gate >= 100u) {
        eng->gate_off_at = SMX_NONE_U32;
    } else {
        uint32_t g = (eng->step_len * (uint32_t)smx_clampi(st->gate, 20, 99)) / 100u;
        if (g < 4u) g = 4u;
        eng->gate_off_at = g;
    }
}

static void handle_midi_byte(smx_engine_t *eng, uint8_t b)
{
    if (b >= 0xF8u) {
        if (b == 0xFAu) seq_start(eng);
        else if (b == 0xFCu) seq_stop(eng);
        else if (b == 0xFBu) eng->playing = true;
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
    if (eng->midi_need == 2u) { eng->midi_d0 = b; eng->midi_need = 1u; return; }

    uint8_t ch = (uint8_t)(eng->midi_status & 0x0Fu);
    uint8_t hi = (uint8_t)(eng->midi_status & 0xF0u);
    eng->midi_need = (hi == 0xC0u || hi == 0xD0u) ? 1u : 2u;
    if (ch != eng->bank.midi_ch) return;

    if (hi == 0xB0u) {
        uint8_t cc = eng->midi_d0;
        int8_t val = (int8_t)((b * 100u) / 127u);
        if (cc == 74u)      eng->live.p[AP_CUTOFF] = val;
        else if (cc == 71u) eng->live.p[AP_RESO]   = val;
        else if (cc == 73u) eng->live.p[AP_ENVMOD] = val;
        else if (cc == 72u) eng->live.p[AP_DECAY]  = val;
    }
}

static void queue_or_apply(smx_engine_t *eng, uint8_t op, uint8_t arg, uint32_t seed)
{
    if (eng->playing) {
        /* Apply seamlessly at bar wrap (or immediately on step 0) without cutting notes mid-step */
        eng->pending_op   = op;
        eng->pending_arg  = arg;
        eng->pending_seed = seed;
    } else {
        apply_track_op(eng, op, arg, seed);
    }
}

static void drain_commands(smx_engine_t *eng)
{
    smx_msg_t msg;
    while (smx_spsc_pop(&eng->cmd_q, &msg)) {
        switch (msg.type) {
        case SMX_CMD_PLAY:
            if (!eng->playing) { seq_start(eng); midi_tx_push(eng, 0xFAu); }
            break;
        case SMX_CMD_STOP:
            if (eng->playing) { seq_stop(eng); midi_tx_push(eng, 0xFCu); }
            break;
        case SMX_CMD_GEN_FULL:
            queue_or_apply(eng, msg.a ? SMX_OP_GEN_FULL_RAND : SMX_OP_GEN_FULL_PARAMS, 0u, (uint32_t)msg.i32);
            break;
        case SMX_CMD_GEN_RHYTHM:
            queue_or_apply(eng, SMX_OP_GEN_RHYTHM, 0u, (uint32_t)msg.i32);
            break;
        case SMX_CMD_GEN_MELODY:
            queue_or_apply(eng, SMX_OP_GEN_MELODY, 0u, (uint32_t)msg.i32);
            break;
        case SMX_CMD_ALTER_MELODY:
            queue_or_apply(eng, SMX_OP_ALT_MELODY, msg.a, (uint32_t)msg.i32);
            break;
        case SMX_CMD_ALTER_RHYTHM:
            queue_or_apply(eng, SMX_OP_ALT_RHYTHM, msg.a, (uint32_t)msg.i32);
            break;
        case SMX_CMD_UNDO:
            (void)smx_engine_pop_undo(eng);
            break;
        case SMX_CMD_LOAD_SLOT:
            queue_or_apply(eng, SMX_OP_LOAD_SLOT, msg.a, 0u);
            break;
        case SMX_CMD_CHOP_KEYS:
            eng->key_mask   = (uint32_t)msg.i32;
            eng->chop_white = msg.a;
            eng->chop_black = msg.b;
            smx_chop_set_keys(&eng->chop, eng->key_mask, eng->chop_white, eng->chop_black);
            break;
        case SMX_CMD_MIDI_BYTE:
            handle_midi_byte(eng, msg.a);
            break;
        case SMX_CMD_SET_SPEAKER:
            eng->bank.speaker_mode = msg.a ? 1u : 0u;
            smx_engine_sync_hardware(eng);
            break;
        case SMX_CMD_PANIC:
            seq_stop(eng);
            smx_303_all_off(&eng->voice);
            smx_fx_reset(&eng->fx);
            smx_chop_set_keys(&eng->chop, 0u, 255u, 255u);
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

    float bpm = (float)smx_clampi(eng->live.p[AP_BPM], 60, 200);
    smx_fx_set_tempo(&eng->fx, bpm);

    uint32_t done = 0u;
    while (done < frames) {
        uint32_t sub = frames - done;
        if (sub > SMX_MAX_BLOCK) sub = SMX_MAX_BLOCK;

        if (eng->playing) {
            if (!eng->fired && eng->sample_in_step == 0u) {
                fire_step(eng);
                eng->fired = true;
            }
            if (eng->gate_off_at != SMX_NONE_U32 && eng->sample_in_step >= eng->gate_off_at) {
                if (eng->gate_open) { smx_303_note_off(&eng->voice); eng->gate_open = false; }
                eng->gate_off_at = SMX_NONE_U32;
            }
            uint32_t dist = (eng->step_len > eng->sample_in_step) ? (eng->step_len - eng->sample_in_step) : 1u;
            if (eng->gate_off_at != SMX_NONE_U32 && eng->gate_off_at > eng->sample_in_step) {
                uint32_t gd = eng->gate_off_at - eng->sample_in_step;
                if (gd < dist) dist = gd;
            }
            if (dist < sub) sub = dist ? dist : 1u;
        }

        smx_303_render(&eng->voice, &eng->live, eng->mono_buf, sub);
        smx_fx_pre_chop(&eng->fx, &eng->live, eng->mono_buf, eng->buf_l, eng->buf_r, sub);
        smx_chop_process(&eng->chop, eng->buf_l, eng->buf_r, sub, bpm);
        smx_fx_post_chop(&eng->fx, &eng->live, eng->buf_l, eng->buf_r, &out_lr[done * 2u], sub);

        if (eng->playing) {
            eng->sample_in_step += sub;
            if (eng->sample_in_step >= eng->step_len) {
                eng->sample_in_step = 0u;
                eng->fired = false;
                eng->step++;
                uint8_t len = smx_track_length_steps(&eng->live);
                /* Trigger pending generator/alterer at bar wrap (every 16 steps or pattern wrap) so changes feel snappy & tight! */
                bool bar_boundary = ((eng->step % 16u) == 0u) || (eng->step >= len);
                if (eng->step >= len) {
                    eng->step = 0u;
                    eng->wraps++;
                }
                if (bar_boundary && eng->pending_op != SMX_OP_NONE) {
                    uint8_t op = eng->pending_op;
                    uint8_t arg = eng->pending_arg;
                    uint32_t seed = eng->pending_seed;
                    eng->pending_op = SMX_OP_NONE;
                    apply_track_op(eng, op, arg, seed);
                }
                eng->step_len = smx_engine_step_len_for(eng, eng->step);
            }
        }
        done += sub;
    }
}

bool smx_engine_post_play(smx_engine_t *eng, bool start)
{
    if (!eng) return false;
    smx_msg_t m = { .type = (uint8_t)(start ? SMX_CMD_PLAY : SMX_CMD_STOP) };
    return smx_spsc_push(&eng->cmd_q, &m);
}

bool smx_engine_post_gen(smx_engine_t *eng, uint8_t cmd_type, uint8_t arg, uint32_t seed)
{
    if (!eng) return false;
    smx_msg_t m = { .type = cmd_type, .a = arg, .i32 = (int32_t)seed };
    return smx_spsc_push(&eng->cmd_q, &m);
}

bool smx_engine_post_undo(smx_engine_t *eng)
{
    if (!eng) return false;
    smx_msg_t m = { .type = SMX_CMD_UNDO };
    return smx_spsc_push(&eng->cmd_q, &m);
}

bool smx_engine_post_chop_keys(smx_engine_t *eng, uint32_t key_mask, uint8_t white_idx, uint8_t black_idx)
{
    if (!eng) return false;
    smx_msg_t m = { .type = SMX_CMD_CHOP_KEYS, .a = white_idx, .b = black_idx, .i32 = (int32_t)key_mask };
    return smx_spsc_push(&eng->cmd_q, &m);
}

bool smx_engine_post_load_slot(smx_engine_t *eng, uint8_t slot)
{
    if (!eng) return false;
    smx_msg_t m = { .type = SMX_CMD_LOAD_SLOT, .a = slot };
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

bool smx_engine_post_speaker(smx_engine_t *eng, uint8_t mode)
{
    if (!eng) return false;
    smx_msg_t m = { .type = SMX_CMD_SET_SPEAKER, .a = mode };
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

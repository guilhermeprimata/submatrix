/* SUBMATRIX - Complete Propellerhead Reason UI (9 pages + Splash + 41 physical FM-1 LEDs) */
#include "smx/ui.h"
#include <stdio.h>
#include <string.h>

static const char *const k_note_names[12] = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};
static const char *const k_ph_names[3]    = { "OFF", "SUB -", "MUL X" };
static const char *const k_sub_names[3]   = { "SINE", "TRI", "SQR" };
static const char *const k_f1_names[5]    = { "LP24", "LP12", "BP12", "HP12", "NTCH" };
static const char *const k_f2_names[5]    = { "OFF", "LP12", "HP12", "NTCH", "BP12" };
static const char *const k_mdest_names[7] = { "OFF", "PHASE", "FM", "PITCH", "MIX", "F2CUT", "RESO" };
static const char *const k_ldest_names[11]= { "OFF", "PITCH", "OSC2", "CUT1", "CUT2", "PHASE", "MIX", "FM", "AMP", "RESO", "WARM" };
static const char *const k_lwave_names[8] = { "TRI", "SAWDN", "SAWUP", "SQR", "S&H", "SMTH", "SINE", "PLS" };
static const char *const k_lsync_names[12]= { "FREE", "1/1", "1/2", "1/4D", "1/4", "1/8D", "1/8", "1/8T", "1/16", "1/32", "2BAR", "4BAR" };
static const char *const k_cv_names[8]    = { "OFF", "CUTOF", "PHASE", "RESO", "FM", "CONTR", "WARM", "PITCH" };
static const char *const k_res_names[4]   = { "1/8", "1/16", "1/16T", "1/32" };
static const char *const k_stk_names[3]   = { "OFF", "LOOP", "HOLD" };
static const char *const k_arp_names[9]   = { "UP", "DOWN", "UP-DN", "DN-UP", "RAND", "PLAYD", "OCTBN", "BWALK", "ACID" };
static const char *const k_arate_names[6] = { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
static const char *const k_scr_names[4]   = { "TUBE", "TAPE", "OVERD", "SUBPN" };
static const char *const k_ddiv_names[6]  = { "1/16", "1/8T", "1/8", "1/8D", "1/4", "1/4D" };

static void fmt_slot(char *dst, uint8_t slot)
{
    slot %= SMX_SLOTS;
    dst[0] = (char)('A' + (slot / 8u));
    dst[1] = (char)('1' + (slot % 8u));
    dst[2] = '\0';
}

static void fmt_note(char *dst, uint8_t note)
{
    int oct = (int)(note / 12u) - 1;
    snprintf(dst, 6u, "%s%d", k_note_names[note % 12u], oct);
}

static uint8_t param_pct(const smx_patch_t *p, smx_param_t id)
{
    int lo = smx_param_desc[id].min, hi = smx_param_desc[id].max;
    int span = hi - lo;
    if (span <= 0) return 0u;
    int v = smx_clampi(p->v[id], lo, hi);
    return (uint8_t)(((v - lo) * 100) / span);
}

static void fmt_param_val(const smx_patch_t *p, smx_param_t id, char *buf, size_t cap)
{
    int8_t v = p->v[id];
    switch (id) {
    case P_O1W: case P_O2W: snprintf(buf, cap, "%.6s", smx_wave_names[(uint8_t)v % SMX_NUM_WAVES]); break;
    case P_PHMODE: snprintf(buf, cap, "%s", k_ph_names[(uint8_t)v % 3u]); break;
    case P_SUBW:   snprintf(buf, cap, "%s", k_sub_names[(uint8_t)v % 3u]); break;
    case P_SUBOCT: snprintf(buf, cap, "%s", v ? "-2OCT" : "-1OCT"); break;
    case P_F1TYPE: snprintf(buf, cap, "%s", k_f1_names[(uint8_t)v % 5u]); break;
    case P_F2TYPE: snprintf(buf, cap, "%s", k_f2_names[(uint8_t)v % 5u]); break;
    case P_MDEST:  snprintf(buf, cap, "%s", k_mdest_names[(uint8_t)v % 7u]); break;
    case P_L1W: case P_L2W: snprintf(buf, cap, "%s", k_lwave_names[(uint8_t)v % 8u]); break;
    case P_L1SYNC: case P_L2SYNC: snprintf(buf, cap, "%s", k_lsync_names[(uint8_t)v % 12u]); break;
    case P_L1DEST: case P_L2DEST: snprintf(buf, cap, "%s", k_ldest_names[(uint8_t)v % 11u]); break;
    case P_GMODE:  snprintf(buf, cap, "%s", v == 0 ? "OFF" : (v == 1 ? "LEGAT" : "ALWYS")); break;
    default:       snprintf(buf, cap, "%d", (int)v); break;
    }
}

static void adj_param(smx_engine_t *eng, smx_param_t id, int16_t delta)
{
    int lo = smx_param_desc[id].min, hi = smx_param_desc[id].max;
    int span = hi - lo;
    int step = (span >= 100) ? 2 : 1;
    int nv = smx_clampi((int)eng->data.g.patch.v[id] + (int)delta * step, lo, hi);
    eng->data.g.patch.v[id] = (int8_t)nv;
    smx_synth_load_patch(&eng->synth, &eng->data.g.patch);
    eng->dirty_gen++;
}

void smx_ui_init(smx_ui_t *ui, uint16_t *fb)
{
    if (!ui) return;
    memset(ui, 0, sizeof(*ui));
    smx_gfx_init(&ui->gfx, fb);
    ui->page = SMX_PAGE_SPLASH;
    ui->prev_page = SMX_PAGE_HOME;
    ui->needs_full_redraw = true;
}

void smx_ui_toast(smx_ui_t *ui, const char *msg)
{
    if (!ui || !msg) return;
    snprintf(ui->toast, sizeof(ui->toast), "%s", msg);
    ui->toast_ms = 1400u;
    ui->needs_full_redraw = true;
}

static void set_page(smx_ui_t *ui, smx_page_t p)
{
    if (ui->page != p) {
        ui->prev_page = ui->page;
        ui->page = p;
    }
    ui->needs_full_redraw = true;
}

void smx_ui_service(smx_ui_t *ui, smx_engine_t *eng, uint32_t dt_ms)
{
    if (!ui || !eng) return;
    ui->anim_ms += dt_ms;

    if (ui->page == SMX_PAGE_SPLASH) {
        ui->splash_ms += dt_ms;
        ui->needs_full_redraw = true;
        if (ui->splash_ms >= 1200u) {
            ui->page = SMX_PAGE_HOME;
            ui->needs_full_redraw = true;
        }
    }

    if (ui->toast_ms > 0u) {
        ui->toast_ms = (dt_ms >= ui->toast_ms) ? 0u : (uint16_t)(ui->toast_ms - dt_ms);
        if (ui->toast_ms == 0u) ui->needs_full_redraw = true;
    }
    if (ui->save_led_ms > 0u) {
        ui->save_led_ms = (dt_ms >= ui->save_led_ms) ? 0u : (uint16_t)(ui->save_led_ms - dt_ms);
    }

    /* Button hold detection */
    for (uint16_t b = 0u; b < SMX_BTN_COUNT; ++b) {
        if (!ui->btn_down[b] || ui->btn_hold_fired[b]) continue;
        ui->btn_hold_ms[b] = (uint16_t)(ui->btn_hold_ms[b] + dt_ms);
        if (b == SMX_BTN_SAVE && ui->btn_hold_ms[b] >= 750u) {
            ui->btn_hold_fired[b] = true;
            ui->flash_save_req = true;
            ui->save_led_ms = 700u;
            smx_ui_toast(ui, "SAVING FLASH A/B...");
        } else if (b == SMX_BTN_SEQ && ui->btn_hold_ms[b] >= 550u) {
            ui->btn_hold_fired[b] = true;
            set_page(ui, SMX_PAGE_STACK);
            smx_ui_toast(ui, "PATTERN STACK");
        } else if (b == SMX_BTN_HOME && ui->btn_hold_ms[b] >= 550u) {
            ui->btn_hold_fired[b] = true;
            set_page(ui, SMX_PAGE_MATRIX);
        } else if (b == SMX_BTN_ARP && ui->btn_hold_ms[b] >= 550u) {
            ui->btn_hold_fired[b] = true;
            eng->data.g.arp.latch = eng->data.g.arp.latch ? 0u : 1u;
            smx_ui_toast(ui, eng->data.g.arp.latch ? "ARP LATCH ON" : "ARP LATCH OFF");
        } else if (b == SMX_BTN_GLO && ui->btn_hold_ms[b] >= 550u) {
            ui->btn_hold_fired[b] = true;
            /* Mix live runtime entropy so every GLO hold crafts a fresh, heavy bassline */
            eng->rng ^= (ui->anim_ms * 2654435761u) ^ ((uint32_t)eng->seq.cur_slot << 16) ^ 0x9E3779B9u;
            uint8_t g_style = 0u, g_root = 33u;
            smx_pattern_generate_bass(&eng->data.pat[eng->seq.cur_slot], &eng->rng, &g_style, &g_root);
            eng->seq.edit_step = 0u;
            ui->mat_page = 0u;
            eng->dirty_gen++;
            if (!eng->seq.playing) {
                (void)smx_engine_post_play_toggle(eng);
            }
            char nb[8], msg[28];
            fmt_note(nb, g_root);
            snprintf(msg, sizeof(msg), "NEW BASS: %s %s", smx_bass_gen_style_name(g_style), nb);
            smx_ui_toast(ui, msg);
            ui->needs_full_redraw = true;
        } else if (b == SMX_BTN_REC && ui->btn_hold_ms[b] >= 1100u) {
            ui->btn_hold_fired[b] = true;
            smx_pattern_clear(&eng->data.pat[eng->seq.cur_slot]);
            eng->dirty_gen++;
            smx_ui_toast(ui, "PATTERN CLEARED");
        } else if (b == SMX_BTN_EDIT && ui->btn_hold_ms[b] >= 650u && ui->page == SMX_PAGE_MATRIX) {
            ui->btn_hold_fired[b] = true;
            smx_pattern_mutate(&eng->data.pat[eng->seq.cur_slot], &eng->rng, 50u);
            eng->dirty_gen++;
            smx_ui_toast(ui, "PATTERN MUTATED!");
        }
    }

    if (eng->seq.step != ui->last_step || eng->seq.cur_slot != ui->last_slot || eng->seq.playing != ui->last_playing) {
        ui->last_step = eng->seq.step;
        ui->last_slot = eng->seq.cur_slot;
        ui->last_playing = eng->seq.playing;
        if (ui->page == SMX_PAGE_MATRIX && eng->seq.playing) {
            ui->mat_page = (uint8_t)(eng->seq.step / 16u);
        }
        ui->needs_full_redraw = true;
    }
    /* Keep live scope / LFO animation refreshed on active pages */
    if (ui->page == SMX_PAGE_HOME || ui->page == SMX_PAGE_LFO || ui->page == SMX_PAGE_ARP) {
        ui->needs_full_redraw = true;
    }
}

void smx_ui_on_button(smx_ui_t *ui, smx_engine_t *eng, uint16_t btn_id, bool pressed)
{
    if (!ui || !eng || btn_id >= SMX_BTN_COUNT) return;
    if (ui->page == SMX_PAGE_SPLASH && pressed) {
        ui->page = SMX_PAGE_HOME;
        ui->needs_full_redraw = true;
    }

    if (pressed) {
        ui->btn_down[btn_id] = true;
        ui->btn_hold_ms[btn_id] = 0u;
        ui->btn_hold_fired[btn_id] = false;

        /* Immediate transport & octave responses */
        if (btn_id == SMX_BTN_PLAY) {
            (void)smx_engine_post_play_toggle(eng);
            ui->needs_full_redraw = true;
        } else if (btn_id == SMX_BTN_OCT_MINUS) {
            if (ui->btn_down[SMX_BTN_GLO]) {
                smx_pattern_transpose(&eng->data.pat[eng->seq.cur_slot], -1);
                eng->dirty_gen++;
                smx_ui_toast(ui, "PATTERN -1 ST");
            } else {
                eng->data.g.oct = (int8_t)smx_clampi((int)eng->data.g.oct - 1, -2, 2);
                char msg[20]; snprintf(msg, sizeof(msg), "OCTAVE %+d", (int)eng->data.g.oct);
                smx_ui_toast(ui, msg);
            }
        } else if (btn_id == SMX_BTN_OCT_PLUS) {
            if (ui->btn_down[SMX_BTN_GLO]) {
                smx_pattern_transpose(&eng->data.pat[eng->seq.cur_slot], +1);
                eng->dirty_gen++;
                smx_ui_toast(ui, "PATTERN +1 ST");
            } else {
                eng->data.g.oct = (int8_t)smx_clampi((int)eng->data.g.oct + 1, -2, 2);
                char msg[20]; snprintf(msg, sizeof(msg), "OCTAVE %+d", (int)eng->data.g.oct);
                smx_ui_toast(ui, msg);
            }
        }
        return;
    }

    /* Button released: fire tap action if hold did not already trigger */
    bool was_hold = ui->btn_hold_fired[btn_id];
    ui->btn_down[btn_id] = false;
    ui->btn_hold_ms[btn_id] = 0u;
    ui->btn_hold_fired[btn_id] = false;
    if (was_hold) return;

    switch (btn_id) {
    case SMX_BTN_HOME:
        if (ui->page == SMX_PAGE_HOME) ui->home_sub = (uint8_t)((ui->home_sub + 1u) % 3u);
        set_page(ui, SMX_PAGE_HOME);
        break;
    case SMX_BTN_SEL:
        if (ui->page == SMX_PAGE_STACK) {
            int idx = smx_stack_add(&eng->data.g, eng->data.stack, eng->seq.cur_slot, 2u, 0);
            if (idx >= 0) {
                ui->stack_cursor = (uint8_t)idx;
                eng->dirty_gen++;
                smx_ui_toast(ui, "ADDED TO STACK");
            } else {
                smx_ui_toast(ui, "STACK FULL (32)");
            }
        } else {
            if (ui->page == SMX_PAGE_OSC) ui->osc_sub = (uint8_t)((ui->osc_sub + 1u) % 3u);
            set_page(ui, SMX_PAGE_OSC);
        }
        break;
    case SMX_BTN_ENV:
        if (ui->page == SMX_PAGE_ENV) ui->env_tab = (uint8_t)((ui->env_tab + 1u) % 4u);
        set_page(ui, SMX_PAGE_ENV);
        break;
    case SMX_BTN_LFO:
        if (ui->page == SMX_PAGE_LFO) ui->lfo_tab ^= 1u;
        set_page(ui, SMX_PAGE_LFO);
        break;
    case SMX_BTN_FX:
        if (ui->page == SMX_PAGE_FX) ui->fx_tab = (uint8_t)((ui->fx_tab + 1u) % 4u);
        set_page(ui, SMX_PAGE_FX);
        break;
    case SMX_BTN_SEQ:
        if (ui->page == SMX_PAGE_MATRIX) ui->mat_sub ^= 1u;
        set_page(ui, SMX_PAGE_MATRIX);
        break;
    case SMX_BTN_ARP:
        if (ui->page == SMX_PAGE_ARP) {
            eng->data.g.arp.on = eng->data.g.arp.on ? 0u : 1u;
            if (!eng->data.g.arp.on) smx_arp_clear(&eng->arp);
            smx_ui_toast(ui, eng->data.g.arp.on ? "ARP ENABLED" : "ARP OFF");
        } else {
            eng->data.g.arp.on = 1u;
            set_page(ui, SMX_PAGE_ARP);
        }
        eng->dirty_gen++;
        break;
    case SMX_BTN_GLO:
        if (ui->page == SMX_PAGE_STACK) {
            eng->data.g.stack_mode = (uint8_t)((eng->data.g.stack_mode + 1u) % SMX_STACK_MODES);
            eng->dirty_gen++;
            char msg[24]; snprintf(msg, sizeof(msg), "STACK: %s", k_stk_names[eng->data.g.stack_mode]);
            smx_ui_toast(ui, msg);
        } else {
            set_page(ui, SMX_PAGE_GLOBAL);
        }
        break;
    case SMX_BTN_REC:
        eng->seq.rec = !eng->seq.rec;
        smx_ui_toast(ui, eng->seq.rec ? (eng->seq.playing ? "LIVE LOOP REC ON" : "STEP REC ON") : "REC OFF");
        ui->needs_full_redraw = true;
        break;
    case SMX_BTN_SAVE:
        if (ui->page == SMX_PAGE_ARP && eng->arp.n > 0u) {
            smx_pattern_t *pat = &eng->data.pat[eng->seq.cur_slot];
            smx_arp_capture(&eng->arp, &eng->data.g.arp, pat, pat->length);
            eng->dirty_gen++;
            smx_ui_toast(ui, "ARP CAPTURED TO SLOT!");
        } else {
            /* Quick tap saves current edited patch into user patch slot (0..15) */
            uint8_t u = (uint8_t)(eng->seq.cur_slot % SMX_USER_PATCHES);
            eng->data.user[u] = eng->data.g.patch;
            eng->data.g.user_patch = u;
            eng->dirty_gen++;
            smx_ui_toast(ui, "SLOT SAVED (HOLD:FLASH)");
        }
        break;
    case SMX_BTN_EDIT:
        if (ui->page == SMX_PAGE_HOME) {
            ui->home_sub = (uint8_t)((ui->home_sub + 1u) % 3u);
        } else if (ui->page == SMX_PAGE_OSC) {
            ui->osc_sub = (uint8_t)((ui->osc_sub + 1u) % 3u);
        } else if (ui->page == SMX_PAGE_ENV) {
            ui->env_tab = (uint8_t)((ui->env_tab + 1u) % 4u);
        } else if (ui->page == SMX_PAGE_LFO) {
            smx_param_t sp = ui->lfo_tab ? P_L2SYNC : P_L1SYNC;
            eng->data.g.patch.v[sp] = eng->data.g.patch.v[sp] ? 0 : 6;
            smx_synth_load_patch(&eng->synth, &eng->data.g.patch);
            eng->dirty_gen++;
        } else if (ui->page == SMX_PAGE_MATRIX) {
            /* Cycle step attributes: OFF -> ON -> ACCENT -> SLIDE -> TIE -> OFF */
            smx_pattern_t *pat = &eng->data.pat[eng->seq.cur_slot];
            smx_step_t *st = &pat->steps[eng->seq.edit_step % pat->length];
            uint8_t f = st->flags;
            if (!(f & SMX_SF_ACTIVE))      st->flags = SMX_SF_ACTIVE;
            else if (!(f & SMX_SF_ACCENT) && !(f & SMX_SF_SLIDE) && !(f & SMX_SF_TIE)) st->flags = SMX_SF_ACTIVE | SMX_SF_ACCENT;
            else if (f & SMX_SF_ACCENT)    st->flags = SMX_SF_ACTIVE | SMX_SF_SLIDE;
            else if (f & SMX_SF_SLIDE)     st->flags = SMX_SF_ACTIVE | SMX_SF_TIE;
            else                           st->flags = 0u;
            pat->used = 1u;
            eng->dirty_gen++;
        } else if (ui->page == SMX_PAGE_STACK) {
            if (eng->data.g.stack_count > 0u) {
                smx_stack_delete(&eng->data.g, eng->data.stack, ui->stack_cursor);
                if (ui->stack_cursor >= eng->data.g.stack_count && ui->stack_cursor > 0u) ui->stack_cursor--;
                eng->dirty_gen++;
                smx_ui_toast(ui, "REMOVED FROM STACK");
            }
        } else if (ui->page == SMX_PAGE_GLOBAL) {
            eng->data.g.speaker_mode ^= 1u;
            (void)smx_engine_post_sync(eng);
            eng->dirty_gen++;
            smx_ui_toast(ui, eng->data.g.speaker_mode ? "MODE: LINE / PHONES" : "MODE: FM1 SPEAKER");
        }
        ui->needs_full_redraw = true;
        break;
    default:
        break;
    }
}

void smx_ui_on_key(smx_ui_t *ui, smx_engine_t *eng, uint16_t key_id, bool pressed)
{
    if (!ui || !eng || key_id >= 27u) return;
    if (ui->page == SMX_PAGE_SPLASH && pressed) {
        ui->page = SMX_PAGE_HOME;
        ui->needs_full_redraw = true;
    }

    if (pressed) eng->key_mask |= (1u << key_id);
    else         eng->key_mask &= ~(1u << key_id);

    /* Quick bank slot select when on STACK page and holding SEQ */
    if (pressed && ui->page == SMX_PAGE_STACK && ui->btn_down[SMX_BTN_SEQ] && key_id < 16u) {
        (void)smx_engine_post_select_slot(eng, (uint8_t)key_id, !eng->seq.playing);
        ui->needs_full_redraw = true;
        return;
    }

    /* Bass-centric keyboard range: FM-1 key 0 defaults to F1 (MIDI 29) so C2..G3 is right under fingers! */
    int note = 29 + (int)key_id + (int)eng->data.g.oct * 12;
    note = smx_clampi(note, 16, 96);
    (void)smx_engine_post_key(eng, (uint8_t)note, 108u, pressed);
    ui->needs_full_redraw = true;
}

static void enc_home(smx_ui_t *ui, smx_engine_t *eng, uint16_t enc, int16_t d)
{
    static const smx_param_t map[3][4] = {
        { P_CUT, P_RESO, P_WARM, P_CONTOUR },
        { P_BRIGHT, P_GLIDE, P_FENV, P_DRIVE },
        { P_SUBLVL, P_PHAMT, P_FM, P_LEVEL }
    };
    if (enc < 4u) {
        smx_param_t id = map[ui->home_sub % 3u][enc];
        adj_param(eng, id, d);
        /* Live CV Curve recording when REC + PLAY + K1! */
        if (enc == 0u && eng->seq.rec && eng->seq.playing) {
            smx_pattern_t *pat = &eng->data.pat[eng->seq.cur_slot];
            if (pat->cv_dest == SMX_CV_OFF) pat->cv_dest = SMX_CV_CUTOFF;
            pat->steps[eng->seq.step % pat->length].cv = (uint8_t)eng->data.g.patch.v[P_CUT];
        }
    }
}

static void enc_osc(smx_ui_t *ui, smx_engine_t *eng, uint16_t enc, int16_t d)
{
    static const smx_param_t map[3][4] = {
        { P_O1W, P_O2W, P_OMIX, P_PHAMT },
        { P_PHMODE, P_O2SEMI, P_O2FINE, P_SUBLVL },
        { P_SUBW, P_SUBOCT, P_FM, P_RING }
    };
    if (enc < 4u) adj_param(eng, map[ui->osc_sub % 3u][enc], d);
}

static void enc_env(smx_ui_t *ui, smx_engine_t *eng, uint16_t enc, int16_t d)
{
    static const smx_param_t map[4][4] = {
        { P_AA, P_AD, P_AS, P_AR },
        { P_FA, P_FD, P_FS, P_FR },
        { P_MA, P_MD, P_MS, P_MR },
        { P_MDEST, P_MAMT, P_KBD, P_VEL }
    };
    if (enc < 4u) adj_param(eng, map[ui->env_tab % 4u][enc], d);
}

static void enc_lfo(smx_ui_t *ui, smx_engine_t *eng, uint16_t enc, int16_t d)
{
    static const smx_param_t map[2][4] = {
        { P_L1W, P_L1RATE, P_L1AMT, P_L1DEST },
        { P_L2W, P_L2RATE, P_L2AMT, P_L2DEST }
    };
    if (enc == 1u) {
        smx_param_t sp = ui->lfo_tab ? P_L2SYNC : P_L1SYNC;
        if (eng->data.g.patch.v[sp] > 0) {
            adj_param(eng, sp, d);
            return;
        }
    }
    if (enc < 4u) adj_param(eng, map[ui->lfo_tab & 1u][enc], d);
}

static void enc_matrix(smx_ui_t *ui, smx_engine_t *eng, uint16_t enc, int16_t d)
{
    smx_pattern_t *pat = &eng->data.pat[eng->seq.cur_slot];
    smx_step_t *st = &pat->steps[eng->seq.edit_step % pat->length];
    if (ui->mat_sub == 0u) {
        if (enc == 0u) { st->note = (uint8_t)smx_clampi((int)st->note + d, 16, 88); st->flags |= SMX_SF_ACTIVE; pat->used = 1u; }
        else if (enc == 1u) { st->gate = (uint8_t)smx_clampi((int)st->gate + d * 5, 10, 100); }
        else if (enc == 2u) { st->cv = (uint8_t)smx_clampi((int)st->cv + d * 4, 0, 127); }
        else if (enc == 3u) { pat->swing = (uint8_t)smx_clampi((int)pat->swing + d, 50, 75); }
    } else {
        if (enc == 0u) {
            static const uint8_t lens[4] = { 8u, 16u, 32u, 64u };
            int idx = (pat->length <= 8u) ? 0 : (pat->length <= 16u ? 1 : (pat->length <= 32u ? 2 : 3));
            idx = smx_clampi(idx + (d > 0 ? 1 : -1), 0, 3);
            if (lens[idx] > pat->length) {
                while (pat->length < lens[idx]) smx_pattern_double(pat);
            } else {
                pat->length = lens[idx];
            }
            if (eng->seq.edit_step >= pat->length) eng->seq.edit_step = 0u;
            ui->mat_page = (uint8_t)(eng->seq.edit_step / 16u);
        } else if (enc == 1u) {
            pat->res = (uint8_t)smx_clampi((int)pat->res + (d > 0 ? 1 : -1), 0, SMX_RES_COUNT - 1);
        } else if (enc == 2u) {
            pat->cv_dest = (uint8_t)smx_clampi((int)pat->cv_dest + (d > 0 ? 1 : -1), 0, SMX_CV_DESTS - 1);
        } else if (enc == 3u) {
            pat->cv_smooth = (d > 0) ? 1u : 0u;
        }
    }
    eng->dirty_gen++;
}

static void enc_stack(smx_ui_t *ui, smx_engine_t *eng, uint16_t enc, int16_t d)
{
    if (eng->data.g.stack_count == 0u) return;
    if (ui->stack_cursor >= eng->data.g.stack_count) ui->stack_cursor = (uint8_t)(eng->data.g.stack_count - 1u);
    smx_stack_entry_t *e = &eng->data.stack[ui->stack_cursor];
    if (enc == 0u) {
        ui->stack_cursor = (uint8_t)smx_clampi((int)ui->stack_cursor + (d > 0 ? 1 : -1), 0, (int)eng->data.g.stack_count - 1);
    } else if (enc == 1u) {
        e->slot = (uint8_t)((e->slot + SMX_SLOTS + (d > 0 ? 1 : -1)) % SMX_SLOTS);
    } else if (enc == 2u) {
        e->repeats = (uint8_t)smx_clampi((int)e->repeats + (d > 0 ? 1 : -1), 1, 16);
    } else if (enc == 3u) {
        e->transpose = (int8_t)smx_clampi((int)e->transpose + (d > 0 ? 1 : -1), -12, 12);
    }
    eng->dirty_gen++;
}

static void enc_arp(smx_engine_t *eng, uint16_t enc, int16_t d)
{
    smx_arp_cfg_t *a = &eng->data.g.arp;
    if (enc == 0u)      a->mode = (uint8_t)((a->mode + SMX_NUM_ARP_MODES + (d > 0 ? 1 : -1)) % SMX_NUM_ARP_MODES);
    else if (enc == 1u) a->octaves = (uint8_t)smx_clampi((int)a->octaves + (d > 0 ? 1 : -1), 1, 4);
    else if (enc == 2u) a->rate = (uint8_t)smx_clampi((int)a->rate + (d > 0 ? 1 : -1), 0, 5);
    else if (enc == 3u) a->gate = (uint8_t)smx_clampi((int)a->gate + d * 5, 10, 100);
    eng->dirty_gen++;
}

static void enc_fx(smx_ui_t *ui, smx_engine_t *eng, uint16_t enc, int16_t d)
{
    smx_fx_cfg_t *fx = &eng->data.g.fx;
    switch (ui->fx_tab & 3u) {
    case 0u: /* SCREAM */
        if (enc == 0u) fx->scr_algo  = (uint8_t)((fx->scr_algo + 4u + (d > 0 ? 1 : -1)) & 3u);
        if (enc == 1u) fx->scr_drive = (uint8_t)smx_clampi((int)fx->scr_drive + d * 3, 0, 127);
        if (enc == 2u) fx->scr_tone  = (uint8_t)smx_clampi((int)fx->scr_tone + d * 3, 0, 127);
        if (enc == 3u) fx->scr_mix   = (uint8_t)smx_clampi((int)fx->scr_mix + d * 3, 0, 127);
        break;
    case 1u: /* CF-101 CHORUS */
        if (enc == 0u) fx->cho_rate  = (uint8_t)smx_clampi((int)fx->cho_rate + d * 3, 0, 127);
        if (enc == 1u) fx->cho_depth = (uint8_t)smx_clampi((int)fx->cho_depth + d * 3, 0, 127);
        if (enc == 2u || enc == 3u) fx->cho_mix = (uint8_t)smx_clampi((int)fx->cho_mix + d * 3, 0, 127);
        break;
    case 2u: /* DDL-1 DELAY */
        if (enc == 0u) fx->dly_div = (uint8_t)smx_clampi((int)fx->dly_div + (d > 0 ? 1 : -1), 0, 5);
        if (enc == 1u) fx->dly_fb  = (uint8_t)smx_clampi((int)fx->dly_fb + d * 3, 0, 120);
        if (enc == 2u) fx->dly_pp  = (d > 0) ? 1u : 0u;
        if (enc == 3u) fx->dly_mix = (uint8_t)smx_clampi((int)fx->dly_mix + d * 3, 0, 127);
        break;
    default: /* RV-7 REVERB */
        if (enc == 0u) fx->rev_decay = (uint8_t)smx_clampi((int)fx->rev_decay + d * 3, 0, 127);
        if (enc == 1u) fx->rev_damp  = (uint8_t)smx_clampi((int)fx->rev_damp + d * 3, 0, 127);
        if (enc == 2u || enc == 3u) fx->rev_mix = (uint8_t)smx_clampi((int)fx->rev_mix + d * 3, 0, 127);
        break;
    }
    (void)smx_engine_post_sync(eng);
    eng->dirty_gen++;
}

static void enc_global(smx_engine_t *eng, uint16_t enc, int16_t d)
{
    if (enc == 0u)      eng->data.g.bpm = (uint8_t)smx_clampi((int)eng->data.g.bpm + d, 40, 220);
    else if (enc == 1u) eng->data.g.speaker_mode = (d > 0) ? 1u : 0u;
    else if (enc == 2u) eng->data.g.midi_ch = (uint8_t)smx_clampi((int)eng->data.g.midi_ch + (d > 0 ? 1 : -1), 0, 15);
    else if (enc == 3u) eng->data.g.sync = (d > 0) ? 1u : 0u;
    (void)smx_engine_post_sync(eng);
    eng->dirty_gen++;
}

void smx_ui_on_encoder(smx_ui_t *ui, smx_engine_t *eng, uint16_t enc_id, int16_t delta)
{
    if (!ui || !eng || delta == 0) return;
    if (ui->page == SMX_PAGE_SPLASH) { ui->page = SMX_PAGE_HOME; }

    /* Dedicated global hardware encoders */
    if (enc_id == SMX_ENC_PRESETS) {
        if (ui->page == SMX_PAGE_MATRIX || ui->page == SMX_PAGE_STACK) {
            uint8_t next = (uint8_t)((eng->seq.cur_slot + SMX_SLOTS + (delta > 0 ? 1 : -1)) % SMX_SLOTS);
            (void)smx_engine_post_select_slot(eng, next, !eng->seq.playing);
            char sb[4], msg[24]; fmt_slot(sb, next);
            snprintf(msg, sizeof(msg), "PATTERN %s%s", sb, eng->seq.playing ? " QUEUED" : "");
            smx_ui_toast(ui, msg);
        } else {
            uint8_t np = (uint8_t)((eng->data.g.preset + SMX_PRESETS + (delta > 0 ? 1 : -1)) % SMX_PRESETS);
            smx_engine_load_preset(eng, np);
        }
        ui->needs_full_redraw = true;
        return;
    }
    if (enc_id == SMX_ENC_ALGORITHM) {
        if (ui->page == SMX_PAGE_OSC) {
            adj_param(eng, P_F1TYPE, delta > 0 ? 1 : -1);
        } else {
            eng->data.g.bpm = (uint8_t)smx_clampi((int)eng->data.g.bpm + delta, 40, 220);
            (void)smx_engine_post_sync(eng);
            eng->dirty_gen++;
        }
        ui->needs_full_redraw = true;
        return;
    }
    if (enc_id == SMX_ENC_SELECT) {
        if (ui->page == SMX_PAGE_MATRIX) {
            uint8_t len = eng->data.pat[eng->seq.cur_slot].length;
            eng->seq.edit_step = (uint8_t)((eng->seq.edit_step + len + (delta > 0 ? 1 : -1)) % len);
            ui->mat_page = (uint8_t)(eng->seq.edit_step / 16u);
        } else if (ui->page == SMX_PAGE_STACK && eng->data.g.stack_count > 0u) {
            ui->stack_cursor = (uint8_t)smx_clampi((int)ui->stack_cursor + (delta > 0 ? 1 : -1), 0, (int)eng->data.g.stack_count - 1);
        } else if (ui->page == SMX_PAGE_HOME) {
            ui->home_sub = (uint8_t)((ui->home_sub + 3u + (delta > 0 ? 1 : -1)) % 3u);
        } else if (ui->page == SMX_PAGE_OSC) {
            ui->osc_sub = (uint8_t)((ui->osc_sub + 3u + (delta > 0 ? 1 : -1)) % 3u);
        } else if (ui->page == SMX_PAGE_ENV) {
            ui->env_tab = (uint8_t)((ui->env_tab + 4u + (delta > 0 ? 1 : -1)) % 4u);
        } else if (ui->page == SMX_PAGE_FX) {
            ui->fx_tab = (uint8_t)((ui->fx_tab + 4u + (delta > 0 ? 1 : -1)) % 4u);
        }
        ui->needs_full_redraw = true;
        return;
    }

    /* K1..K4 page-specific parameter knobs */
    switch (ui->page) {
    case SMX_PAGE_HOME:   enc_home(ui, eng, enc_id, delta); break;
    case SMX_PAGE_OSC:    enc_osc(ui, eng, enc_id, delta); break;
    case SMX_PAGE_ENV:    enc_env(ui, eng, enc_id, delta); break;
    case SMX_PAGE_LFO:    enc_lfo(ui, eng, enc_id, delta); break;
    case SMX_PAGE_MATRIX: enc_matrix(ui, eng, enc_id, delta); break;
    case SMX_PAGE_STACK:  enc_stack(ui, eng, enc_id, delta); break;
    case SMX_PAGE_ARP:    enc_arp(eng, enc_id, delta); break;
    case SMX_PAGE_FX:     enc_fx(ui, eng, enc_id, delta); break;
    case SMX_PAGE_GLOBAL: enc_global(eng, enc_id, delta); break;
    default: break;
    }
    ui->needs_full_redraw = true;
}

/* ==================== PAGE RENDERERS (PROPELLERHEAD REASON 240x240) ==================== */

static void render_splash(smx_ui_t *ui)
{
    smx_gfx_t *g = &ui->gfx;
    smx_gfx_draw_rack_frame(g, R_SUB_DARK, false, "PROJETO PRIMATA AUDIOTECH", "FM-1", R_LCD_AMB);

    /* Top SubTractor metallic badge */
    smx_gfx_draw_panel(g, 16u, 28u, 208u, 58u, R_SUB_BG, true);
    smx_gfx_draw_text(g, 42u, 38u, "SUBMATRIX", R_WHITE, R_TRANSP, 3u);
    smx_gfx_draw_text(g, 34u, 68u, "HEAVY MONO BASS SYNTH", R_LCD_GRN, R_TRANSP, 1u);

    /* Bottom Matrix chassis block */
    smx_gfx_draw_panel(g, 16u, 152u, 208u, 66u, R_MAT_BG, true);
    smx_gfx_fill_rect(g, 18u, 154u, 4u, 62u, R_MAT_WOOD);
    smx_gfx_fill_rect(g, 218u, 154u, 4u, 62u, R_MAT_WOOD);
    smx_gfx_draw_text(g, 30u, 160u, "MATRIX PATTERN SEQ + ARP", R_LCD_AMB, R_TRANSP, 1u);

    /* Animated Matrix red LED chase on splash */
    uint32_t lit = (ui->splash_ms / 75u) & 15u;
    for (uint32_t i = 0u; i < 16u; ++i) {
        uint16_t lx = (uint16_t)(28u + i * 11u);
        smx_gfx_fill_rect(g, lx, 178u, 8u, 8u, (i == lit) ? R_LED_GLOW : ((i % 4u == 0u) ? R_LED_RED : R_LED_OFF));
    }
    smx_gfx_draw_text(g, 36u, 198u, "SUBTRACTOR -> MATRIX RACK", R_RACK_EAR, R_TRANSP, 1u);

    /* Animated Reason CV (Red) & Gate (Yellow) Catenary Patch Cables! */
    int sway = (int)((ui->splash_ms / 40u) % 8u) - 4;
    smx_gfx_draw_cable(g, 62, 156, 76, 82, 26 + sway, R_LED_RED, R_LED_GLOW);
    smx_gfx_draw_cable(g, 176, 156, 164, 82, 32 - sway, R_SCREAM_YEL, R_WHITE);
    smx_gfx_draw_text(g, 92u, 114u, "CV / GATE", R_LCD_AMB, R_SUB_DARK, 1u);
}

static void draw_status_footer(smx_ui_t *ui, const smx_engine_t *eng, uint16_t bg)
{
    smx_gfx_t *g = &ui->gfx;
    char sbuf[4], line[40];
    fmt_slot(sbuf, eng->seq.cur_slot);
    if (ui->toast_ms > 0u) {
        smx_gfx_fill_rect(g, 10u, 222u, 220u, 14u, R_LCD_AMB);
        smx_gfx_draw_text(g, 14u, 226u, ui->toast, R_BLACK, R_TRANSP, 1u);
        return;
    }
    smx_gfx_fill_rect(g, 10u, 222u, 220u, 14u, R_SUB_DEEP);
    const char *trn = eng->seq.rec ? "REC" : (eng->seq.playing ? "PLAY" : "STOP");
    uint16_t tc = eng->seq.rec ? R_LED_RED : (eng->seq.playing ? R_LED_GRN : R_RACK_EAR);
    smx_gfx_draw_text(g, 14u, 226u, trn, tc, R_TRANSP, 1u);

    snprintf(line, sizeof(line), "PAT:%s %02u/%02u  %s  %s",
             sbuf, (unsigned)(eng->seq.step + 1u), (unsigned)eng->data.pat[eng->seq.cur_slot].length,
             eng->data.g.arp.on ? "ARP" : "---",
             eng->data.g.stack_mode ? "STK" : "---");
    smx_gfx_draw_text(g, 46u, 226u, line, R_LCD_GRN, R_TRANSP, 1u);
    (void)bg;
}

static void render_home(smx_ui_t *ui, const smx_engine_t *eng)
{
    smx_gfx_t *g = &ui->gfx;
    const smx_patch_t *p = &eng->data.g.patch;
    char hdr[16], line[36];
    snprintf(hdr, sizeof(hdr), "PG %u/3", (unsigned)(ui->home_sub + 1u));
    smx_gfx_draw_rack_frame(g, R_SUB_BG, false, "SUBTRACTOR BASS", hdr, R_LCD_GRN);

    /* Backlit Patch LCD */
    smx_gfx_draw_lcd(g, 10u, 22u, 220u, 36u, R_LCD_BG);
    snprintf(line, sizeof(line), "%c%u %s", (char)('A' + eng->data.g.preset / 8u),
             (unsigned)(eng->data.g.preset % 8u + 1u), p->name);
    smx_gfx_draw_text(g, 16u, 27u, line, R_LCD_GRN, R_TRANSP, 1u);

    snprintf(line, sizeof(line), "BPM:%3u  OCT:%+d  %s  %s",
             (unsigned)eng->data.g.bpm, (int)eng->data.g.oct,
             k_f1_names[(uint8_t)p->v[P_F1TYPE] % 5u],
             eng->data.g.speaker_mode ? "LINE" : "SPK");
    smx_gfx_draw_text(g, 16u, 44u, line, R_LCD_AMB, R_TRANSP, 1u);

    /* Live Bass Oscilloscope + Speaker-Safe Output VU */
    smx_gfx_draw_lcd(g, 10u, 62u, 220u, 44u, 0x0841u);
    smx_gfx_fill_rect(g, 12u, 84u, 196u, 1u, R_LCD_DIM); /* zero line */
    uint32_t r0 = eng->synth.scope_w;
    int prev_y = 84;
    for (uint32_t x = 0u; x < 192u; x += 2u) {
        uint32_t idx = (r0 + (x * SMX_SCOPE_LEN) / 192u) % SMX_SCOPE_LEN;
        int y = 84 - ((int)eng->synth.scope[idx] * 17) / 127;
        if (y < 65) y = 65;
        if (y > 103) y = 103;
        if (x > 0u) smx_gfx_draw_line(g, (int)(13u + x - 2u), prev_y, (int)(13u + x), y, R_LCD_GRN);
        prev_y = y;
    }
    /* Right-edge VU bar inside scope box */
    int vu_h = (int)(smx_maxf(eng->fx.peak_l, eng->fx.peak_r) * 36.0f);
    if (vu_h > 36) vu_h = 36;
    smx_gfx_fill_rect(g, 214u, 66u, 10u, 36u, R_SUB_DEEP);
    if (vu_h > 0) {
        uint16_t vc = (vu_h > 32) ? R_LED_RED : ((vu_h > 25) ? R_LCD_AMB : R_LED_GRN);
        smx_gfx_fill_rect(g, 214u, (uint16_t)(102 - vu_h), 10u, (uint16_t)vu_h, vc);
    }

    /* 4 Big SubTractor Rotary Knobs */
    smx_gfx_draw_panel(g, 10u, 110u, 220u, 108u, R_SUB_DARK, true);
    static const smx_param_t map[3][4] = {
        { P_CUT, P_RESO, P_WARM, P_CONTOUR },
        { P_BRIGHT, P_GLIDE, P_FENV, P_DRIVE },
        { P_SUBLVL, P_PHAMT, P_FM, P_LEVEL }
    };
    static const uint16_t cols[4] = { R_LCD_GRN, R_LCD_AMB, R_LED_GLOW, R_CHO_CYN };
    const smx_param_t *row = map[ui->home_sub % 3u];
    for (int k = 0; k < 4; ++k) {
        char vb[12];
        fmt_param_val(p, row[k], vb, sizeof(vb));
        int cx = 39 + k * 54;
        smx_gfx_draw_knob(g, cx, 152, 18, param_pct(p, row[k]), cols[k], smx_param_desc[row[k]].name, vb, R_SUB_DARK);
    }
    smx_gfx_draw_text(g, 16u, 115u, "K1..K4: TWEAK   EDIT: NEXT BANK", R_SUB_HI, R_TRANSP, 1u);

    draw_status_footer(ui, eng, R_SUB_BG);
}

static void render_osc(smx_ui_t *ui, const smx_engine_t *eng)
{
    smx_gfx_t *g = &ui->gfx;
    const smx_patch_t *p = &eng->data.g.patch;
    char hdr[16], info[40];
    snprintf(hdr, sizeof(hdr), "OSC %u/3", (unsigned)(ui->osc_sub + 1u));
    smx_gfx_draw_rack_frame(g, R_SUB_BG, false, "OSC + PHASE MOD", hdr, R_CHO_CYN);

    /* Real-time Waveform + Phase Offset Preview */
    smx_gfx_draw_lcd(g, 10u, 22u, 220u, 72u, R_LCD_BG);
    smx_gfx_fill_rect(g, 12u, 58u, 216u, 1u, R_LCD_DIM);
    const int16_t *t1 = smx_wt_table((uint8_t)p->v[P_O1W], 110.0f, 44118.0f);
    uint8_t phm = (uint8_t)p->v[P_PHMODE];
    float phs = (float)p->v[P_PHAMT] * (0.5f / 127.0f);
    int py = 58;
    for (uint32_t x = 0u; x < 212u; x += 2u) {
        float ph = (float)x * (1.0f / 212.0f);
        float s = smx_wt_read(t1, ph);
        if (phm != PH_OFF) {
            float pb = ph + phs; if (pb >= 1.0f) pb -= 1.0f;
            float b = smx_wt_read(t1, pb);
            s = (phm == PH_SUB) ? (s - b) * 0.65f : s * b * 1.4f;
        }
        int y = 58 - (int)(smx_clampf(s, -1.0f, 1.0f) * 26.0f);
        if (x > 0u) smx_gfx_draw_line(g, (int)(14u + x - 2u), py, (int)(14u + x), y, R_LCD_GRN);
        py = y;
    }
    snprintf(info, sizeof(info), "O1:%-7s O2:%-7s PH:%s",
             smx_wave_names[(uint8_t)p->v[P_O1W] % SMX_NUM_WAVES],
             smx_wave_names[(uint8_t)p->v[P_O2W] % SMX_NUM_WAVES],
             k_ph_names[phm % 3u]);
    smx_gfx_draw_text(g, 14u, 25u, info, R_LCD_AMB, R_TRANSP, 1u);

    /* 4 Knobs */
    smx_gfx_draw_panel(g, 10u, 98u, 220u, 120u, R_SUB_DARK, true);
    static const smx_param_t map[3][4] = {
        { P_O1W, P_O2W, P_OMIX, P_PHAMT },
        { P_PHMODE, P_O2SEMI, P_O2FINE, P_SUBLVL },
        { P_SUBW, P_SUBOCT, P_FM, P_RING }
    };
    const smx_param_t *row = map[ui->osc_sub % 3u];
    for (int k = 0; k < 4; ++k) {
        char vb[12];
        fmt_param_val(p, row[k], vb, sizeof(vb));
        smx_gfx_draw_knob(g, 39 + k * 54, 152, 18, param_pct(p, row[k]), R_CHO_CYN, smx_param_desc[row[k]].name, vb, R_SUB_DARK);
    }
    snprintf(info, sizeof(info), "ALG ENC: FLT1=%s   SEL: PAGE", k_f1_names[(uint8_t)p->v[P_F1TYPE] % 5u]);
    smx_gfx_draw_text(g, 16u, 106u, info, R_SUB_HI, R_TRANSP, 1u);
    draw_status_footer(ui, eng, R_SUB_BG);
}

static void render_env(smx_ui_t *ui, const smx_engine_t *eng)
{
    smx_gfx_t *g = &ui->gfx;
    const smx_patch_t *p = &eng->data.g.patch;
    static const char *const tabs[4] = { "AMP", "FLT", "MOD", "RTE" };
    smx_gfx_draw_rack_frame(g, R_SUB_BG, false, "ENVELOPE BANK", tabs[ui->env_tab % 4u], R_LCD_AMB);

    /* Tab strip */
    for (uint8_t t = 0u; t < 4u; ++t) {
        uint16_t tx = (uint16_t)(10u + t * 55u);
        bool sel = (t == ui->env_tab);
        smx_gfx_draw_panel(g, tx, 22u, 52u, 16u, sel ? R_LCD_AMB : R_SUB_DARK, !sel);
        smx_gfx_draw_text(g, (uint16_t)(tx + 14u), 26u, tabs[t], sel ? R_BLACK : R_WHITE, R_TRANSP, 1u);
    }

    if (ui->env_tab < 3u) {
        static const smx_param_t map[3][4] = {
            { P_AA, P_AD, P_AS, P_AR },
            { P_FA, P_FD, P_FS, P_FR },
            { P_MA, P_MD, P_MS, P_MR }
        };
        const smx_param_t *row = map[ui->env_tab];
        /* ADSR Curve Preview LCD */
        smx_gfx_draw_lcd(g, 10u, 42u, 220u, 44u, R_LCD_BG);
        int xa = 18 + (param_pct(p, row[0]) * 45) / 100;
        int xd = xa + 12 + (param_pct(p, row[1]) * 52) / 100;
        int ys = 82 - (param_pct(p, row[2]) * 34) / 100;
        int xs = xd + 34;
        int xr = xs + 10 + (param_pct(p, row[3]) * 50) / 100;
        if (xr > 224) xr = 224;
        smx_gfx_draw_line(g, 16, 82, xa, 48, R_LCD_GRN);
        smx_gfx_draw_line(g, xa, 48, xd, ys, R_LCD_GRN);
        smx_gfx_draw_line(g, xd, ys, xs, ys, R_LCD_AMB);
        smx_gfx_draw_line(g, xs, ys, xr, 82, R_LED_GLOW);

        /* 4 Authentic SubTractor Vertical ADSR Sliders */
        smx_gfx_draw_panel(g, 10u, 90u, 220u, 128u, R_SUB_DARK, true);
        static const char *const lbl[4] = { "ATK", "DEC", "SUS", "REL" };
        for (int k = 0; k < 4; ++k) {
            char vb[10]; fmt_param_val(p, row[k], vb, sizeof(vb));
            smx_gfx_draw_vslider(g, (uint16_t)(16 + k * 54), 96u, 46u, 92u,
                                 param_pct(p, row[k]), R_LCD_GRN, lbl[k], vb, R_SUB_DARK);
        }
    } else {
        /* Mod routing subpage */
        smx_gfx_draw_panel(g, 10u, 46u, 220u, 172u, R_SUB_DARK, true);
        static const smx_param_t row[4] = { P_MDEST, P_MAMT, P_KBD, P_VEL };
        for (int k = 0; k < 4; ++k) {
            char vb[12]; fmt_param_val(p, row[k], vb, sizeof(vb));
            smx_gfx_draw_knob(g, 39 + k * 54, 132, 18, param_pct(p, row[k]), R_LCD_AMB, smx_param_desc[row[k]].name, vb, R_SUB_DARK);
        }
        smx_gfx_draw_text(g, 18u, 56u, "MOD ENV ROUTING & KEYBOARD", R_LCD_GRN, R_TRANSP, 1u);
    }
    draw_status_footer(ui, eng, R_SUB_BG);
}

static void render_lfo(smx_ui_t *ui, const smx_engine_t *eng)
{
    smx_gfx_t *g = &ui->gfx;
    const smx_patch_t *p = &eng->data.g.patch;
    bool b2 = (ui->lfo_tab & 1u) != 0u;
    smx_gfx_draw_rack_frame(g, R_SUB_BG, false, "DUAL LFO RACK", b2 ? "LFO 2" : "LFO 1", R_LCD_GRN);

    smx_param_t pw = b2 ? P_L2W : P_L1W;
    smx_param_t pr = b2 ? P_L2RATE : P_L1RATE;
    smx_param_t ps = b2 ? P_L2SYNC : P_L1SYNC;
    smx_param_t pa = b2 ? P_L2AMT : P_L1AMT;
    smx_param_t pd = b2 ? P_L2DEST : P_L1DEST;
    const smx_lfo_t *lfo = b2 ? &eng->synth.l2 : &eng->synth.l1;

    /* Live LFO Waveform LCD + Animated Phase Dot */
    smx_gfx_draw_lcd(g, 10u, 24u, 220u, 72u, R_LCD_BG);
    smx_gfx_fill_rect(g, 12u, 60u, 216u, 1u, R_LCD_DIM);
    uint8_t w = (uint8_t)p->v[pw] % 8u;
    int py = 60;
    for (int x = 0; x < 212; x += 2) {
        float ph = (float)x * (1.0f / 212.0f);
        float v = 0.0f;
        switch (w) {
        case LW_TRI:   v = (ph < 0.5f) ? (4.0f * ph - 1.0f) : (3.0f - 4.0f * ph); break;
        case LW_SAWDN: v = 1.0f - 2.0f * ph; break;
        case LW_SAWUP: v = 2.0f * ph - 1.0f; break;
        case LW_SQR:   v = (ph < 0.5f) ? 1.0f : -1.0f; break;
        case LW_SINE:  v = smx_sin_tab[(uint32_t)(ph * 256.0f) & 255u]; break;
        case LW_PULSE: v = (ph < 0.25f) ? 1.0f : -1.0f; break;
        default:       v = (((x / 24) & 1) ? 0.7f : -0.6f); break;
        }
        int y = 60 - (int)(v * 24.0f);
        if (x > 0) smx_gfx_draw_line(g, 14 + x - 2, py, 14 + x, y, R_LCD_GRN);
        py = y;
    }
    /* Animated phase ball */
    int bx = 14 + (int)(lfo->ph * 210.0f);
    int by = 60 - (int)(lfo->val * 24.0f);
    smx_gfx_draw_led(g, bx, by, 3, true, R_LCD_AMB, R_LED_OFF);

    char info[40];
    snprintf(info, sizeof(info), "SYNC: %-4s  EDIT: TOGGLE SYNC", k_lsync_names[(uint8_t)p->v[ps] % 12u]);
    smx_gfx_draw_text(g, 14u, 27u, info, R_LCD_AMB, R_TRANSP, 1u);

    /* 4 Knobs */
    smx_gfx_draw_panel(g, 10u, 100u, 220u, 118u, R_SUB_DARK, true);
    smx_param_t kmap[4] = { pw, (p->v[ps] > 0) ? ps : pr, pa, pd };
    for (int k = 0; k < 4; ++k) {
        char vb[12]; fmt_param_val(p, kmap[k], vb, sizeof(vb));
        smx_gfx_draw_knob(g, 39 + k * 54, 152, 18, param_pct(p, kmap[k]), R_LCD_GRN, smx_param_desc[kmap[k]].name, vb, R_SUB_DARK);
    }
    smx_gfx_draw_text(g, 16u, 106u, "TAP LFO: SWITCH LFO1 / LFO2", R_SUB_HI, R_TRANSP, 1u);
    draw_status_footer(ui, eng, R_SUB_BG);
}

static void render_matrix(smx_ui_t *ui, const smx_engine_t *eng)
{
    smx_gfx_t *g = &ui->gfx;
    const smx_pattern_t *pat = &eng->data.pat[eng->seq.cur_slot];
    char sbuf[4], hdr[24], line[44];
    fmt_slot(sbuf, eng->seq.cur_slot);
    uint8_t pages = (uint8_t)((pat->length + 15u) / 16u);
    uint8_t pg = ui->mat_page % (pages ? pages : 1u);
    snprintf(hdr, sizeof(hdr), "%s P%u/%u", sbuf, (unsigned)(pg + 1u), (unsigned)pages);
    smx_gfx_draw_rack_frame(g, R_MAT_BG, true, "MATRIX SEQUENCER", hdr, R_LED_RED);

    /* Top Info Strip */
    uint8_t es = (uint8_t)(eng->seq.edit_step % pat->length);
    const smx_step_t *est = &pat->steps[es];
    char nb[8]; fmt_note(nb, est->note);
    snprintf(line, sizeof(line), "S%02u:%-3s G%02u CV%03u %c%c%c",
             (unsigned)(es + 1u), (est->flags & SMX_SF_ACTIVE) ? nb : "---",
             (unsigned)est->gate, (unsigned)est->cv,
             (est->flags & SMX_SF_ACCENT) ? 'A' : '.',
             (est->flags & SMX_SF_SLIDE)  ? 'S' : '.',
             (est->flags & SMX_SF_TIE)    ? 'T' : '.');
    smx_gfx_draw_lcd(g, 10u, 22u, 220u, 16u, 0x1800u);
    smx_gfx_draw_text(g, 14u, 26u, line, R_LED_GLOW, R_TRANSP, 1u);

    /* Upper Matrix Red-LED Piano Roll Grid (16 visible steps x 10 note rows) */
    smx_gfx_draw_panel(g, 10u, 41u, 220u, 88u, 0x0841u, false);
    uint8_t base = (uint8_t)(pg * 16u);
    for (uint8_t c = 0u; c < 16u; ++c) {
        uint8_t idx = (uint8_t)(base + c);
        if (idx >= pat->length) break;
        const smx_step_t *st = &pat->steps[idx];
        uint16_t sx = (uint16_t)(16u + c * 13u);
        bool is_play = eng->seq.playing && (eng->seq.step == idx);
        bool is_edit = (es == idx);

        /* Beat column divider */
        if ((c & 3u) == 0u) smx_gfx_fill_rect(g, (uint16_t)(sx - 1u), 43u, 1u, 84u, 0x2084u);
        if (is_play) smx_gfx_fill_rect(g, sx, 43u, 11u, 84u, 0x2800u);

        /* Pitch row (0..9) */
        int row = 9 - smx_clampi(((int)st->note - 24) / 4, 0, 9);
        for (int r = 0; r < 10; ++r) {
            uint16_t sy = (uint16_t)(45u + r * 8u);
            uint16_t col = R_LED_OFF;
            if ((st->flags & SMX_SF_ACTIVE) && r == row) {
                if (st->flags & SMX_SF_ACCENT)     col = R_LCD_AMB;
                else if (st->flags & SMX_SF_SLIDE) col = R_LED_GLOW;
                else if (st->flags & SMX_SF_TIE)   col = R_CHO_CYN;
                else                               col = R_LED_RED;
            }
            smx_gfx_fill_rect(g, sx, sy, 10u, 6u, col);
        }
        /* Edit cursor outline */
        if (is_edit) smx_gfx_draw_rect(g, (uint16_t)(sx - 1u), 43u, 12u, 84u, R_WHITE);
    }

    /* Lower Matrix Red CV / Gate Vertical Bars (Classic Reason Matrix Curve Section!) */
    smx_gfx_draw_panel(g, 10u, 133u, 220u, 62u, 0x0841u, false);
    for (uint8_t c = 0u; c < 16u; ++c) {
        uint8_t idx = (uint8_t)(base + c);
        if (idx >= pat->length) break;
        const smx_step_t *st = &pat->steps[idx];
        uint16_t sx = (uint16_t)(16u + c * 13u);
        uint16_t bh = (uint16_t)(((uint32_t)st->cv * 46u) / 127u);
        if (bh < 2u) bh = 2u;
        uint16_t bc = (eng->seq.playing && eng->seq.step == idx) ? R_LCD_AMB : R_LED_RED;
        smx_gfx_fill_rect(g, sx, (uint16_t)(191u - bh), 10u, bh, bc);
        /* Step number LED indicator at bottom */
        smx_gfx_fill_rect(g, sx, 192u, 10u, 2u, (es == idx) ? R_WHITE : R_LED_OFF);
    }
    snprintf(line, sizeof(line), "CV:%-5s %s  LEN:%2u %s SW:%2u%%",
             k_cv_names[pat->cv_dest % SMX_CV_DESTS], pat->cv_smooth ? "SM" : "ST",
             (unsigned)pat->length, k_res_names[pat->res & 3u], (unsigned)pat->swing);
    smx_gfx_draw_text(g, 14u, 136u, line, R_LCD_AMB, R_TRANSP, 1u);

    /* K1..K4 Hint Bar */
    smx_gfx_fill_rect(g, 10u, 198u, 220u, 20u, R_MAT_PANEL);
    if (ui->mat_sub == 0u) {
        smx_gfx_draw_text(g, 14u, 204u, "K1:NOTE K2:GATE K3:CV K4:SWG", R_WHITE, R_TRANSP, 1u);
    } else {
        smx_gfx_draw_text(g, 14u, 204u, "K1:LEN  K2:RES  K3:CV K4:SMTH", R_LCD_AMB, R_TRANSP, 1u);
    }
    draw_status_footer(ui, eng, R_MAT_BG);
}

static void render_stack(smx_ui_t *ui, const smx_engine_t *eng)
{
    smx_gfx_t *g = &ui->gfx;
    const smx_global_t *gl = &eng->data.g;
    smx_gfx_draw_rack_frame(g, R_MAT_BG, true, "BANK & STACK", k_stk_names[gl->stack_mode % 3u],
                            gl->stack_mode ? R_LCD_AMB : R_RACK_EAR);

    /* 32-Slot Pattern Bank Grid (A1..D8 = 4 rows x 8 cols) */
    smx_gfx_draw_panel(g, 10u, 22u, 220u, 62u, 0x0841u, false);
    for (uint8_t r = 0u; r < 4u; ++r) {
        char rl[2] = { (char)('A' + r), '\0' };
        smx_gfx_draw_text(g, 14u, (uint16_t)(28u + r * 14u), rl, R_LCD_AMB, R_TRANSP, 1u);
        for (uint8_t c = 0u; c < 8u; ++c) {
            uint8_t slot = (uint8_t)(r * 8u + c);
            uint16_t bx = (uint16_t)(26u + c * 25u);
            uint16_t by = (uint16_t)(26u + r * 14u);
            bool cur = (eng->seq.cur_slot == slot);
            bool pnd = (eng->seq.pending_slot == slot);
            bool used = eng->data.pat[slot].used != 0u;
            uint16_t fill = cur ? R_LED_RED : (pnd ? R_LCD_AMB : (used ? R_MAT_PANEL : R_SUB_DEEP));
            smx_gfx_fill_rect(g, bx, by, 22u, 11u, fill);
            if (cur || pnd) smx_gfx_draw_rect(g, bx, by, 22u, 11u, R_WHITE);
            char sb[4]; fmt_slot(sb, slot);
            smx_gfx_draw_text(g, (uint16_t)(bx + 5u), (uint16_t)(by + 2u), sb, cur ? R_WHITE : (used ? R_LCD_GRN : R_RACK_SHAD), R_TRANSP, 1u);
        }
    }

    /* Pattern Stack Queue List (6 visible rows around stack_cursor) */
    smx_gfx_draw_panel(g, 10u, 88u, 220u, 112u, R_MAT_PANEL, false);
    char hdr[40];
    snprintf(hdr, sizeof(hdr), "STACK QUEUE (%u/32)  GLO:MODE", (unsigned)gl->stack_count);
    smx_gfx_draw_text(g, 14u, 92u, hdr, R_LCD_AMB, R_TRANSP, 1u);

    uint8_t start = (ui->stack_cursor >= 5u) ? (uint8_t)(ui->stack_cursor - 5u) : 0u;
    for (uint8_t i = 0u; i < 6u; ++i) {
        uint8_t idx = (uint8_t)(start + i);
        if (idx >= gl->stack_count) break;
        const smx_stack_entry_t *e = &eng->data.stack[idx];
        uint16_t ry = (uint16_t)(106u + i * 15u);
        bool is_sel = (idx == ui->stack_cursor);
        bool is_run = (gl->stack_mode != SMX_STACK_OFF && eng->seq.playing && eng->seq.stack_idx == idx);
        uint16_t rbg = is_run ? 0x6000u : (is_sel ? R_SUB_BG : 0x0841u);
        smx_gfx_fill_rect(g, 14u, ry, 212u, 13u, rbg);
        if (is_run) smx_gfx_draw_rect(g, 14u, ry, 212u, 13u, R_LCD_AMB);
        char sb[4], row[40]; fmt_slot(sb, e->slot);
        snprintf(row, sizeof(row), "#%02u  %s  X%-2u  TR:%+3d  %s",
                 (unsigned)(idx + 1u), sb, (unsigned)e->repeats, (int)e->transpose,
                 is_run ? "<<<" : "");
        smx_gfx_draw_text(g, 18u, (uint16_t)(ry + 3u), row, is_run ? R_LCD_AMB : R_WHITE, R_TRANSP, 1u);
    }

    smx_gfx_fill_rect(g, 10u, 203u, 220u, 16u, R_SUB_DARK);
    smx_gfx_draw_text(g, 14u, 207u, "SEL:+ADD EDIT:-DEL K2:PAT K3:X", R_LCD_GRN, R_TRANSP, 1u);
    draw_status_footer(ui, eng, R_MAT_BG);
}

static void render_arp(smx_ui_t *ui, const smx_engine_t *eng)
{
    smx_gfx_t *g = &ui->gfx;
    const smx_arp_cfg_t *a = &eng->data.g.arp;
    smx_gfx_draw_rack_frame(g, R_SUB_BG, false, "RPG-8 ARPEGGIATOR", a->on ? "ON" : "OFF",
                            a->on ? R_LED_GRN : R_RACK_SHAD);

    /* Visual Keyboard Strip showing held/latched & active arp note */
    smx_gfx_draw_lcd(g, 10u, 24u, 220u, 64u, R_LCD_BG);
    char info[40];
    snprintf(info, sizeof(info), "LATCH:%-3s  HELD:%u  SAVE:CAPTURE",
             a->latch ? "ON" : "OFF", (unsigned)eng->arp.n);
    smx_gfx_draw_text(g, 14u, 28u, info, R_LCD_AMB, R_TRANSP, 1u);

    for (uint8_t k = 0u; k < 24u; ++k) {
        uint16_t kx = (uint16_t)(16u + k * 9u);
        uint8_t midi = (uint8_t)(29u + k + eng->data.g.oct * 12);
        bool held = false;
        for (uint8_t j = 0u; j < eng->arp.n; ++j) if (eng->arp.notes[j] == midi) held = true;
        bool cur = eng->arp.running && eng->arp.gate_open && (eng->arp.cur_note == midi);
        uint16_t kc = cur ? R_LCD_AMB : (held ? R_LED_RED : R_SUB_HI);
        smx_gfx_fill_rect(g, kx, 44u, 7u, 38u, kc);
    }

    /* 4 RPG-8 Knobs */
    smx_gfx_draw_panel(g, 10u, 94u, 220u, 124u, R_SUB_DARK, true);
    char v1[12], v2[12], v3[12], v4[12];
    snprintf(v1, sizeof(v1), "%s", k_arp_names[a->mode % SMX_NUM_ARP_MODES]);
    snprintf(v2, sizeof(v2), "%u OCT", (unsigned)a->octaves);
    snprintf(v3, sizeof(v3), "%s", k_arate_names[a->rate % 6u]);
    snprintf(v4, sizeof(v4), "%u%%", (unsigned)a->gate);

    smx_gfx_draw_knob(g, 39,  150, 18, (uint8_t)((a->mode * 100u) / 8u), R_LCD_GRN, "MODE", v1, R_SUB_DARK);
    smx_gfx_draw_knob(g, 93,  150, 18, (uint8_t)(((a->octaves - 1u) * 100u) / 3u), R_LCD_AMB, "RANGE", v2, R_SUB_DARK);
    smx_gfx_draw_knob(g, 147, 150, 18, (uint8_t)((a->rate * 100u) / 5u), R_CHO_CYN, "RATE", v3, R_SUB_DARK);
    smx_gfx_draw_knob(g, 201, 150, 18, a->gate, R_LED_GLOW, "GATE", v4, R_SUB_DARK);

    smx_gfx_draw_text(g, 16u, 100u, "HOLD ARP: LATCH   TAP ARP: ON/OFF", R_SUB_HI, R_TRANSP, 1u);
    draw_status_footer(ui, eng, R_SUB_BG);
}

static void render_fx(smx_ui_t *ui, const smx_engine_t *eng)
{
    smx_gfx_t *g = &ui->gfx;
    const smx_fx_cfg_t *fx = &eng->data.g.fx;
    static const char *const names[4] = { "SCREAM", "CF-101", "DDL-1", "RV-7" };
    static const uint16_t cols[4] = { R_SCREAM_YEL, R_CHO_CYN, R_DLY_BLU, R_REV_GRY };
    uint8_t tab = ui->fx_tab & 3u;

    smx_gfx_draw_rack_frame(g, R_SUB_DARK, false, "REASON FX RACK", names[tab], cols[tab]);

    /* 4 Stacked Half-Rack Module Strips with Active Bypass LEDs */
    bool active[4] = { fx->scr_mix > 0u, fx->cho_mix > 0u, fx->dly_mix > 0u, fx->rev_mix > 0u };
    for (uint8_t i = 0u; i < 4u; ++i) {
        uint16_t y = (uint16_t)(22u + i * 19u);
        bool sel = (i == tab);
        smx_gfx_draw_panel(g, 10u, y, 220u, 17u, sel ? cols[i] : R_MAT_PANEL, sel);
        smx_gfx_draw_led(g, 20, (int)(y + 8u), 3, active[i], R_LED_GRN, R_LED_GRNOFF);
        char lbl[36];
        if (i == 0u)      snprintf(lbl, sizeof(lbl), "SCREAM SAT  %-5s MIX:%3u", k_scr_names[fx->scr_algo & 3u], (unsigned)fx->scr_mix);
        else if (i == 1u) snprintf(lbl, sizeof(lbl), "CF-101 CHO  HPF140 MIX:%3u", (unsigned)fx->cho_mix);
        else if (i == 2u) snprintf(lbl, sizeof(lbl), "DDL-1  DLY  %-4s  MIX:%3u", k_ddiv_names[fx->dly_div % 6u], (unsigned)fx->dly_mix);
        else              snprintf(lbl, sizeof(lbl), "RV-7   REV  HPF220 MIX:%3u", (unsigned)fx->rev_mix);
        smx_gfx_draw_text(g, 30u, (uint16_t)(y + 5u), lbl, sel ? R_BLACK : R_WHITE, R_TRANSP, 1u);
    }

    /* 4 Knobs for Selected Half-Rack FX */
    smx_gfx_draw_panel(g, 10u, 102u, 220u, 116u, R_MAT_BG, true);
    char v[4][12];
    const char *l[4];
    uint8_t pct[4];
    if (tab == 0u) {
        l[0] = "ALGO"; l[1] = "DRIVE"; l[2] = "TONE"; l[3] = "MIX";
        snprintf(v[0], 12, "%s", k_scr_names[fx->scr_algo & 3u]);
        snprintf(v[1], 12, "%u", (unsigned)fx->scr_drive);
        snprintf(v[2], 12, "%u", (unsigned)fx->scr_tone);
        snprintf(v[3], 12, "%u", (unsigned)fx->scr_mix);
        pct[0] = (uint8_t)((fx->scr_algo * 100u) / 3u);
        pct[1] = (uint8_t)((fx->scr_drive * 100u) / 127u);
        pct[2] = (uint8_t)((fx->scr_tone * 100u) / 127u);
        pct[3] = (uint8_t)((fx->scr_mix * 100u) / 127u);
    } else if (tab == 1u) {
        l[0] = "RATE"; l[1] = "DEPTH"; l[2] = "HPF"; l[3] = "MIX";
        snprintf(v[0], 12, "%u", (unsigned)fx->cho_rate);
        snprintf(v[1], 12, "%u", (unsigned)fx->cho_depth);
        snprintf(v[2], 12, "140HZ");
        snprintf(v[3], 12, "%u", (unsigned)fx->cho_mix);
        pct[0] = (uint8_t)((fx->cho_rate * 100u) / 127u);
        pct[1] = (uint8_t)((fx->cho_depth * 100u) / 127u);
        pct[2] = 100u;
        pct[3] = (uint8_t)((fx->cho_mix * 100u) / 127u);
    } else if (tab == 2u) {
        l[0] = "TIME"; l[1] = "FDBK"; l[2] = "PINGP"; l[3] = "MIX";
        snprintf(v[0], 12, "%s", k_ddiv_names[fx->dly_div % 6u]);
        snprintf(v[1], 12, "%u", (unsigned)fx->dly_fb);
        snprintf(v[2], 12, "%s", fx->dly_pp ? "ON" : "MONO");
        snprintf(v[3], 12, "%u", (unsigned)fx->dly_mix);
        pct[0] = (uint8_t)((fx->dly_div * 100u) / 5u);
        pct[1] = (uint8_t)((fx->dly_fb * 100u) / 120u);
        pct[2] = fx->dly_pp ? 100u : 0u;
        pct[3] = (uint8_t)((fx->dly_mix * 100u) / 127u);
    } else {
        l[0] = "DECAY"; l[1] = "DAMP"; l[2] = "HPF"; l[3] = "MIX";
        snprintf(v[0], 12, "%u", (unsigned)fx->rev_decay);
        snprintf(v[1], 12, "%u", (unsigned)fx->rev_damp);
        snprintf(v[2], 12, "220HZ");
        snprintf(v[3], 12, "%u", (unsigned)fx->rev_mix);
        pct[0] = (uint8_t)((fx->rev_decay * 100u) / 127u);
        pct[1] = (uint8_t)((fx->rev_damp * 100u) / 127u);
        pct[2] = 100u;
        pct[3] = (uint8_t)((fx->rev_mix * 100u) / 127u);
    }
    uint16_t ac = (tab == 3u) ? R_LCD_GRN : cols[tab];
    for (int k = 0; k < 4; ++k) {
        smx_gfx_draw_knob(g, 39 + k * 54, 154, 18, pct[k], ac, l[k], v[k], R_MAT_BG);
    }
    smx_gfx_draw_text(g, 16u, 108u, "TAP FX: NEXT MODULE  MIX=0:BYP", R_RACK_EAR, R_TRANSP, 1u);
    draw_status_footer(ui, eng, R_SUB_DARK);
}

static void render_global(smx_ui_t *ui, const smx_engine_t *eng)
{
    smx_gfx_t *g = &ui->gfx;
    const smx_global_t *gl = &eng->data.g;
    smx_perf_t perf;
    smx_hal_get_perf(&perf);

    smx_gfx_draw_rack_frame(g, R_SUB_BG, false, "GLOBAL & SPEAKER", "FM-1_730", R_LCD_AMB);

    /* Hardware Telemetry LCD */
    smx_gfx_draw_lcd(g, 10u, 22u, 220u, 66u, R_LCD_BG);
    char l1[40], l2[40], l3[40];
    snprintf(l1, sizeof(l1), "CPU:%2u%% PEAK:%2u%%  XRUN:%lu",
             (unsigned)perf.cpu_pct, (unsigned)perf.cpu_peak, (unsigned long)perf.xruns);
    snprintf(l2, sizeof(l2), "OUTPUT: %s  GR:%2u%%",
             gl->speaker_mode ? "LINE/PHONES" : "FM1 SPEAKER",
             (unsigned)(eng->fx.gr_meter * 100.0f));
    snprintf(l3, sizeof(l3), "FLASH: %s  SAVES:%lu",
             eng->flash_ok ? "A/B OK" : "RAM", (unsigned long)eng->flash_saves);
    smx_gfx_draw_text(g, 16u, 28u, l1, R_LCD_GRN, R_TRANSP, 1u);
    smx_gfx_draw_text(g, 16u, 46u, l2, R_LCD_AMB, R_TRANSP, 1u);
    smx_gfx_draw_text(g, 16u, 64u, l3, R_CHO_CYN, R_TRANSP, 1u);

    /* 4 Global Knobs */
    smx_gfx_draw_panel(g, 10u, 94u, 220u, 124u, R_SUB_DARK, true);
    char v0[12], v1[12], v2[12], v3[12];
    snprintf(v0, sizeof(v0), "%u", (unsigned)gl->bpm);
    snprintf(v1, sizeof(v1), "%s", gl->speaker_mode ? "LINE" : "SPK");
    snprintf(v2, sizeof(v2), "CH %u", (unsigned)(gl->midi_ch + 1u));
    snprintf(v3, sizeof(v3), "%s", gl->sync ? "MIDI" : "INT");

    smx_gfx_draw_knob(g, 39,  150, 18, (uint8_t)(((gl->bpm - 40u) * 100u) / 180u), R_LCD_GRN, "BPM", v0, R_SUB_DARK);
    smx_gfx_draw_knob(g, 93,  150, 18, gl->speaker_mode ? 100u : 0u, R_LCD_AMB, "OUT", v1, R_SUB_DARK);
    smx_gfx_draw_knob(g, 147, 150, 18, (uint8_t)((gl->midi_ch * 100u) / 15u), R_CHO_CYN, "MIDI", v2, R_SUB_DARK);
    smx_gfx_draw_knob(g, 201, 150, 18, gl->sync ? 100u : 0u, R_LED_GLOW, "SYNC", v3, R_SUB_DARK);

    smx_gfx_draw_text(g, 16u, 100u, "HOLD GLO: NEW HEAVY BASSLINE", R_SUB_HI, R_TRANSP, 1u);
    draw_status_footer(ui, eng, R_SUB_BG);
}

void smx_ui_render(smx_ui_t *ui, const smx_engine_t *eng)
{
    if (!ui || !eng || !ui->gfx.fb) return;
    if (!ui->needs_full_redraw) return;
    ui->needs_full_redraw = false;

    switch (ui->page) {
    case SMX_PAGE_SPLASH: render_splash(ui); break;
    case SMX_PAGE_HOME:   render_home(ui, eng); break;
    case SMX_PAGE_OSC:    render_osc(ui, eng); break;
    case SMX_PAGE_ENV:    render_env(ui, eng); break;
    case SMX_PAGE_LFO:    render_lfo(ui, eng); break;
    case SMX_PAGE_MATRIX: render_matrix(ui, eng); break;
    case SMX_PAGE_STACK:  render_stack(ui, eng); break;
    case SMX_PAGE_ARP:    render_arp(ui, eng); break;
    case SMX_PAGE_FX:     render_fx(ui, eng); break;
    case SMX_PAGE_GLOBAL: render_global(ui, eng); break;
    default:              render_home(ui, eng); break;
    }
}

/* ==================== 41 PHYSICAL FM-1 LEDS (14 BUTTONS + 27 KEYS) ==================== */

uint8_t smx_ui_btn_led(const smx_ui_t *ui, const smx_engine_t *eng, uint16_t btn_id)
{
    if (!ui || !eng) return 0u;
    bool blink = ((ui->anim_ms / 220u) & 1u) != 0u;
    switch (btn_id) {
    case SMX_BTN_HOME: return (ui->page == SMX_PAGE_HOME) ? 3u : 1u;
    case SMX_BTN_SEL:  return (ui->page == SMX_PAGE_OSC)  ? 3u : 0u;
    case SMX_BTN_ENV:  return (ui->page == SMX_PAGE_ENV)  ? 3u : 0u;
    case SMX_BTN_LFO:  return (ui->page == SMX_PAGE_LFO)  ? 3u : 0u;
    case SMX_BTN_FX:   return (ui->page == SMX_PAGE_FX)   ? 3u :
                              ((eng->data.g.fx.scr_mix || eng->data.g.fx.cho_mix ||
                                eng->data.g.fx.dly_mix || eng->data.g.fx.rev_mix) ? 1u : 0u);
    case SMX_BTN_SEQ:  return (ui->page == SMX_PAGE_MATRIX || ui->page == SMX_PAGE_STACK) ? 3u :
                              (eng->data.g.stack_mode ? 2u : 0u);
    case SMX_BTN_ARP:  return eng->data.g.arp.on ? (eng->data.g.arp.latch ? 3u : 2u) : 0u;
    case SMX_BTN_GLO:  return (ui->page == SMX_PAGE_GLOBAL) ? 3u : 0u;
    case SMX_BTN_SAVE: return (ui->save_led_ms > 0u) ? (blink ? 3u : 1u) : 0u;
    case SMX_BTN_PLAY:
        if (!eng->seq.playing) return 0u;
        return ((eng->seq.step & 3u) == 0u) ? 3u : 1u;
    case SMX_BTN_REC:
        return eng->seq.rec ? (blink ? 3u : 1u) : 0u;
    case SMX_BTN_OCT_MINUS: return (eng->data.g.oct < 0) ? 2u : 0u;
    case SMX_BTN_OCT_PLUS:  return (eng->data.g.oct > 0) ? 2u : 0u;
    default: return 0u;
    }
}

uint8_t smx_ui_key_led(const smx_ui_t *ui, const smx_engine_t *eng, uint16_t key_id)
{
    if (!ui || !eng || key_id >= 27u) return 0u;
    /* Physically pressed key lights bright */
    if (eng->key_mask & (1u << key_id)) return 3u;

    /* Active bass note (from Matrix or RPG-8 Arp) illuminates matching key! */
    int midi = 29 + (int)key_id + (int)eng->data.g.oct * 12;
    if (eng->synth.gate && (int)eng->synth.note == midi) return 3u;

    /* On MATRIX page, first 16 keys subtly mirror step activity + playhead! */
    if (ui->page == SMX_PAGE_MATRIX && key_id < 16u) {
        const smx_pattern_t *pat = &eng->data.pat[eng->seq.cur_slot];
        uint8_t idx = (uint8_t)(ui->mat_page * 16u + key_id);
        if (idx < pat->length) {
            if (eng->seq.playing && eng->seq.step == idx) return 3u;
            if (pat->steps[idx].flags & SMX_SF_ACTIVE) return 1u;
        }
    }
    return 0u;
}

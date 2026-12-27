#ifndef SMX_HAL_H
#define SMX_HAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "smx/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SMX_DISP_W 240u
#define SMX_DISP_H 240u
#define SMX_DEFAULT_SAMPLE_RATE 44118u

typedef void (*smx_audio_cb_t)(float *out_lr, uint32_t frames, void *user);

typedef enum {
    SMX_EVT_NONE = 0,
    SMX_EVT_BTN_DOWN,
    SMX_EVT_BTN_UP,
    SMX_EVT_KEY_DOWN,
    SMX_EVT_KEY_UP,
    SMX_EVT_ENC_DELTA
} smx_event_type_t;

typedef struct {
    smx_event_type_t type;
    uint16_t         code;
    int16_t          value;
    uint32_t         time_us;
} smx_input_event_t;

typedef enum {
    SMX_MIDI_USB = 0,
    SMX_MIDI_TRS = 1
} smx_midi_port_t;

/* Hardware telemetry (CPU / XRUN / MIDI health) shown on the GLOBAL page */
typedef struct {
    uint8_t  cpu_pct;       /* last audio-block CPU load (% of 5.8 ms budget) */
    uint8_t  cpu_peak;      /* peak CPU load since boot */
    uint8_t  dsp_peak;      /* peak DSP-only load since boot */
    uint8_t  master_pct;    /* hardware master-volume pot position */
    uint32_t xruns;         /* blocks that overran the budget */
    uint32_t blocks;        /* total blocks rendered */
    uint32_t midi_tx_drops;
    uint32_t midi_rx_drops;
} smx_perf_t;

void smx_hal_get_perf(smx_perf_t *p);

/* Audio */
uint32_t smx_hal_audio_sample_rate(void);
bool     smx_hal_audio_start(smx_audio_cb_t cb, uint32_t sample_rate, uint32_t block_frames, void *user);
void     smx_hal_audio_stop(void);

/* Display */
uint16_t *smx_hal_display_framebuffer(void);
void      smx_hal_display_flush_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h);

/* Input & LEDs */
bool smx_hal_input_poll(smx_input_event_t *out_evt);
void smx_hal_led_set_level(uint16_t id, uint8_t level);

/* MIDI */
size_t smx_hal_midi_send(smx_midi_port_t port, const uint8_t *data, size_t len);
size_t smx_hal_midi_recv(smx_midi_port_t port, uint8_t *dst, size_t max_len);

/* Persistent Flash A/B storage */
size_t smx_hal_storage_sector_size(void);
size_t smx_hal_storage_slot_count(void);
bool   smx_hal_storage_read(uint32_t slot, uint32_t offset, void *dst, size_t len);
bool   smx_hal_storage_erase_slot(uint32_t slot);
bool   smx_hal_storage_write(uint32_t slot, uint32_t offset, const void *src, size_t len);

/* Time & Diagnostics */
uint32_t smx_hal_time_us(void);
uint32_t smx_hal_cycles_now(void);
uint8_t  smx_hal_cpu_load_pct(void);

#ifdef __cplusplus
}
#endif

#endif /* SMX_HAL_H */

#ifndef SMX_SPSC_H
#define SMX_SPSC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#if defined(SMX_TARGET_FM1)
/* JieLi pi32v2 Clang lacks <stdatomic.h> __sync_val_compare_and_swap_4.
 * Single-core ARM/pi32v2 main-loop <-> audio-ISR SPSC uses volatile + compiler barrier. */
typedef volatile uint32_t smx_atomic_u32_t;
#define SMX_ATOM_INIT(v)     (v)
#define SMX_ATOM_LOAD(a)     (*(a))
#define SMX_ATOM_STORE(a, v) do { __asm__ volatile("" ::: "memory"); *(a) = (v); __asm__ volatile("" ::: "memory"); } while (0)
#else
#include <stdatomic.h>
typedef _Atomic uint32_t smx_atomic_u32_t;
#define SMX_ATOM_INIT(v)     (v)
#define SMX_ATOM_LOAD(a)     atomic_load_explicit((a), memory_order_acquire)
#define SMX_ATOM_STORE(a, v) atomic_store_explicit((a), (v), memory_order_release)
#endif

#define SMX_SPSC_CAP 64u /* power of 2 */

typedef struct {
    uint8_t  type;
    uint8_t  a;
    uint8_t  b;
    uint8_t  c;
    int32_t  i32;
    float    f32;
} smx_msg_t;

typedef struct {
    smx_msg_t        buf[SMX_SPSC_CAP];
    smx_atomic_u32_t head;
    smx_atomic_u32_t tail;
} smx_spsc_t;

static inline void smx_spsc_init(smx_spsc_t *q)
{
    SMX_ATOM_STORE(&q->head, 0u);
    SMX_ATOM_STORE(&q->tail, 0u);
}

static inline bool smx_spsc_push(smx_spsc_t *q, const smx_msg_t *msg)
{
    uint32_t h = SMX_ATOM_LOAD(&q->head);
    uint32_t next = (h + 1u) & (SMX_SPSC_CAP - 1u);
    if (next == SMX_ATOM_LOAD(&q->tail)) {
        return false;
    }
    q->buf[h] = *msg;
    SMX_ATOM_STORE(&q->head, next);
    return true;
}

static inline bool smx_spsc_pop(smx_spsc_t *q, smx_msg_t *out)
{
    uint32_t t = SMX_ATOM_LOAD(&q->tail);
    if (t == SMX_ATOM_LOAD(&q->head)) {
        return false;
    }
    *out = q->buf[t];
    SMX_ATOM_STORE(&q->tail, (t + 1u) & (SMX_SPSC_CAP - 1u));
    return true;
}

#endif /* SMX_SPSC_H */

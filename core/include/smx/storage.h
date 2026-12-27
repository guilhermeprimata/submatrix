/* SUBMATRIX - Atomic A/B NOR Flash persistence with CRC32 + Foreign Magic Guard + SysEx */
#ifndef SMX_STORAGE_H
#define SMX_STORAGE_H

#include "smx/types.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    SMX_STORE_OK = 0,
    SMX_STORE_ERR_IO,
    SMX_STORE_ERR_FOREIGN
} smx_storage_result_t;

typedef struct {
    bool   (*read)(uint32_t slot, uint32_t offset, void *dst, size_t len);
    bool   (*erase_slot)(uint32_t slot);
    bool   (*write)(uint32_t slot, uint32_t offset, const void *src, size_t len);
    uint32_t slot_count;
} smx_storage_io_t;

uint32_t             smx_crc32(const void *data, size_t len);
bool                 smx_storage_load(const smx_storage_io_t *io, smx_save_t *out_save, uint32_t *out_seq_gen);
smx_storage_result_t smx_storage_save(const smx_storage_io_t *io, const smx_save_t *save, bool force_overwrite_foreign);

#endif

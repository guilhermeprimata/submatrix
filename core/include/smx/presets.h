/* SUBMATRIX - parameter map, 64 heavy-bass presets, micro-variation engine and 16 factory Matrix patterns */
#ifndef SMX_PRESETS_H
#define SMX_PRESETS_H

#include "smx/types.h"

#define SMX_NUM_FACTORY_PATTERNS 16u
#define SMX_NUM_BANKS 8u

const char *smx_preset_name(uint8_t idx);
const char *smx_bank_name(uint8_t bank);
void smx_preset_get(uint8_t idx, smx_patch_t *out);
void smx_patch_mutate(smx_patch_t *p, uint32_t *rng, uint8_t amount_pct);   /* musical micro-variation, keeps weight */
void smx_patch_randomize(smx_patch_t *p, uint32_t *rng);                   /* new heavy-bass sound inside a random preset family */

const char *smx_factory_pattern_name(uint8_t idx);
void smx_factory_pattern_get(uint8_t idx, smx_pattern_t *out);
uint8_t smx_factory_pattern_preset(uint8_t idx);                            /* suggested preset */
uint8_t smx_factory_pattern_bpm(uint8_t idx);
void smx_pattern_clear(smx_pattern_t *p);
void smx_pattern_from_text(smx_pattern_t *p, const char *text);             /* tiny step-text parser */
const char *smx_bass_gen_style_name(uint8_t style);
void smx_pattern_generate_bass(smx_pattern_t *p, uint32_t *rng, uint8_t *out_style, uint8_t *out_root);

void smx_default_global(smx_global_t *g);
void smx_default_stack(smx_stack_entry_t *st, uint8_t *count);

#endif

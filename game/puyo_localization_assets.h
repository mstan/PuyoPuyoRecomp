#pragma once
#include <stddef.h>
#include <stdint.h>

/* Reset restores owned layout data before the cartridge check, validates
 * sources and prepares immutable host data. A zero return means Japanese. */
int puyo_assets_reset(int enabled);
int puyo_assets_preflight(void);
int puyo_assets_apply_data(int enabled);
const char *puyo_assets_error(void);
int puyo_assets_instruction(uint32_t pc);
int puyo_assets_upload_active(void);
/* The three-word snapshot includes whether owned cartridge layout spans
 * were applied; loading restores those spans as one guarded transaction. */
size_t puyo_assets_state_save(void *dst, size_t capacity);
/* Pure size/range checks for save-slot apply=0 validation. */
int puyo_assets_state_validate(const void *src, size_t size);
int puyo_assets_state_load(const void *src, size_t size);

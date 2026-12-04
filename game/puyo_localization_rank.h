#pragma once
#include <stddef.h>
#include <stdint.h>

/* English ranking/name-entry data feeds for the original native handlers. */
int puyo_rank_preflight(char *error, size_t capacity);
void puyo_rank_reset(int enabled);
int puyo_rank_instruction(uint32_t pc);
const char *puyo_rank_error(void);
size_t puyo_rank_state_save(void *dst, size_t capacity);
int puyo_rank_state_validate(const void *src, size_t size);
int puyo_rank_state_load(const void *src, size_t size);

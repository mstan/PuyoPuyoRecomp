#pragma once
#include <stddef.h>
#include <stdint.h>

int puyo_text_reset(int enabled);
int puyo_text_preflight(void);
int puyo_text_apply_data(int enabled);
const char *puyo_text_error(void);
int puyo_text_instruction(uint32_t pc);
size_t puyo_text_state_save(void *dst, size_t capacity);
int puyo_text_state_validate(const void *src, size_t size);
int puyo_text_state_load(const void *src, size_t size);

#pragma once
#include <stddef.h>
#include <stdint.h>

int puyo_battle_reset(int enabled);
int puyo_battle_preflight(void);
const char *puyo_battle_error(void);
int puyo_battle_instruction(uint32_t pc);
size_t puyo_battle_state_save(void *dst, size_t capacity);
int puyo_battle_state_validate(const void *src, size_t size);
int puyo_battle_state_load(const void *src, size_t size);

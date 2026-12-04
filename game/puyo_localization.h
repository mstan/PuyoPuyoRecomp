#pragma once
#include <stddef.h>
#include <stdint.h>

int puyo_localization_instruction(uint32_t pc);
size_t puyo_localization_state_save(void *dst, size_t capacity);
int puyo_localization_state_load(const void *src, size_t size);

#pragma once
#include <stddef.h>
#include <stdint.h>

int puyo_story_preflight(char *error, size_t capacity);
void puyo_story_reset(int enabled);
int puyo_story_instruction(uint32_t pc);
int puyo_story_upload_active(void);
const char *puyo_story_error(void);
size_t puyo_story_state_save(void *dst, size_t capacity);
int puyo_story_state_validate(const void *src, size_t size);
int puyo_story_state_load(const void *src, size_t size);

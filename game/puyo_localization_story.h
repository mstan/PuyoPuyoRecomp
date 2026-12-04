#pragma once
#include <stddef.h>
#include <stdint.h>

/* Optional title-owned records for the original D34A slots 0-4. The caller
 * retains these immutable tables for the process lifetime. Unregistered
 * records always use the original cartridge data and original font. */
typedef struct PuyoLocalizedText {
    unsigned id;
    uint32_t original_source;
    const uint8_t *bytes;
    size_t size;
} PuyoLocalizedText;

void puyo_story_extra_text(const PuyoLocalizedText *records, size_t count);
int puyo_story_preflight(char *error, size_t capacity);
void puyo_story_reset(int enabled);
int puyo_story_instruction(uint32_t pc);
int puyo_story_upload_active(void);
const char *puyo_story_error(void);
size_t puyo_story_state_save(void *dst, size_t capacity);
int puyo_story_state_load(const void *src, size_t size);

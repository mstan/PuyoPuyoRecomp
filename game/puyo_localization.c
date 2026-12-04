/* Built-in credited English content feeds the original native readers.
 * Original cartridge instructions and image size remain unchanged.
 * Shared engine manifests own the Mods controls, preferences and errors. */
#include "puyo_localization.h"
#include "puyo_localization_assets.h"
#include "puyo_localization_battle.h"
#include "puyo_localization_rank.h"
#include "puyo_localization_story.h"
#include "puyo_localization_text.h"
#include "genesis_runtime.h"
#include "game_spec.h"
#include "preloaded_mods.h"
#include <stdio.h>
#include <string.h>

static uint32_t s_active;
static const char *const s_package = "puyo.localization";
static const char *const s_feature = "localization";

typedef size_t (*SaveState)(void *, size_t);
typedef int (*ValidateState)(const void *, size_t);
typedef int (*LoadState)(const void *, size_t);
static const struct { SaveState save; ValidateState validate; LoadState load; } s_modules[] = {
    {puyo_assets_state_save, puyo_assets_state_validate, puyo_assets_state_load},
    {puyo_battle_state_save, puyo_battle_state_validate, puyo_battle_state_load},
    {puyo_rank_state_save, puyo_rank_state_validate, puyo_rank_state_load},
    {puyo_story_state_save, puyo_story_state_validate, puyo_story_state_load},
    {puyo_text_state_save, puyo_text_state_validate, puyo_text_state_load}
};
enum { MODULE_COUNT = sizeof s_modules / sizeof *s_modules,
       STATE_MAGIC = 0x50594C33, STATE_CAPACITY = 1024 };
typedef struct {
    uint32_t magic, active, sizes[MODULE_COUNT];
} LocalizationState;

static void show_error(const char *reason)
{
    genesis_preloaded_mod_report_error(s_package, s_feature, reason);
    fprintf(stderr, "[localization] %s\n", reason);
}

static void disable_localization(const char *reason)
{
    /* Copy before resets clear the module's own message buffer. Both owned
     * data groups are restored even if one restoration reports a conflict. */
    char message[256];
    snprintf(message, sizeof message, "%s", reason);
    s_active = 0;
    puyo_story_reset(0);
    puyo_rank_reset(0);
    puyo_battle_reset(0);
    int graphics_ok = puyo_assets_reset(0);
    int text_ok = puyo_text_reset(0);
    if (!graphics_ok || !text_ok)
        snprintf(message, sizeof message,
                 "English could not be applied because another mod changes the same data. Turn that mod off and start again.");
    show_error(message);
}

static void reset_localization(void)
{
    char language[16], reason[256];
    int requested = genesis_preloaded_mod_feature_enabled(s_package, s_feature) &&
        genesis_preloaded_mod_option(s_package, s_feature, "language", language, sizeof language) &&
        !strcmp(language, "en");
    s_active = 0;
    puyo_story_reset(0);
    puyo_rank_reset(0);
    puyo_battle_reset(0);
    /* Always remove owned data before the game's original checksum. */
    int graphics_ok = puyo_assets_reset(0);
    snprintf(reason, sizeof reason, "%s", puyo_assets_error());
    int text_ok = puyo_text_reset(0);
    if (!graphics_ok || !text_ok) {
        show_error(graphics_ok ? puyo_text_error() : reason);
        return;
    }
    if (!requested) {
        genesis_preloaded_mod_report_error(s_package, s_feature, NULL);
        fprintf(stderr, "[localization] Original Japanese\n");
        return;
    }
    if (glue_peek16(0x200) != 0x4AB9) {
        show_error("The original game entry was changed; English was not applied. The game will use Japanese.");
        return;
    }
    if (!puyo_assets_reset(1)) { disable_localization(puyo_assets_error()); return; }
    if (!puyo_text_reset(1)) { disable_localization(puyo_text_error()); return; }
    if (!puyo_battle_reset(1)) { disable_localization(puyo_battle_error()); return; }
    if (!puyo_story_preflight(reason, sizeof reason) ||
        !puyo_rank_preflight(reason, sizeof reason)) {
        disable_localization(reason);
        return;
    }
    puyo_story_reset(1);
    puyo_rank_reset(1);
    s_active = 1;
    genesis_preloaded_mod_report_error(s_package, s_feature, NULL);
    fprintf(stderr, "[localization] English; original native cartridge code retained\n");
}

int puyo_localization_instruction(uint32_t pc)
{
    if (pc == 0x200) {
        reset_localization();
        return 0;
    }
    if (!s_active) return 0;
    /* Sound-count activation needs the original C82 source before a graphics
     * upload replaces A0 with its bounded host-reader cursor. */
    puyo_text_instruction(pc);
    if (*puyo_text_error()) { disable_localization(puyo_text_error()); return 0; }
    /* Story can nest C82 from the D298 glyph hook. Its claim includes both
     * entry and the terminator callback, so generic artwork never consumes
     * the same upload or mistakes its released final byte for another asset. */
    int story_claimed = puyo_story_upload_active();
    puyo_story_instruction(pc);
    if (!(story_claimed || puyo_story_upload_active())) puyo_assets_instruction(pc);
    puyo_rank_instruction(pc);
    puyo_battle_instruction(pc);
    const char *error = *puyo_text_error() ? puyo_text_error() :
                        *puyo_story_error() ? puyo_story_error() :
                        *puyo_assets_error() ? puyo_assets_error() :
                        *puyo_rank_error() ? puyo_rank_error() : puyo_battle_error();
    if (*error) disable_localization(error);
    return 0; /* Every guest instruction continues through its native body. */
}

size_t puyo_localization_state_save(void *dst, size_t capacity)
{
    LocalizationState header = {STATE_MAGIC, s_active, {0}};
    size_t total = sizeof header;
    for (size_t i = 0; i < MODULE_COUNT; ++i) {
        size_t size = s_modules[i].save(NULL, 0);
        if (!size || size > STATE_CAPACITY - total) return 0;
        header.sizes[i] = (uint32_t)size;
        total += size;
    }
    if (!dst) return total;
    if (capacity < total) return 0;
    memcpy(dst, &header, sizeof header);
    size_t offset = sizeof header;
    for (size_t i = 0; i < MODULE_COUNT; ++i) {
        if (s_modules[i].save((uint8_t *)dst + offset, header.sizes[i]) != header.sizes[i]) return 0;
        offset += header.sizes[i];
    }
    return total;
}

int puyo_localization_state_validate(const void *src, size_t size)
{
    LocalizationState next;
    if (!src || size < sizeof next || size > STATE_CAPACITY) return 0;
    memcpy(&next, src, sizeof next);
    if (next.magic != STATE_MAGIC || next.active > 1) return 0;
    size_t offset = sizeof next;
    for (size_t i = 0; i < MODULE_COUNT; ++i) {
        if (next.sizes[i] != s_modules[i].save(NULL, 0) || next.sizes[i] > size - offset) return 0;
        uint32_t enabled;
        memcpy(&enabled, (const uint8_t *)src + offset, sizeof enabled);
        if (enabled != next.active ||
            !s_modules[i].validate((const uint8_t *)src + offset, next.sizes[i])) return 0;
        offset += next.sizes[i];
    }
    return offset == size;
}

int puyo_localization_state_load(const void *src, size_t size)
{
    LocalizationState next;
    uint8_t previous[STATE_CAPACITY];
    if (!puyo_localization_state_validate(src, size)) return 0;
    memcpy(&next, src, sizeof next);
    size_t offset;
    if (puyo_localization_state_save(previous, sizeof previous) != size) return 0;
    offset = sizeof next;
    for (size_t i = 0; i < MODULE_COUNT; ++i) {
        if (!s_modules[i].load((const uint8_t *)src + offset, next.sizes[i])) {
            size_t restore = sizeof next;
            for (size_t j = 0; j <= i; ++j) {
                s_modules[j].load(previous + restore, next.sizes[j]);
                restore += next.sizes[j];
            }
            return 0;
        }
        offset += next.sizes[i];
    }
    s_active = next.active;
    return 1;
}

/* Player save slots use the engine's build-bound envelope. Validation is a
 * read-only pass through the exact same module schemas as rollback; applying
 * the state restores the image overlays through their guarded transactions. */
size_t puyo_localization_file_size(void)
{
    return puyo_localization_state_save(NULL, 0);
}

int puyo_localization_file_save(void *dst, size_t size)
{
    return dst && size == puyo_localization_file_size() &&
           g_game_spec.state_at_boundary && g_game_spec.state_at_boundary() &&
           puyo_localization_state_save(dst, size) == size;
}

int puyo_localization_file_load(const void *src, size_t size, int apply)
{
    if (!puyo_localization_state_validate(src, size)) return 0;
    if (!apply) return 1;
    /* The engine has restored machine/RAM before applying this payload.
     * Reject an invalid cold-resume stack before changing any title state;
     * the engine retains its previous machine snapshot on this failure. */
    if (!g_game_spec.state_at_boundary || !g_game_spec.state_at_boundary()) return 0;
    return puyo_localization_state_load(src, size);
}

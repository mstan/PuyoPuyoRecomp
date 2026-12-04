/* Puyo-specific data adapter. The player's original compressed assets are
 * the base; only edited graphics/layout deltas are committed. The original
 * native decompressor, plane writer and sprite writer perform the drawing.
 * Reference, hashes and credits: translations/GRAPHICS_COVERAGE.md. */
#include "puyo_localization_assets.h"
#include "genesis_runtime.h"
#include "mod_transaction.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PUYO_XOR, PUYO_FILL, PUYO_COPY };
/* COPY source is a decoded-original asset index; ASSET_COUNT names raw ROM.
 * FILL stores only its authored constant; XOR stores remaining differences. */
typedef struct { uint32_t offset, size, data, kind, source; } PuyoAssetRun;
typedef struct {
    const char *name;
    uint32_t source, compressed_size, original_size, target_size, destination, context;
    uint8_t sha256[32], target_sha256[32];
    const PuyoAssetRun *runs;
    size_t run_count;
    const uint8_t *changes;
    size_t change_size;
} PuyoAssetDefinition;
typedef struct {
    uint32_t source, original_size, size;
    uint8_t sha256[32], target_sha256[32];
    const PuyoAssetRun *runs;
    size_t run_count;
    const uint8_t *changes;
    size_t change_size;
} PuyoRecordDefinition;

typedef struct { uint32_t header, record; } PuyoMapDefinition;
typedef struct {
    uint32_t address;
    size_t size;
    const uint8_t *before, *after;
} PuyoLayoutPatch;
typedef struct { uint32_t field, source, record; } PuyoSpriteDefinition;
#include "localization_assets.inc"

enum { ASSET_COUNT = sizeof puyo_asset_definitions / sizeof *puyo_asset_definitions,
       RECORD_COUNT = sizeof puyo_record_definitions / sizeof *puyo_record_definitions,
       MAP_CURSOR = 0x18000, SPRITE_CURSOR = 0x10000, ART_CURSOR = 0x20000 };
typedef struct { uint8_t *bytes; size_t size; } PuyoPreparedAsset;
static PuyoPreparedAsset s_original[ASSET_COUNT], s_prepared[ASSET_COUNT], s_records[RECORD_COUNT];
static uint32_t s_enabled, s_upload, s_layout_applied;
static char s_error[256];

const char *puyo_assets_error(void) { return s_error; }
int puyo_assets_upload_active(void) { return s_upload != 0; }
static int fail(const char *what)
{
    snprintf(s_error, sizeof s_error, "English artwork could not be applied: %s. Original Japanese is selected.", what);
    return 0;
}

static int source_matches(uint32_t source, size_t size, const uint8_t expected[32])
{
    uint8_t hash[32];
    return source <= 0x80000 && size <= 0x80000 - source &&
           rmod_sha256_bytes(g_rom + source, size, hash) && !memcmp(hash, expected, 32);
}

/* Decode immutable player-owned bases before preparing any target: title
 * artwork may COPY a glyph from another original asset that uploads later. */
static int decode_original_asset(size_t index)
{
    const PuyoAssetDefinition *a = &puyo_asset_definitions[index];
    if (!source_matches(a->source, a->compressed_size, a->sha256) || !a->original_size)
        return fail("the cartridge graphics changed");
    uint8_t *pixels = (uint8_t *)calloc(a->original_size, 1);
    if (!pixels) return fail("not enough memory");
    size_t read = 0, written = 0;
    const uint8_t *input = g_rom + a->source;
    int ended = 0;
    while (read < a->compressed_size) {
        unsigned control = input[read++];
        if (!control) { ended = 1; break; }
        size_t count = control < 128 ? control : (control & 127) + 3;
        if (count > a->original_size - written) goto invalid;
        if (control < 128) {
            if (count > a->compressed_size - read) goto invalid;
            memcpy(pixels + written, input + read, count);
            read += count; written += count;
        } else {
            if (read >= a->compressed_size) goto invalid;
            size_t distance = (size_t)input[read++] + 1;
            if (distance > written) goto invalid;
            while (count--) { pixels[written] = pixels[written - distance]; ++written; }
        }
    }
    if (!ended || read != a->compressed_size || written != a->original_size) goto invalid;
    free(s_original[index].bytes);
    s_original[index].bytes = pixels;
    s_original[index].size = written;
    return 1;
invalid:
    free(pixels);
    return fail("the original graphics data does not match this version");
}

static int apply_changes(uint8_t *out, size_t size, const PuyoAssetRun *runs,
                         size_t count, const uint8_t *changes, size_t change_size)
{
    for (size_t i = 0; i < count; ++i) {
        const PuyoAssetRun *run = &runs[i];
        if (run->offset > size || run->size > size - run->offset) return 0;
        if (run->kind == PUYO_XOR) {
            if (run->data > change_size || run->size > change_size - run->data) return 0;
            for (size_t j = 0; j < run->size; ++j)
                out[run->offset + j] ^= changes[run->data + j];
        } else if (run->kind == PUYO_FILL) {
            if (run->data > 255) return 0;
            memset(out + run->offset, (int)run->data, run->size);
        } else if (run->kind == PUYO_COPY) {
            if (run->source > ASSET_COUNT) return 0;
            const uint8_t *base = run->source == ASSET_COUNT ? g_rom : s_original[run->source].bytes;
            size_t base_size = run->source == ASSET_COUNT ? 0x80000 : s_original[run->source].size;
            if (!base || run->data > base_size || run->size > base_size - run->data) return 0;
            memcpy(out + run->offset, base + run->data, run->size);
        } else return 0;
    }
    return 1;
}

static int prepare_asset(size_t index)
{
    const PuyoAssetDefinition *a = &puyo_asset_definitions[index];
    if (a->original_size > a->target_size || a->target_size > 0xc000 ||
        a->destination > 0xc000 - a->target_size)
        return fail("the graphics allocation does not match this version");
    uint8_t *pixels = (uint8_t *)calloc(a->target_size, 1);
    if (!pixels) return fail("not enough memory");
    memcpy(pixels, s_original[index].bytes, a->original_size);
    if (!apply_changes(pixels, a->target_size, a->runs, a->run_count,
                       a->changes, a->change_size)) goto invalid;
    uint8_t target_hash[32];
    if (!rmod_sha256_bytes(pixels, a->target_size, target_hash) ||
        memcmp(target_hash, a->target_sha256, 32)) goto invalid;
    size_t capacity = a->target_size + (a->target_size + 126) / 127 + 1;
    if (ART_CURSOR + capacity >= 0x80000) goto invalid;
    uint8_t *stream = (uint8_t *)malloc(capacity);
    if (!stream) { free(pixels); return fail("not enough memory"); }
    size_t out = 0;
    for (size_t at = 0; at < a->target_size;) {
        size_t count = a->target_size - at;
        if (count > 127) count = 127;
        stream[out++] = (uint8_t)count;
        memcpy(stream + out, pixels + at, count);
        out += count; at += count;
    }
    stream[out++] = 0;
    free(pixels);
    free(s_prepared[index].bytes);
    s_prepared[index].bytes = stream;
    s_prepared[index].size = out;
    return 1;
invalid:
    free(pixels);
    return fail("the graphics data does not match this version");
}

/* Maps and sprite records share original-relative operations. Identical
 * recipes (including repeated high-score maps) share one immutable cache. */
static int prepare_record(size_t index)
{
    const PuyoRecordDefinition *r = &puyo_record_definitions[index];
    if (!r->size || r->size > 0x10000 || (r->original_size &&
        !source_matches(r->source, r->original_size, r->sha256)))
        return fail("a menu or sprite source changed");
    uint8_t *bytes = (uint8_t *)calloc(r->size, 1);
    if (!bytes) return fail("not enough memory");
    size_t count = r->original_size < r->size ? r->original_size : r->size;
    if (count) memcpy(bytes, g_rom + r->source, count);
    if (!apply_changes(bytes, r->size, r->runs, r->run_count,
                       r->changes, r->change_size)) goto invalid;
    uint8_t hash[32];
    if (!rmod_sha256_bytes(bytes, r->size, hash) || memcmp(hash, r->target_sha256, 32)) goto invalid;
    free(s_records[index].bytes);
    s_records[index].bytes = bytes;
    s_records[index].size = r->size;
    return 1;
invalid:
    free(bytes);
    return fail("the menu or sprite data does not match this version");
}

int puyo_assets_preflight(void)
{
    s_error[0] = 0;
    for (size_t i = 0; i < sizeof puyo_asset_hook_sites / sizeof *puyo_asset_hook_sites; ++i)
        if (glue_peek16(puyo_asset_hook_sites[i].pc) != puyo_asset_hook_sites[i].opcode)
            return fail("the original graphics reader changed");
    for (size_t i = 0; i < ASSET_COUNT; ++i) if (!decode_original_asset(i)) return 0;
    for (size_t i = 0; i < ASSET_COUNT; ++i) if (!prepare_asset(i)) return 0;
    for (size_t i = 0; i < RECORD_COUNT; ++i) if (!prepare_record(i)) return 0;
    for (size_t i = 0; i < sizeof puyo_map_definitions / sizeof *puyo_map_definitions; ++i) {
        const PuyoMapDefinition *m = &puyo_map_definitions[i];
        if (m->record >= RECORD_COUNT || glue_peek32(m->header + 6) != puyo_record_definitions[m->record].source)
            return fail("a menu or background layout changed");
    }
    for (size_t i = 0; i < sizeof puyo_sprite_definitions / sizeof *puyo_sprite_definitions; ++i) {
        const PuyoSpriteDefinition *sprite = &puyo_sprite_definitions[i];
        if (sprite->record >= RECORD_COUNT || glue_peek32(sprite->field) != sprite->source)
            return fail("a text sprite layout changed");
    }
    return 1;
}

int puyo_assets_apply_data(int enabled)
{
    rmod_patch patches[sizeof puyo_layout_patches / sizeof *puyo_layout_patches];
    size_t count = 0;
    for (size_t i = 0; i < sizeof puyo_layout_patches / sizeof *puyo_layout_patches; ++i) {
        const PuyoLayoutPatch *p = &puyo_layout_patches[i];
        const uint8_t *target = enabled ? p->after : p->before;
        if (!memcmp(g_rom + p->address, target, p->size)) continue;
        patches[count++] = (rmod_patch){"cartridge", p->address,
            enabled ? p->before : p->after, target, p->size};
    }
    if (count && !genesis_mod_apply(enabled ?
            "puyo.localization/graphics/en/reference-7dc0045953df45fe8486a3e6b07bc09808df2a4cc84fad2af822149125fc943f" :
            "puyo.localization/graphics/off/reference-7dc0045953df45fe8486a3e6b07bc09808df2a4cc84fad2af822149125fc943f", patches, count))
        return fail("another change uses the same layout data");
    s_layout_applied = enabled != 0;
    return 1;
}

int puyo_assets_reset(int enabled)
{
    s_enabled = s_upload = 0;
    s_error[0] = 0;
    if (!puyo_assets_apply_data(0)) return 0;
    if (enabled && !puyo_assets_preflight()) return 0;
    s_enabled = enabled != 0;
    return 1;
}

static int select_asset(void)
{
    uint32_t source = g_cpu.A[0] & 0xffffff, command = 0;
    uint32_t cursor = glue_peek32(0xff0a36) & 0xffffff;
    if (cursor >= 8 && cursor < 0x80000 && (g_cpu.A[1] & 0xffffff) == cursor &&
        glue_peek16(cursor - 8) == 0x0b && glue_peek32(cursor - 4) == source) command = cursor - 8;
    unsigned context = command == 0x168c || command == 0x1d7c ||
                       command == 0x1e34 || command == 0x1f60 ? 2 :
                       command == 0x1988 || command == 0x1ece ? 3 : 1;
    for (size_t i = 0; i < ASSET_COUNT; ++i) {
        const PuyoAssetDefinition *a = &puyo_asset_definitions[i];
        if (source == a->source && (g_cpu.D[0] & 0xffff) == a->destination &&
            (!a->context || context == a->context)) return (int)i;
    }
    return -1;
}

static const PuyoMapDefinition *map_at(uint32_t header)
{
    for (size_t i = 0; i < sizeof puyo_map_definitions / sizeof *puyo_map_definitions; ++i)
        if (puyo_map_definitions[i].header == header) return &puyo_map_definitions[i];
    return NULL;
}

static const PuyoSpriteDefinition *sprite_at(void)
{
    uint32_t field = (g_cpu.A[5] & 0xffffff) + (uint32_t)glue_peek8(g_cpu.A[0] + 9) * 4;
    for (size_t i = 0; i < sizeof puyo_sprite_definitions / sizeof *puyo_sprite_definitions; ++i)
        if (puyo_sprite_definitions[i].field == field) return &puyo_sprite_definitions[i];
    return NULL;
}

static int title_accent(void)
{
    /* Original Japanese logo's two handakuten actors use this animation
     * table. Keep their native lifetime but make their one sprite offscreen. */
    uint32_t animation = glue_peek32(g_cpu.A[0] + 0x32) & 0xffffff;
    return glue_peek8(g_cpu.A[0] + 8) == 0x24 && animation >= 0xd162 && animation < 0xd188;
}

int puyo_assets_instruction(uint32_t pc)
{
    if (!s_enabled) return 0;
    if (pc == 0xc82) {
        s_upload = 0;
        int index = select_asset();
        if (index >= 0) {
            const PuyoAssetDefinition *a = &puyo_asset_definitions[index];
            if (!source_matches(a->source, a->compressed_size, a->sha256) || !puyo_assets_apply_data(1)) {
                if (!*s_error) fail("the cartridge graphics changed");
                puyo_assets_apply_data(0);
                s_enabled = 0;
            } else {
                s_upload = (uint32_t)index + 1;
                g_cpu.A[0] = ART_CURSOR;
            }
        }
    } else if ((pc == 0xcb6 || pc == 0xcce) && s_upload) {
        size_t index = s_upload - 1, offset = (g_cpu.A[0] & 0xffffff) - ART_CURSOR - 1;
        const PuyoPreparedAsset *prepared = &s_prepared[index];
        if (offset < prepared->size) {
            uint8_t value = prepared->bytes[offset];
            unsigned reg = pc == 0xcb6 ? 2 : 4;
            g_cpu.D[reg] = (g_cpu.D[reg] & 0xffffff00) | value;
            if (pc == 0xcb6 && !value) {
                const PuyoAssetDefinition *a = &puyo_asset_definitions[index];
                g_cpu.A[0] = a->source + a->compressed_size;
                s_upload = 0;
            }
        }
    } else if (pc == 0x156aa) {
        if (map_at((g_cpu.A[3] & 0xffffff) - 10)) g_cpu.A[4] = MAP_CURSOR;
    } else if (pc == 0x156b6) {
        const PuyoMapDefinition *map = map_at((g_cpu.A[3] & 0xffffff) - 12);
        size_t at = (g_cpu.A[4] & 0xffffff) - MAP_CURSOR - 1;
        if (map && at < s_records[map->record].size)
            g_cpu.D[6] = (g_cpu.D[6] & 0xffffff00) | s_records[map->record].bytes[at];
    } else if (pc == 0xf080) {
        if (title_accent() || sprite_at()) g_cpu.A[3] = SPRITE_CURSOR;
    } else if (pc == 0xf082) {
        /* The following original SUBQ.W computes all flags from this
         * translated count before the native DBRA sprite loop. */
        const PuyoSpriteDefinition *sprite = sprite_at();
        if (title_accent()) g_cpu.D[2] = (g_cpu.D[2] & 0xffff0000) | 1;
        else if (sprite) {
            const uint8_t *data = s_records[sprite->record].bytes;
            g_cpu.D[2] = (g_cpu.D[2] & 0xffff0000) | ((uint32_t)data[0] << 8) | data[1];
        }
    } else if (pc == 0xf0aa || pc == 0xf0b8 || pc == 0xf0c0 || pc == 0xf0c2 || pc == 0xf0c4) {
        const PuyoSpriteDefinition *sprite = sprite_at();
        int hidden = title_accent();
        size_t cursor = (g_cpu.A[3] & 0xffffff) - SPRITE_CURSOR;
        if (hidden) {
            if (pc == 0xf0aa) g_cpu.D[3] &= 0xffff0000;
            else if (pc == 0xf0b8) glue_poke8(g_cpu.A[1] - 1, 0);
            else if (pc == 0xf0c0) glue_poke8(g_cpu.A[4] - 1, 0);
            else if (pc == 0xf0c2) glue_poke16(g_cpu.A[1] - 2, 0);
            else if (pc == 0xf0c4) g_cpu.D[3] = (g_cpu.D[3] & 0xffff0000) | (uint16_t)(0x1ff - glue_peek16(g_cpu.A[0] + 0xa));
        } else if (sprite && cursor >= 2 && cursor <= s_records[sprite->record].size) {
            const uint8_t *data = s_records[sprite->record].bytes;
            if (pc == 0xf0b8) glue_poke8(g_cpu.A[1] - 1, data[cursor - 1]);
            else if (pc == 0xf0c0) glue_poke8(g_cpu.A[4] - 1, data[cursor - 1]);
            else {
                uint16_t value = ((uint16_t)data[cursor - 2] << 8) | data[cursor - 1];
                if (pc == 0xf0c2) glue_poke16(g_cpu.A[1] - 2, value);
                else g_cpu.D[3] = (g_cpu.D[3] & 0xffff0000) | value;
            }
        }
    } else if (pc == 0xb13e) {
        static const uint16_t x[] = {208,192,192,232};
        glue_poke16(g_cpu.A[1] + 0xa, x[glue_peek8(0xff0105) & 3]);
    } else if (pc == 0xb1d8) {
        static const uint16_t x[] = {208,192,192,232};
        glue_poke16(g_cpu.A[0] + 0xa, x[glue_peek16(g_cpu.A[0] + 0x26) & 3]);
    } else if (pc == 0xc6a8) {
        g_cpu.D[1] = (g_cpu.D[1] & 0xffff0000) | (uint16_t)(0x24c0 + 23 - (g_cpu.D[0] & 0xffff));
    } else if (pc == 0x36b4) {
        glue_poke8(g_cpu.A[1] + 8, glue_peek8(0xff1882) & 2 ? 28 : 33);
    }
    return 0;
}

size_t puyo_assets_state_save(void *dst, size_t capacity)
{
    const uint32_t state[3] = {s_enabled, s_upload, s_layout_applied};
    if (!dst) return sizeof state;
    if (capacity < sizeof state) return 0;
    memcpy(dst, state, sizeof state);
    return sizeof state;
}

int puyo_assets_state_validate(const void *src, size_t size)
{
    uint32_t state[3];
    if (!src || size != sizeof state) return 0;
    memcpy(state, src, sizeof state);
    return state[0] <= 1 && state[1] <= ASSET_COUNT && state[2] <= 1 &&
           (state[0] || (!state[1] && !state[2])) && (!state[1] || state[2]);
}

int puyo_assets_state_load(const void *src, size_t size)
{
    uint32_t state[3];
    if (!puyo_assets_state_validate(src, size)) return 0;
    memcpy(state, src, sizeof state);
    if (state[0]) {
        int missing = 0;
        for (size_t i = 0; i < ASSET_COUNT; ++i) if (!s_prepared[i].bytes) missing = 1;
        for (size_t i = 0; i < RECORD_COUNT; ++i) if (!s_records[i].bytes) missing = 1;
        /* An English slot loaded after a Japanese launch must reconstruct
         * every immutable stream and record before its native cursor resumes. */
        if (missing && !puyo_assets_preflight()) return 0;
    }
    /* Cartridge bytes need not belong to the engine's snapshot. Restore
     * our guarded layout transaction before adopting the saved reader state.
     * A pre-upload snapshot must retain the original checksum bytes. */
    if (!puyo_assets_apply_data((int)state[2])) return 0;
    s_enabled = state[0]; s_upload = state[1];
    return 1;
}

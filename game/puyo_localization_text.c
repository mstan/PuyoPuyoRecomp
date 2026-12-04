/* Credited English text data feeds the original options, cast and staff
 * readers. Unchanged record bytes are derived from the player's cartridge.
 * No instruction bytes or extra cartridge address space are installed. */
#include "puyo_localization_text.h"
#include "genesis_runtime.h"
#include "mod_transaction.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    uint32_t offset, source, size;
    uint8_t hash[32];
} PuyoTextCopy;

typedef struct {
    uint32_t original;
    uint16_t original_size, size, palette;
    uint8_t original_sha256[32];
    const uint8_t *delta;
    const PuyoTextCopy *copies;
    size_t copy_count;
    uint8_t target_hash[32];
} PuyoTextRecord;
enum {
    PUYO_TEXT_OPTIONS_GLYPH, PUYO_TEXT_OPTIONS_TABLE, PUYO_TEXT_SOUND_TABLE,
    PUYO_TEXT_CAST_RECORD, PUYO_TEXT_STAFF_SEQUENCE
};
typedef struct {
    uint32_t original;
    uint16_t record, offset, kind;
} PuyoTextBinding;
typedef struct {
    uint32_t pc;
    unsigned reg;
    uint16_t before, after;
    int relative;
} PuyoTextArgument;
#include "localization_text.inc"

enum { TEXT_BASE = 0x40000, TEXT_STRIDE = 512,
       TEXT_COUNT = sizeof puyo_text_records / sizeof *puyo_text_records };
_Static_assert(TEXT_BASE + TEXT_COUNT * TEXT_STRIDE <= 0x80000,
               "Text feed cursors must remain inside the original cartridge");
static uint8_t s_data[TEXT_COUNT][TEXT_STRIDE];
static uint32_t s_enabled, s_data_applied;
static int s_prepared;
static char s_error[192];

static uint16_t be16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }
static uint32_t be32(const uint8_t *p)
{ return ((uint32_t)be16(p) << 16) | be16(p + 2); }

static const uint8_t *bytes_at(uint32_t address, size_t size)
{
    if (address < TEXT_BASE) return NULL;
    uint32_t delta = address - TEXT_BASE;
    unsigned id = delta / TEXT_STRIDE, offset = delta % TEXT_STRIDE;
    if (id >= TEXT_COUNT || offset > puyo_text_records[id].size ||
        size > puyo_text_records[id].size - offset) return NULL;
    return s_data[id] + offset;
}

static uint32_t bind(uint32_t original, unsigned kind)
{
    for (size_t i = 0; i < sizeof puyo_text_bindings / sizeof *puyo_text_bindings; ++i) {
        const PuyoTextBinding *b = &puyo_text_bindings[i];
        if (b->original == original && b->kind == kind)
            return TEXT_BASE + b->record * TEXT_STRIDE + b->offset;
    }
    return original;
}

static void move_flags(uint32_t value, uint32_t sign)
{
    g_cpu.SR = (uint16_t)((g_cpu.SR & ~(SR_N | SR_Z | SR_V | SR_C)) |
                         (value & sign ? SR_N : 0) | (!value ? SR_Z : 0));
}
static void move_byte(unsigned reg, uint8_t value)
{
    g_cpu.D[reg] = (g_cpu.D[reg] & 0xFFFFFF00u) | value;
    move_flags(value, 0x80);
}
static void move_word(unsigned reg, uint16_t value)
{
    g_cpu.D[reg] = (g_cpu.D[reg] & 0xFFFF0000u) | value;
    move_flags(value, 0x8000);
}

int puyo_text_preflight(void)
{
    s_error[0] = 0;
    s_prepared = 0;
    static const struct { uint32_t pc; uint16_t word; } sites[] = {
        {0x1CD78,0x3A3C},
        {0x1CD7A,0x05A0},
        {0x1CD7C,0x3C3C},
        {0x1CD7E,0xA500},
        {0x1CD80,0x43F9},
        {0x1CD8A,0x3A3C},
        {0x1CD8C,0x0796},
        {0x1CD8E,0x3C3C},
        {0x1CD90,0x8500},
        {0x1CD92,0x43F9},
        {0xACA0,0x303C},
        {0xACC4,0x6700},
        {0xACD4,0x2149},
        {0xAD14,0x4E75},
        {0xAD72,0x337C},
        {0xAD96,0x36C0},
        {0xADA2,0x6600},
        {0xDEF8,0x303C},
        {0xDF00,0x4EB9},
        {0xDF1C,0x301A},
        {0xDF1E,0x0640},
        {0xDF5C,0x2149},
        {0x1D048,0x1230},
        {0x1D052,0x5289},
        {0x1D058,0x0645},
        {0x1D05A,0x05A4},
        {0x1D05C,0x3C3C},
        {0x1D05E,0xA500},
        {0x1D060,0x48E7},
        {0x1D092,0x3A3C},
        {0x1D094,0x079C},
        {0x1D096,0x3C3C},
        {0x1D098,0xA500},
        {0x1D09A,0x6100},
        {0x1D112,0xE549},
        {0x1D118,0x1219},
        {0x1D11A,0x4E75},
        {0x1D3D8,0x301A},
        {0x1D3DA,0x5340},
        {0x1D3DE,0x48E7},
        {0x1D3E4,0x3C19},
        {0x1D3E6,0x6100},
        {0x1D6C4,0x45F9},
        {0x1D6CC,0x6B00},
        {0x1D90C,0x3A3C},
        {0x1D90E,0x0410},
        {0x1D910,0x3C3C},
        {0x1D922,0x3A3C},
        {0x1D924,0x0430},
        {0x1D926,0x3C3C},
        {0x1D9A4,0x3A3C},
        {0x1D9A6,0x07AE},
        {0x1D9A8,0x4240},
        {0x1D9EE,0x3A3C},
        {0x1D9F0,0x08AE},
        {0x1D9F2,0x4240},
        {0x1DA0A,0x3C3C},
        {0x1DA0C,0xA500},
        {0x1DA0E,0x6100},
        {0x1DA28,0x3A3C},
        {0x1DA2A,0x08B2},
        {0x1DA2C,0x103C},
        {0x1DA90,0x3A3C},
        {0x1DA92,0x09AE},
        {0x1DA94,0x43F9},
        {0x1DABA,0x3A3C},
        {0x1DABC,0x0A9E},
        {0x1DABE,0x43F9},
        {0x1DAE2,0x3A3C},
        {0x1DAE4,0x0B9E},
        {0x1DAE6,0x43F9},
    };
    for (size_t i = 0; i < sizeof sites / sizeof *sites; ++i)
        if (glue_peek16(sites[i].pc) != sites[i].word) goto mismatch;
    for (unsigned i = 0; i < TEXT_COUNT; ++i) {
        const PuyoTextRecord *r = &puyo_text_records[i];
        uint8_t digest[32];
        if (r->size > TEXT_STRIDE || r->original > 0x80000 ||
            r->original_size > 0x80000 - r->original) goto mismatch;
        if (r->original_size &&
            (!rmod_sha256_bytes(g_rom + r->original, r->original_size, digest) ||
             memcmp(digest, r->original_sha256, sizeof digest))) goto mismatch;
        memset(s_data[i], 0, TEXT_STRIDE);
        size_t n = r->original_size < r->size ? r->original_size : r->size;
        if (n) memcpy(s_data[i], g_rom + r->original, n);
        for (unsigned j = 0; j < r->size; ++j) s_data[i][j] ^= r->delta[j];
        /* Unchanged retail staff glyph runs remain image-derived even when
         * the English credit reflows them into a new record. */
        for (size_t j = 0; j < r->copy_count; ++j) {
            const PuyoTextCopy *copy = &r->copies[j];
            if (copy->offset > r->size || copy->size > r->size - copy->offset ||
                copy->source > 0x80000 || copy->size > 0x80000 - copy->source ||
                !rmod_sha256_bytes(g_rom + copy->source, copy->size, digest) ||
                memcmp(digest, copy->hash, sizeof digest)) goto mismatch;
            memcpy(s_data[i] + copy->offset, g_rom + copy->source, copy->size);
        }
        if (!rmod_sha256_bytes(s_data[i], r->size, digest) ||
            memcmp(digest, r->target_hash, sizeof digest)) goto mismatch;
    }
    s_prepared = 1;
    return 1;
mismatch:
    snprintf(s_error, sizeof s_error,
             "English could not be applied because the text data has changed. The game will use Japanese.");
    return 0;
}

int puyo_text_apply_data(int enabled)
{
    /* The extra sound-test command already exists in the retail driver.
     * Its label/pointer comes from the host record table. The count at
     * $1CF71 is table data after RTS $1CF6C; its reader runs on the counted
     * fallback, so absence from compiled instruction ranges is not evidence. */
    static const uint8_t original = 17, english = 18;
    const uint8_t *target = enabled ? &english : &original;
    const uint8_t *before = enabled ? &original : &english;
    if (g_rom[0x1CF71] == *target) { s_data_applied = enabled != 0; return 1; }
    rmod_patch patch = {"cartridge", 0x1CF71, before, target, 1};
    if (genesis_mod_apply(enabled ? "puyo.localization/sound-labels/en" :
                                  "puyo.localization/sound-labels/off", &patch, 1)) { s_data_applied = enabled != 0; return 1; }
    snprintf(s_error, sizeof s_error,
             "English could not be applied because another mod changes the same text. The game will use Japanese.");
    return 0;
}

int puyo_text_reset(int enabled)
{
    s_enabled = 0;
    s_error[0] = 0;
    if (!puyo_text_apply_data(0) || (enabled && !puyo_text_preflight())) return 0;
    s_enabled = enabled != 0;
    return 1;
}
const char *puyo_text_error(void) { return s_error; }

int puyo_text_instruction(uint32_t pc)
{
    const uint8_t *p;
    if (!s_enabled) return 0;
    if (pc == 0xC82 && g_cpu.A[0] == 0x61400) {
        /* This original font upload follows cartridge validation. */
        if (!puyo_text_apply_data(1)) s_enabled = 0;
    } else if (pc == 0x1D3D8) {
        g_cpu.A[2] = bind(g_cpu.A[2], PUYO_TEXT_OPTIONS_TABLE);
    } else if (pc == 0x1D3DA && (p = bytes_at(g_cpu.A[2] - 2, 2))) {
        move_word(0, be16(p));
    } else if (pc == 0x1D3DE && (p = bytes_at(g_cpu.A[2] - 4, 4))) {
        g_cpu.A[1] = be32(p);
    } else if (pc == 0x1D3E4 && (p = bytes_at(g_cpu.A[1] - 2, 2))) {
        move_word(5, be16(p));
    } else if (pc == 0x1D3E6 && (p = bytes_at(g_cpu.A[1] - 2, 2))) {
        move_word(6, be16(p));
    } else if (pc == 0x1D6C4) {
        g_cpu.A[1] = bind(g_cpu.A[1], PUYO_TEXT_OPTIONS_GLYPH);
    } else if (pc == 0x1D6CC && (p = bytes_at(g_cpu.A[1] - 1, 1))) {
        move_byte(0, *p); /* The following BMI consumes MOVE.B's flags. */
    } else if (pc == 0x1D048 || pc == 0x1D112) {
        g_cpu.A[2] = bind(g_cpu.A[2], PUYO_TEXT_SOUND_TABLE);
    } else if ((pc == 0x1D052 || pc == 0x1D118) &&
               (p = bytes_at(g_cpu.A[2] + (int16_t)g_cpu.D[1], 4))) {
        g_cpu.A[1] = be32(p);
    } else if (pc == 0x1D11A && (p = bytes_at(g_cpu.A[1] - 1, 1))) {
        move_byte(1, *p);
    } else if (pc == 0xDEF8) {
        g_cpu.A[2] = bind(g_cpu.A[2], PUYO_TEXT_CAST_RECORD);
    } else if (pc == 0xDF00 && (p = bytes_at(g_cpu.A[2], 4))) {
        g_cpu.D[0] = 0x91000000u | be32(p);
        move_flags(g_cpu.D[0], 0x80000000u);
    } else if (pc == 0xDF1C && (p = bytes_at(g_cpu.A[2] - 2, 2))) {
        uint16_t n = be16(p);
        glue_poke16(g_cpu.A[1] + 0x28, n);
        move_flags(n, 0x8000);
    } else if (pc == 0xDF1E && (p = bytes_at(g_cpu.A[2] - 2, 2))) {
        move_word(0, be16(p));
    } else if (pc == 0xDF5C && (p = bytes_at(g_cpu.A[1] - 1, 1))) {
        move_byte(0, *p);
    } else if (pc == 0xACA0 || pc == 0xAD14) {
        uint32_t at = g_cpu.A[0] + 0x32;
        glue_poke32(at, bind(glue_peek32(at), PUYO_TEXT_STAFF_SEQUENCE));
    } else if (pc == 0xACC4 && (p = bytes_at(g_cpu.A[1] - 2, 2))) {
        move_word(0, be16(p)); /* Native BEQ/BMI select end/final prompts. */
    } else if (pc == 0xACD4 && (p = bytes_at(g_cpu.A[1] - 4, 4))) {
        g_cpu.A[2] = be32(p);
    } else if (pc == 0xAD72 && (p = bytes_at(g_cpu.A[2] - 2, 2))) {
        uint16_t x = be16(p);
        glue_poke16(g_cpu.A[1] + 0xA, x);
        move_flags(x, 0x8000);
    } else if (pc == 0xAD96 && (p = bytes_at(g_cpu.A[2] - 2, 2))) {
        move_word(0, be16(p));
    } else if (pc == 0xADA2 && (p = bytes_at(g_cpu.A[2] - 1, 1))) {
        unsigned id = (g_cpu.A[2] - 1 - TEXT_BASE) / TEXT_STRIDE;
        uint16_t palette = puyo_text_records[id].palette;
        g_cpu.D[2] = (g_cpu.D[2] & 0xFFFF0000u) | (palette & 0xFF00u) | *p;
        move_flags(*p, 0x80); /* Native BNE skips blank glyph cells. */
    }
    for (size_t i = 0; i < sizeof puyo_text_arguments / sizeof *puyo_text_arguments; ++i) {
        const PuyoTextArgument *a = &puyo_text_arguments[i];
        if (pc != a->pc) continue;
        if (a->relative) {
            uint16_t base = (uint16_t)(g_cpu.D[a->reg] - a->before);
            uint32_t sum = (uint32_t)base + a->after;
            uint16_t value = (uint16_t)sum;
            move_word(a->reg, value);
            unsigned carry = sum > 0xFFFF;
            g_cpu.SR = (uint16_t)((g_cpu.SR & ~(SR_X | SR_C | SR_V)) |
                (carry ? SR_X | SR_C : 0) |
                ((~(base ^ a->after) & (base ^ value) & 0x8000) ? SR_V : 0));
        } else move_word(a->reg, a->after);
        break;
    }
    return 0;
}

size_t puyo_text_state_save(void *dst, size_t capacity)
{
    const uint32_t state[2] = {s_enabled, s_data_applied};
    if (!dst) return sizeof state;
    if (capacity < sizeof state) return 0;
    memcpy(dst, state, sizeof state);
    return sizeof state;
}
int puyo_text_state_validate(const void *src, size_t size)
{
    uint32_t state[2];
    if (!src || size != sizeof state) return 0;
    memcpy(state, src, sizeof state);
    return state[0] <= 1 && state[1] <= state[0];
}
int puyo_text_state_load(const void *src, size_t size)
{
    uint32_t state[2];
    if (!puyo_text_state_validate(src, size)) return 0;
    memcpy(state, src, sizeof state);
    if (state[0] && !s_prepared && !puyo_text_preflight()) return 0;
    if (!puyo_text_apply_data(state[1])) return 0;
    s_enabled = state[0];
    return 1;
}

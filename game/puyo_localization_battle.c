/* Credited battle text data feeds the game's original queue and countdown
 * readers. Original retail bytes come from the player's cartridge; the fan
 * translation contributes data deltas, never its replacement instructions.
 * See translations/BATTLE_COVERAGE.md. */
#include "puyo_localization_battle.h"
#include "genesis_runtime.h"
#include "mod_transaction.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    const char *name;
    uint32_t original, field;
    uint16_t original_size, size, kind;
    uint8_t original_hash[32], target_hash[32];
    const uint8_t *delta;
} PuyoBattleRecord;
enum { BATTLE_STRUCTURED, BATTLE_TIME, BATTLE_STAGE };
#include "localization_battle.inc"

enum { BATTLE_CURSOR = 0x70000, BATTLE_STRIDE = 512,
       BATTLE_COUNT = sizeof puyo_battle_records / sizeof *puyo_battle_records };
_Static_assert(BATTLE_CURSOR + BATTLE_COUNT * BATTLE_STRIDE <= 0x80000,
               "Battle cursors must remain inside the original image");
static uint8_t s_data[BATTLE_COUNT][BATTLE_STRIDE];
static uint32_t s_enabled;
static int s_prepared;
static char s_error[192];

static uint16_t be16(const uint8_t *p)
{ return (uint16_t)(((uint16_t)p[0] << 8) | p[1]); }

static int failure(void)
{
    snprintf(s_error, sizeof s_error,
        "English battle text could not be applied because its original data changed. The game will use Japanese.");
    return 0;
}

static int source_matches(uint32_t source, size_t size, const uint8_t expected[32])
{
    uint8_t actual[32];
    return source <= 0x80000 && size <= 0x80000 - source &&
        rmod_sha256_bytes(g_rom + source, size, actual) && !memcmp(actual, expected, 32);
}

int puyo_battle_preflight(void)
{
    s_error[0] = 0;
    s_prepared = 0;
    for (size_t i = 0; i < sizeof puyo_battle_hook_sites / sizeof *puyo_battle_hook_sites; ++i)
        if (glue_peek16(puyo_battle_hook_sites[i].pc) != puyo_battle_hook_sites[i].opcode)
            return failure();
    for (size_t i = 0; i < sizeof puyo_battle_guards / sizeof *puyo_battle_guards; ++i)
        if (!source_matches(puyo_battle_guards[i].source, puyo_battle_guards[i].size,
                            puyo_battle_guards[i].hash)) return failure();
    for (size_t i = 0; i < BATTLE_COUNT; ++i) {
        const PuyoBattleRecord *r = &puyo_battle_records[i];
        uint8_t hash[32];
        if (r->size > BATTLE_STRIDE ||
            (r->field && glue_peek32(r->field) != r->original) ||
            !source_matches(r->original, r->original_size, r->original_hash)) return failure();
        memset(s_data[i], 0, BATTLE_STRIDE);
        size_t n = r->original_size < r->size ? r->original_size : r->size;
        memcpy(s_data[i], g_rom + r->original, n);
        for (size_t j = 0; j < r->size; ++j) s_data[i][j] ^= r->delta[j];
        if (!rmod_sha256_bytes(s_data[i], r->size, hash) ||
            memcmp(hash, r->target_hash, 32)) return failure();
    }
    s_prepared = 1;
    return 1;
}

int puyo_battle_reset(int enabled)
{
    s_enabled = 0;
    s_error[0] = 0;
    if (enabled && !puyo_battle_preflight()) return 0;
    s_enabled = enabled != 0;
    return 1;
}
const char *puyo_battle_error(void) { return s_error; }

static const uint8_t *bytes_at(uint32_t address, size_t size)
{
    if (address < BATTLE_CURSOR) return NULL;
    uint32_t delta = address - BATTLE_CURSOR;
    size_t id = delta / BATTLE_STRIDE, offset = delta % BATTLE_STRIDE;
    if (id >= BATTLE_COUNT || offset > puyo_battle_records[id].size ||
        size > puyo_battle_records[id].size - offset) return NULL;
    return s_data[id] + offset;
}

static uint32_t binding(uint32_t original, unsigned kind)
{
    for (size_t i = 0; i < BATTLE_COUNT; ++i)
        if (puyo_battle_records[i].original == original && puyo_battle_records[i].kind == kind)
            return BATTLE_CURSOR + (uint32_t)i * BATTLE_STRIDE;
    return original;
}

static uint32_t stage_binding(void)
{
    unsigned stage = glue_peek8(0xff0112);
    const char *name = stage == 15 ? "final" : stage > 11 ? "stage_10_12" :
                       stage < 3 ? "lesson" : "stage_1_9";
    for (size_t i = 0; i < BATTLE_COUNT; ++i)
        if (puyo_battle_records[i].kind == BATTLE_STAGE && !strcmp(puyo_battle_records[i].name, name))
            return BATTLE_CURSOR + (uint32_t)i * BATTLE_STRIDE;
    return 0;
}

static void move_flags(uint32_t value, uint32_t sign)
{
    g_cpu.SR = (uint16_t)((g_cpu.SR & ~(SR_N | SR_Z | SR_V | SR_C)) |
                         (value & sign ? SR_N : 0) | (!value ? SR_Z : 0));
}
static void move_word(unsigned reg, uint16_t value)
{
    g_cpu.D[reg] = (g_cpu.D[reg] & 0xffff0000u) | value;
    move_flags(value, 0x8000);
}
static void move_byte(unsigned reg, uint8_t value)
{
    g_cpu.D[reg] = (g_cpu.D[reg] & 0xffffff00u) | value;
    move_flags(value, 0x80);
}
static void add_word(unsigned reg, uint16_t base, uint16_t operand)
{
    uint32_t sum = (uint32_t)base + operand;
    uint16_t result = (uint16_t)sum;
    move_word(reg, result);
    g_cpu.SR = (uint16_t)((g_cpu.SR & ~(SR_X | SR_C | SR_V)) |
        (sum > 0xffff ? SR_X | SR_C : 0) |
        ((~(base ^ operand) & (base ^ result) & 0x8000) ? SR_V : 0));
}

int puyo_battle_instruction(uint32_t pc)
{
    const uint8_t *p;
    if (!s_enabled) return 0;
    if (pc == 0x1515c) {
        g_cpu.A[4] = binding(g_cpu.A[4], BATTLE_STRUCTURED);
    } else if (pc == 0x1517e && (p = bytes_at(g_cpu.A[4] - 2, 2))) {
        move_word(0, be16(p));
    } else if (pc == 0x1518a && (p = bytes_at(g_cpu.A[4] - 2, 2))) {
        move_word(5, be16(p)); /* Native BNE chooses absolute/board-relative. */
    } else if (pc == 0x15194 && (p = bytes_at(g_cpu.A[4] - 2, 2))) {
        move_word(2, be16(p));
    } else if (pc == 0x15196 && (p = bytes_at(g_cpu.A[4] - 1, 1))) {
        move_byte(2, *p);
    } else if (pc == 0x151e6 && (p = bytes_at(g_cpu.A[4] - 2, 2))) {
        /* Replace the original native ADD's fetched operand, preserving its
         * exact word result and flags without changing the instruction. */
        uint16_t actual = glue_peek16(g_cpu.A[4] - 2);
        uint16_t base = (uint16_t)(g_cpu.D[5] - actual);
        add_word(5, base, be16(p));
    } else if (pc == 0x8310) {
        uint32_t source = g_cpu.A[1] & 0xffffff;
        if (source == 0x82ee || source == 0x82f8 || source == 0x8302)
            g_cpu.A[1] = stage_binding();
        else g_cpu.A[1] = binding(source, BATTLE_TIME);
    } else if (pc == 0x8312 && (p = bytes_at(g_cpu.A[1] - 2, 2))) {
        move_word(0, be16(p));
    } else if (pc == 0x832a && (p = bytes_at(g_cpu.A[1] - 1, 1))) {
        move_byte(6, *p);
    } else if (pc == 0x834e && bytes_at(g_cpu.A[1] - 1, 1) &&
               (g_cpu.D[6] & 0xff) >= 0x4c && (g_cpu.D[6] & 0xff) <= 0x6a) {
        /* V1.1's tall number glyphs have an extra top tile. Feed that data
         * through the original native VDP-address helper while the reader
         * already masks interrupts, then continue its original two rows. */
        M68KState saved = g_cpu;
        int saved_return = g_rte_pending, saved_split = g_split_sp_popped;
        g_cpu.D[5] = (saved.D[5] & 0xffff0000u) |
            (uint16_t)(saved.D[5] - glue_peek16(saved.A[0] + 0x12));
        g_rte_pending = g_split_sp_popped = 0;
        recomp_call_addr(0x157ba);
        glue_poke16(0xc00000, (uint16_t)saved.D[6]);
        g_cpu = saved;
        g_rte_pending = saved_return; g_split_sp_popped = saved_split;
        g_cpu.D[6] = (saved.D[6] & 0xffffff00u) | ((saved.D[6] + 1) & 0xff);
        /* ADDQ.B in this guarded positive range produces no NZVCX flags. */
        g_cpu.SR &= (uint16_t)~(SR_N | SR_Z | SR_V | SR_C | SR_X);
    } else if (pc == 0xc272) {
        move_word(5, PUYO_BATTLE_OPPONENT_POSITION);
    } else if (pc == 0x6c2c) {
        move_word(5, PUYO_BATTLE_TIME_POSITION);
    } else if (pc == 0x82de) {
        /* Original code just subtracted four from the final-stage position;
         * V1.1 subtracts two. Correct both data and SUBQ.W flags. */
        uint16_t base = (uint16_t)(glue_peek16(g_cpu.A[0] + 0xa) + 4);
        uint16_t result = (uint16_t)(base - 2);
        glue_poke16(g_cpu.A[0] + 0xa, result);
        move_flags(result, 0x8000);
        g_cpu.SR = (uint16_t)((g_cpu.SR & ~(SR_X | SR_C | SR_V)) |
            (base < 2 ? SR_X | SR_C : 0) |
            (((base ^ 2) & (base ^ result) & 0x8000) ? SR_V : 0));
    }
    return 0;
}

size_t puyo_battle_state_save(void *dst, size_t capacity)
{
    if (!dst) return sizeof s_enabled;
    if (capacity < sizeof s_enabled) return 0;
    memcpy(dst, &s_enabled, sizeof s_enabled);
    return sizeof s_enabled;
}
int puyo_battle_state_validate(const void *src, size_t size)
{
    uint32_t enabled;
    if (!src || size != sizeof enabled) return 0;
    memcpy(&enabled, src, sizeof enabled);
    return enabled <= 1;
}
int puyo_battle_state_load(const void *src, size_t size)
{
    uint32_t enabled;
    if (!puyo_battle_state_validate(src, size)) return 0;
    memcpy(&enabled, src, sizeof enabled);
    if (enabled && !s_prepared && !puyo_battle_preflight()) return 0;
    s_enabled = enabled;
    return 1;
}

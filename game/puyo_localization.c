/* Original-cartridge localization: host data feeds the original native
 * reader, decompressor and tile writer. No guest instruction is rewritten.
 * English reference and credits: translations/README.md and NOTICES/.
 */
#include "puyo_localization.h"
#include "puyo_localization_mods.h"
#include "genesis_runtime.h"
#include "mod_transaction.h"
#include <stdio.h>
#include <string.h>

#include "localization_menu.inc"
#include "localization_story.inc"

enum { DRACO_SCENE = 3, SCRIPT_BASE = 0xE778, FONT_BASE = 0x46900,
       FONT_SIZE = 0x2000, FONT_STREAM_CAPACITY = FONT_SIZE + 66 };
_Static_assert(sizeof puyo_latin_rows / sizeof *puyo_latin_rows <= 64,
               "The translated font must fit the original font bank");
_Static_assert(SCRIPT_BASE + sizeof puyo_draco_script < 0x80000,
               "Host byte-feed cursors must stay inside the original cartridge");

/* Only these two words are mutable execution state. Text, glyphs and the
 * compressed stream are immutable derived tables after initialization. */
static uint32_t s_active, s_font_active;
static uint8_t s_font_stream[FONT_STREAM_CAPACITY];
static size_t s_font_size;

static void prepare_font(void)
{
    uint8_t tiles[FONT_SIZE];
    memset(tiles, 0x11, sizeof tiles);
    for (unsigned glyph = 0; glyph < sizeof puyo_latin_rows / sizeof *puyo_latin_rows; ++glyph) {
        for (unsigned y = 0; y < 16; ++y) {
            for (unsigned x = 0; x < 16; ++x) {
                unsigned tile = (glyph / 16) * 64 + (glyph % 16) * 2 + (y / 8) * 32 + x / 8;
                unsigned offset = tile * 32 + (y % 8) * 4 + (x % 8) / 2;
                unsigned shift = x & 1 ? 0 : 4;
                unsigned color = puyo_latin_rows[glyph][y] & (0x80 >> (x / 2)) ? 15 : 1;
                tiles[offset] = (uint8_t)((tiles[offset] & ~(15u << shift)) | (color << shift));
            }
        }
    }
    /* Literal blocks use the original $C82 format and its original output
     * allocation. The compressed bytes live on the host, without a RAM span. */
    size_t out = 0;
    for (size_t at = 0; at < sizeof tiles;) {
        size_t n = sizeof tiles - at;
        if (n > 127) n = 127;
        s_font_stream[out++] = (uint8_t)n;
        memcpy(s_font_stream + out, tiles + at, n);
        out += n;
        at += n;
    }
    s_font_stream[out++] = 0;
    s_font_size = out;
}

static int apply_menu(int enabled)
{
    rmod_patch patches[PUYO_MENU_DATA_PATCH_COUNT];
    size_t count = 0;
    for (size_t i = 0; i < PUYO_MENU_DATA_PATCH_COUNT; ++i) {
        const PuyoMenuDataPatch *p = &puyo_menu_data_patches[i];
        const uint8_t *target = enabled ? p->replacement : p->expected;
        const uint8_t *before = enabled ? p->expected : p->replacement;
        if (!memcmp(g_rom + p->offset, target, p->size)) continue;
        patches[count++] = (rmod_patch){"cartridge", p->offset, before, target, p->size};
    }
    return !count || genesis_mod_apply(enabled ? "puyo.localization/0.1.0-slice1/en" :
                                      "puyo.localization/0.1.0-slice1/off", patches, count);
}

static int hooks_match(void)
{
    static const struct { uint32_t pc; uint16_t opcode; } sites[] = {
        {0xC82,0x007C}, {0xCB6,0x4A02}, {0xCCE,0x1584},
        {0xE126,0x8000}, {0xE13A,0x214A}, {0xE1E4,0x214A}
    };
    for (size_t i = 0; i < sizeof sites / sizeof *sites; ++i)
        if (glue_peek16(sites[i].pc) != sites[i].opcode) return 0;
    return 1;
}

static void reset_localization(void)
{
    int requested = puyo_localization_requested();
    s_active = s_font_active = 0;
    if (requested && !hooks_match()) {
        fputs("[localization] Original text reader changed; English was not applied.\n", stderr);
        return;
    }
    /* Reset validates the original cartridge before entering its menus.
     * Restore our data first; apply English only at the later menu-font
     * upload. This also keeps a native soft reset's checksum authentic. */
    if (!apply_menu(0)) {
        fprintf(stderr, "[localization] Menu data conflict: %s\n", genesis_mod_error());
        return;
    }
    if (requested) {
        prepare_font();
        s_active = 1;
    }
    fprintf(stderr, "[localization] %s; original cartridge code retained\n",
            s_active ? "English preview: main menu and Draco scene" : "Original Japanese");
}

static int draco(void)
{
    return s_active && glue_peek8(0xFF0113) == DRACO_SCENE;
}

static int script_offset(size_t *offset)
{
    /* The native object owns the cursor, including control-handler rewinds.
     * Its bounded guest address is a host-table index, never a host pointer.
     * Original reads remain inside the original cartridge and are replaced
     * immediately after their load by the selected scene's host byte. */
    uint32_t cursor = g_cpu.A[2] & 0xFFFFFF;
    if (!draco() || cursor <= SCRIPT_BASE ||
        cursor > SCRIPT_BASE + sizeof puyo_draco_script) return 0;
    *offset = cursor - SCRIPT_BASE - 1;
    return 1;
}

int puyo_localization_instruction(uint32_t pc)
{
    size_t offset;
    if (pc == 0x200) {
        reset_localization();
    } else if (pc == 0xC82) {
        /* The original upper-font upload precedes menu construction and
         * follows the boot cartridge check. Only data is changed here. */
        if (s_active && g_cpu.A[0] == 0x61400 && !apply_menu(1)) {
            fprintf(stderr, "[localization] Menu data conflict: %s\n", genesis_mod_error());
            s_active = 0;
        }
        /* Select only this exact original font upload, not another asset
         * whose compressed source happens to be nearby in the cartridge. */
        s_font_active = draco() && g_cpu.A[0] == FONT_BASE &&
                        (g_cpu.D[0] & 0xFFFF) == 0;
    } else if ((pc == 0xCB6 || pc == 0xCCE) && s_font_active) {
        uint32_t cursor = g_cpu.A[0];
        if (cursor > FONT_BASE && cursor <= FONT_BASE + s_font_size) {
            uint8_t value = s_font_stream[cursor - FONT_BASE - 1];
            unsigned reg = pc == 0xCB6 ? 2 : 4;
            g_cpu.D[reg] = (g_cpu.D[reg] & 0xFFFFFF00) | value;
            if (pc == 0xCB6 && !value) s_font_active = 0;
        }
    } else if ((pc == 0xE126 || pc == 0xE13A) && script_offset(&offset)) {
        g_cpu.D[0] = (g_cpu.D[0] & 0xFFFFFF00) | puyo_draco_script[offset];
    } else if (pc == 0xE1E4 && script_offset(&offset) && offset >= 1) {
        /* Native $E1DC/$E1E0 have read this window's original destination.
         * Feed the corresponding host record before native creation runs. */
        glue_poke8(g_cpu.A[0] + 0x12, puyo_draco_script[offset - 1]);
        glue_poke8(g_cpu.A[0] + 0x13, puyo_draco_script[offset]);
    }
    return 0; /* Continue the original instruction and native handler. */
}

size_t puyo_localization_state_save(void *dst, size_t capacity)
{
    const uint32_t state[2] = {s_active, s_font_active};
    if (!dst) return sizeof state;
    if (capacity < sizeof state) return 0;
    memcpy(dst, state, sizeof state);
    return sizeof state;
}

int puyo_localization_state_load(const void *src, size_t size)
{
    uint32_t state[2];
    if (!src || size != sizeof state) return 0;
    memcpy(state, src, sizeof state);
    if (state[0] > 1 || state[1] > state[0]) return 0;
    /* Derived font bytes do not depend on install paths or external files. */
    if (state[0] && !s_font_size) prepare_font();
    s_active = state[0];
    s_font_active = state[1];
    return 1;
}

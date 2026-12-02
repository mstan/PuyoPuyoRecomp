/* Puyo Puyo, English USA translation v1.0 of the 1992 cartridge.
 * The supported original supplied image is 1 MiB, CRC32 6B5EBD1C.
 * Reset/IRQ dispatch, frame-counter yield and object helper addresses are
 * decoded against this revision. Original file bytes are never rewritten.
 * SRAM uses the supplied header's RA range $200001-$203FFF.
 */
#include "game_spec.h"
#include "genesis_runtime.h"

#include <stddef.h>
#include <stdint.h>

/* ---- Entry-point / interrupt dispatchers (canonical org-0 addresses) ---- */
static void puyo_call_entry_point(void) { recomp_call_addr(0x000200u); }
static void puyo_call_vblank(void)      { recomp_call_addr(0x000524u); }
static void puyo_call_hblank(void)      { recomp_call_addr(0x0006ACu); }

/* Generated-dispatch override hook (global symbol, mirrors rka_spec.c). */
const GameSpec g_game_spec = {
    .display_name           = "Puyo Puyo",
    .short_name             = "PUYO",

    /* English USA v1.0, serial GM G-4082 -00, region UEJ. */
    .expected_rom_crc32     = 0x6B5EBD1Cu,
    .expected_rom_size      = 0x100000u,   /* 1 MiB translation image */

    /* No community disasm for Puyo Puyo, so static discovery is heuristic and
     * will have holes. Run the tier-3 miss fallback always-on: a miss executes
     * correctly on the interpreter capsule and feeds floor_coverage.toml for the
     * next regen — the same posture RKA needed. */

    /* Zero overrides preserve automatic SRAM mapping from the ROM header. */

    .call_entry_point       = puyo_call_entry_point,
    .call_vblank            = puyo_call_vblank,
    .call_hblank            = puyo_call_hblank,
    .resume_main_loop_pc    = 0u,    /* main-loop PC unknown — dispatcher re-entry */
    .save_resume_pc         = NULL,
    .dispatch_main_loop_pc  = 0u,
    .call_periodic          = NULL,

    .on_post_reset          = NULL,
    .on_frame_pre           = NULL,
    .on_frame_post          = NULL,
    .on_hblank              = NULL,

    .handle_arg             = NULL,
    .arg_usage              = NULL,
    .dispatch_override      = NULL,

    .fill_frame_record      = NULL,
    .frame_record_version   = 0u,

    .commands               = NULL,
    .command_count          = 0,

};

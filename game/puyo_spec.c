/* Puyo Puyo, original Japanese 1992 cartridge, CRC32 7F26614E.
 * The original 512 KiB image is the build and launcher input.
 * The original cartridge has no battery-backed save memory.
 */
#include "game_spec.h"
#include "genesis_runtime.h"
#include "puyo_localization.h"
#include "puyo_localization_mods.h"

#include <stddef.h>
#include <stdint.h>

/* ---- Entry-point / interrupt dispatchers (canonical org-0 addresses) ---- */
static void puyo_call_entry_point(void) { recomp_call_addr(0x000200u); }
static void puyo_call_vblank(void)      { recomp_call_addr(0x000524u); }
static void puyo_call_hblank(void)      { recomp_call_addr(0x0006ACu); }

const GameSpec g_game_spec = {
    .load_settings         = puyo_localization_load_settings,
    .mods                  = puyo_localization_mods,
    .display_name           = "Puyo Puyo",
    .short_name             = "PUYO",

    /* Original Japanese cartridge, serial GM G-4082 -00, region J. */
    .expected_rom_crc32     = 0x7F26614Eu,
    .expected_rom_size      = 0x80000u,

    /* Heuristic discovery retains the shared counted interpreter fallback. */

    /* No SRAM override: this original cartridge has no save memory. */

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
    .instruction_hook       = puyo_localization_instruction,
    .rb_state_save          = puyo_localization_state_save,
    .rb_state_load          = puyo_localization_state_load,

    .fill_frame_record      = NULL,
    .frame_record_version   = 0u,

    .commands               = NULL,
    .command_count          = 0,

};

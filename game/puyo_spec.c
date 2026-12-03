/* Puyo Puyo, original Japanese 1992 cartridge, CRC32 7F26614E.
 * The original 512 KiB image is the build and launcher input. Optional
 * localization changes only the loaded image through the shared engine.
 */
#include "game_spec.h"
#include "genesis_runtime.h"
#include "image_mods.h"

#include <stddef.h>
#include <stdint.h>

/* ---- Entry-point / interrupt dispatchers (canonical org-0 addresses) ---- */
static void puyo_call_entry_point(void) { recomp_call_addr(0x000200u); }
static void puyo_call_vblank(void)      { recomp_call_addr(0x000524u); }
static void puyo_call_hblank(void)      { recomp_call_addr(0x0006ACu); }

static const GenesisImageMod puyo_image_mods[] = {{
    .id = "puyo.english",
    .name = "English localization",
    .description = "Translate menus and dialogue into English. Turn off for the original Japanese.",
    .author = "Scrambled Beans / RadioTails and the translation team",
    .patch_path = "mods/puyo.english/Puyo Puyo (English).ips",
    .patch_sha256 = "9525be3301a2938b26ade4f93343b508da323ae0ff3ce312b7a1a550172aef4e",
    .output_sha256 = "7dc0045953df45fe8486a3e6b07bc09808df2a4cc84fad2af822149125fc943f",
    .output_size = 0x100000u,
    .default_enabled = 1,
}};

const GameSpec g_game_spec = {
    .display_name           = "Puyo Puyo",
    .short_name             = "PUYO",

    /* Original Japanese cartridge, serial GM G-4082 -00, region J. */
    .expected_rom_crc32     = 0x7F26614Eu,
    .expected_rom_size      = 0x80000u,
    .image_mods             = puyo_image_mods,
    .image_mod_count        = sizeof puyo_image_mods / sizeof puyo_image_mods[0],

    /* Heuristic discovery retains the shared counted interpreter fallback. */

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

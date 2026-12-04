/* Puyo Puyo, original Japanese 1992 cartridge, CRC32 7F26614E.
 * The original 512 KiB image is the build and launcher input.
 * The original cartridge has no battery-backed save memory.
 */
#include "game_spec.h"
#include "genesis_runtime.h"
#include "puyo_localization.h"

#include <stddef.h>
#include <stdint.h>

/* ---- Entry-point / interrupt dispatchers (canonical org-0 addresses) ---- */
static void puyo_call_entry_point(void) { recomp_call_addr(0x000200u); }
static void puyo_call_vblank(void)      { recomp_call_addr(0x000524u); }
static void puyo_call_hblank(void)      { recomp_call_addr(0x0006ACu); }

/* Every mode uses the original common frame loop, not a per-screen C stack:
 * $310 BSR $32C (WaitForVint), return $314; $314..$324 dispatch the tick,
 * then $32A BRA $310. WaitForVint itself has no local stack allocation.
 * At its yield the sole outstanding call is $314 at SSP-4 = $FFFBFC. */
static int puyo_state_at_boundary(void)
{
    return (g_cpu.A[7] & 0xFFFFFFu) == 0xFFFBFCu &&
           glue_peek32(0xFFFBFCu) == 0x000314u &&
           glue_peek16(0x310u) == 0x6100u &&
           glue_peek16(0x312u) == 0x001Au &&
           glue_peek16(0x32Au) == 0x60E4u &&
           glue_peek16(0x338u) == 0x4E75u;
}

static void puyo_call_resume(uint32_t resume_pc)
{
    /* file_load(apply=1) already checked the restored boundary. Complete
     * only the original WaitForVint RTS; the cold fiber then executes the
     * original frame body and its normal back edge, without running Reset. */
    g_cpu.A[7] += 4;
    g_cpu.PC = resume_pc;
    g_rte_pending = g_split_sp_popped = 0;
    recomp_call_addr(resume_pc);
}

const GameSpec g_game_spec = {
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
    .resume_main_loop_pc    = 0x000314u, /* Original frame body after WaitForVint. */
    .save_resume_pc         = NULL,
    .call_resume            = puyo_call_resume,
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
    /* The shared pipeline fingerprints title/engine sources and compiler.
     * The localization blob is version3; legacy machine-only slots reject. */
    .state_at_boundary      = puyo_state_at_boundary,
    .state_build_id         = PUYO_STATE_BUILD_ID,
    .state_size             = puyo_localization_file_size,
    .state_save             = puyo_localization_file_save,
    .state_load             = puyo_localization_file_load,
    .rb_state_save          = puyo_localization_state_save,
    .rb_state_load          = puyo_localization_state_load,

    .fill_frame_record      = NULL,
    .frame_record_version   = 0u,

    .commands               = NULL,
    .command_count          = 0,

};

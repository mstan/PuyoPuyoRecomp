/* Ranking parity with the English reference, using native data arguments.
 * The original cartridge bytes, branch opcodes and image size are untouched. */
#include "puyo_localization_rank.h"
#include "genesis_runtime.h"
#include <recomp_mod.h>
#include <stdio.h>
#include <string.h>

#include "localization_rank.inc"

enum { ROW_NONE, ROW_ENTER, ROW_INITIALS };
enum { MODE_NONE, MODE_STORY, MODE_ENDLESS };
enum { NAME_SOURCE=0xB71E, SCORE_SOURCE=0x352, SCORE_DEST=0xFFFC04,
       SCORE_BYTES=160, OBJECT_BASE=0xFFE000, OBJECT_END=0xFFF000 };

/* Native A1 owns text cursors. All additional continuation state is numeric
 * and is included in the title's normal rollback/save-state image. */
typedef struct PuyoRankState {
    uint32_t enabled, row, row_owner, mode, mode_owner, wrap_destination;
} PuyoRankState;
static PuyoRankState s_state;
static char s_error[192];
_Static_assert(sizeof(PuyoRankState)==6*sizeof(uint32_t), "Pointer-free rank state");

static int object_address(uint32_t address)
{
    return address>=OBJECT_BASE && address<OBJECT_END && !(address&0x3F);
}

static void failed(const char *reason)
{
    snprintf(s_error,sizeof s_error,"%s",reason);
    memset(&s_state,0,sizeof s_state);
}

int puyo_rank_preflight(char *error, size_t capacity)
{
    static const struct { uint32_t pc; uint16_t word; } sites[] = {
        {0x33A,0x43F9},{0x340,0x45F9},{0x346,0x303C},{0x348,0x0027},
        {0x34A,0x24D9},{0x34C,0x51C8},
        {0xB5D2,0x0645},{0xB5D4,0x0606},{0xB5D6,0x43F9},
        {0xB5F0,0x3A00},{0xB5F2,0x0645},{0xB5F4,0x0702},{0xB5F6,0x43F9},
        {0xB65A,0x0C30},{0xB65C,0x001B},{0xB660,0x6500},
        {0xB67A,0x11BC},{0xB67C,0x001A},{0xB680,0x4228},
        {0xB778,0x103C},{0xB77A,0x001C},{0xB77C,0x4E75},
        {0xB792,0x1019},{0xB794,0x6B00},
        {0xB7CE,0x0C01},{0xB7D0,0x00B6},{0xB7D2,0x6600},
        {0xB8E0,0x0C30},{0xB8E2,0x001C},{0xB8E6,0x6500},
        {0xB900,0x11BC},{0xB902,0x001C},{0xB906,0x4228},
        {0xBC4E,0x3A3C},{0xBC50,0xD918},{0xBC52,0x6100},
        {0xBD96,0x1019},{0xBD98,0x6B00},
        {0xBDAE,0x323C},{0xBDB0,0xA000},{0xBDB2,0x6000}
    };
    const char *reason=NULL;
    for (size_t i=0; i<sizeof sites/sizeof *sites; ++i)
        if (glue_peek16(sites[i].pc)!=sites[i].word) {
            reason="The ranking reader was changed; original Japanese is selected.";
            goto done;
        }
    if (glue_peek32(0x33C)!=SCORE_SOURCE || glue_peek32(0x342)!=SCORE_DEST ||
        glue_peek32(0xB5D8)!=0xB718 || glue_peek32(0xB5F8)!=NAME_SOURCE ||
        glue_peek32(0xBD62)!=0xBD6A || glue_peek32(0xBD66)!=0xBD74) {
        reason="The ranking data conflicts with another cartridge edit; Japanese is selected.";
        goto done;
    }
    for (size_t i=0; i<sizeof rank_guards/sizeof *rank_guards; ++i) {
        uint8_t hash[32];
        if (!rmod_sha256_bytes(g_rom+rank_guards[i].source,rank_guards[i].size,hash) ||
            memcmp(hash,rank_guards[i].hash,sizeof hash)) {
            reason="The ranking data conflicts with another cartridge edit; Japanese is selected.";
            goto done;
        }
    }
done:
    if (error && capacity) snprintf(error,capacity,"%s",reason ? reason : "");
    return !reason;
}

void puyo_rank_reset(int enabled)
{
    memset(&s_state,0,sizeof s_state);
    s_state.enabled=enabled!=0;s_error[0]=0;
}

static void move_flags(uint32_t value, uint32_t sign)
{
    unsigned flags=(!value ? SR_Z : 0) | (value&sign ? SR_N : 0);
    g_cpu.SR=(uint16_t)((g_cpu.SR&~0x0Fu)|flags); /* MOVE preserves X. */
}

static void move_byte(unsigned reg, uint8_t value)
{
    g_cpu.D[reg]=(g_cpu.D[reg]&0xFFFFFF00u)|value;
    move_flags(value,0x80);
}

static void compare_byte(uint8_t value, uint8_t source)
{
    uint8_t result=(uint8_t)(value-source);
    unsigned flags=(!result ? SR_Z : 0) | (result&0x80 ? SR_N : 0);
    if (((value^source)&(value^result)&0x80)!=0) flags|=SR_V;
    if (value<source) flags|=SR_C;
    g_cpu.SR=(uint16_t)((g_cpu.SR&~0x0Fu)|flags);
}

static void row_position(uint16_t offset)
{
    uint16_t base=(uint16_t)g_cpu.D[0], result=(uint16_t)(base+offset);
    unsigned flags=(!result ? SR_Z : 0) | (result&0x8000 ? SR_N : 0);
    if ((~(base^offset)&(base^result)&0x8000)!=0) flags|=SR_V;
    if ((uint32_t)base+offset>0xFFFF) flags|=SR_C|SR_X;
    g_cpu.D[5]=(g_cpu.D[5]&0xFFFF0000u)|result;
    g_cpu.SR=(uint16_t)((g_cpu.SR&~0x1Fu)|flags);
}

static void extra_prompt_row(void)
{
    M68KState saved=g_cpu;
    int saved_return=g_rte_pending, saved_split=g_split_sp_popped;
    uint32_t saved_row=s_state.row, saved_owner=s_state.row_owner;
    s_state.row=ROW_ENTER;s_state.row_owner=g_cpu.A[0]&0xFFFFFF;
    row_position(0x0600);
    g_cpu.A[1]=NAME_SOURCE;
    g_rte_pending=g_split_sp_popped=0;
    /* $B792 follows the RTS at $B790; original BSRs at $B5DC and $B5FC
     * both enter here. The native dispatcher owns the nested continuation
     * frame; no guest return/stack slot is added. */
    recomp_call_addr(0xB792);
    g_cpu=saved;
    g_rte_pending=saved_return;g_split_sp_popped=saved_split;
    s_state.row=saved_row;s_state.row_owner=saved_owner;
}

static void row_byte(void)
{
    if (!s_state.row || s_state.row_owner!=(g_cpu.A[0]&0xFFFFFF)) return;
    const uint8_t *bytes=s_state.row==ROW_ENTER ? rank_enter_your : rank_initials;
    size_t size=s_state.row==ROW_ENTER ? sizeof rank_enter_your : sizeof rank_initials;
    uint32_t cursor=g_cpu.A[1]&0xFFFFFF;
    if (cursor<=NAME_SOURCE || cursor>NAME_SOURCE+size) {
        failed("The English ranking text could not be displayed; Japanese is selected.");
        return;
    }
    uint8_t value=bytes[cursor-NAME_SOURCE-1];
    move_byte(0,value);
    if (value==0xFF) s_state.row=s_state.row_owner=0;
}

static void default_initials(void)
{
    uint32_t source=(g_cpu.A[1]-4)&0xFFFFFF;
    uint32_t destination=(g_cpu.A[2]-4)&0xFFFFFF;
    if (source<SCORE_SOURCE || source>=SCORE_SOURCE+SCORE_BYTES ||
        (source-SCORE_SOURCE)%4 || destination!=SCORE_DEST+source-SCORE_SOURCE) {
        failed("The English default initials could not be prepared; Japanese is selected.");
        return;
    }
    uint32_t value=glue_peek32(source), offset=source-SCORE_SOURCE;
    if (glue_peek32(destination)!=value) {
        failed("The default initials conflict with another change; Japanese is selected.");
        return;
    }
    for (size_t i=0; i<sizeof rank_default_initial_xor/sizeof *rank_default_initial_xor; ++i) {
        uint32_t at=rank_default_initial_xor[i].offset;
        if (at>=offset && at<offset+4)
            value^=(uint32_t)rank_default_initial_xor[i].bits<<((3-(at-offset))*8);
    }
    if (value!=glue_peek32(destination)) glue_poke32(destination,value);
    move_flags(value,0x80000000u); /* Match the native MOVE.L, not a host store. */
}

static void remember_wrap(void)
{
    uint32_t owner=g_cpu.A[0]&0xFFFFFF;
    int16_t index=(int16_t)g_cpu.D[0];
    if (!object_address(owner) || index<0 || index>=3) {
        failed("The English initials could not be selected; Japanese is selected.");
        return;
    }
    s_state.wrap_destination=owner+0x12+(unsigned)index;
}

static void finish_wrap(uint8_t original_value)
{
    if (!s_state.wrap_destination) return;
    uint32_t current=(g_cpu.A[0]+0x12+(int16_t)g_cpu.D[0])&0xFFFFFF;
    if (s_state.wrap_destination!=current || glue_peek8(current)!=original_value) {
        failed("The initials selection conflicts with another change; Japanese is selected.");
        return;
    }
    glue_poke8(s_state.wrap_destination,27);
    s_state.wrap_destination=0;
    move_flags(27,0x80);
}

static void mode_begin(void)
{
    if (s_state.mode) return;
    uint32_t source=g_cpu.A[1]&0xFFFFFF;
    if (source==0xBD6A || source==0xBD74) {
        s_state.mode=source==0xBD6A ? MODE_STORY : MODE_ENDLESS;
        s_state.mode_owner=g_cpu.A[0]&0xFFFFFF;
    }
}

static void mode_byte(void)
{
    if (!s_state.mode || s_state.mode_owner!=(g_cpu.A[0]&0xFFFFFF)) return;
    uint32_t source=s_state.mode==MODE_STORY ? 0xBD6A : 0xBD74;
    const uint8_t *bytes=s_state.mode==MODE_STORY ? rank_story_mode : rank_endless_mode;
    size_t size=s_state.mode==MODE_STORY ? sizeof rank_story_mode : sizeof rank_endless_mode;
    uint32_t cursor=g_cpu.A[1]&0xFFFFFF;
    if (cursor<=source || cursor>source+size) {
        failed("The English mode label could not be displayed; Japanese is selected.");
        return;
    }
    uint8_t value=bytes[cursor-source-1];
    move_byte(0,value);
    if (value==0xFF) s_state.mode=s_state.mode_owner=0;
}

int puyo_rank_instruction(uint32_t pc)
{
    if (!s_state.enabled) return 0;
    switch (pc) {
    case 0x34C: default_initials(); break;
    case 0xB5D6: row_position(0x0A06); break; /* Original RANK text is unchanged. */
    case 0xB5F0: extra_prompt_row(); break;
    case 0xB5F6:
        row_position(0x0706);
        s_state.row=ROW_INITIALS;s_state.row_owner=g_cpu.A[0]&0xFFFFFF;
        break;
    case 0xB794: row_byte(); break;
    case 0xB660:
        /* Original BCS(<27) becomes the reference's BLS(<=27) through its
         * data comparison result. The following native CLR replaces NZVC. */
        compare_byte(glue_peek8(g_cpu.A[0]+0x12+(int16_t)g_cpu.D[0]),28);
        break;
    case 0xB67A: case 0xB900: remember_wrap(); break;
    case 0xB680: finish_wrap(26); break;
    case 0xB906: finish_wrap(28); break;
    case 0xB77C: move_byte(0,0x1F); break; /* Moved animated empty initial. */
    case 0xB7D2: compare_byte((uint8_t)g_cpu.D[1],0xBC); break;
    case 0xBC52:
        g_cpu.D[5]=(g_cpu.D[5]&0xFFFF0000u)|0xD910;
        move_flags(0xD910,0x8000);break;
    case 0xBD96: mode_begin(); break;
    case 0xBD98: mode_byte(); break;
    case 0xBDB2:
        if (s_state.mode && s_state.mode_owner==(g_cpu.A[0]&0xFFFFFF)) {
            g_cpu.D[1]=(g_cpu.D[1]&0xFFFF0000u)|0xA400;
            move_flags(0xA400,0x8000);
        }
        break;
    }
    return 0; /* Continue every original native instruction. */
}

const char *puyo_rank_error(void) { return s_error; }

size_t puyo_rank_state_save(void *dst, size_t capacity)
{
    if (!dst) return sizeof s_state;
    if (capacity<sizeof s_state) return 0;
    memcpy(dst,&s_state,sizeof s_state);return sizeof s_state;
}

int puyo_rank_state_validate(const void *src, size_t size)
{
    PuyoRankState next;
    if (!src || size!=sizeof next) return 0;
    memcpy(&next,src,sizeof next);
    if (next.enabled>1 || next.row>ROW_INITIALS || next.mode>MODE_ENDLESS ||
        (!next.enabled && (next.row || next.row_owner || next.mode || next.mode_owner ||
                           next.wrap_destination)) ||
        (!next.row && next.row_owner) || (!next.mode && next.mode_owner) ||
        (next.row && !object_address(next.row_owner)) ||
        (next.mode && !object_address(next.mode_owner)) ||
        (next.wrap_destination &&
         (next.wrap_destination<OBJECT_BASE+0x12 || next.wrap_destination>=OBJECT_END ||
          ((next.wrap_destination-OBJECT_BASE)&0x3F)<0x12 ||
          ((next.wrap_destination-OBJECT_BASE)&0x3F)>0x14))) return 0;
    return 1;
}

int puyo_rank_state_load(const void *src, size_t size)
{
    if (!puyo_rank_state_validate(src, size)) return 0;
    memcpy(&s_state, src, sizeof s_state);
    return 1;
}

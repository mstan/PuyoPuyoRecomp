/* English scene, lesson, tutorial and ending text. Host data feeds the
 * original native readers, decompressor and tile writers. The original
 * cartridge and its 68000 instructions stay unchanged. See translations/.
 */
#include "puyo_localization_story.h"
#include "genesis_runtime.h"
#include <recomp_mod.h>
#include <stdio.h>
#include <string.h>

typedef struct PuyoStoryCopy {
    uint32_t offset, source, size;
    uint8_t hash[32];
} PuyoStoryCopy;

typedef struct PuyoSceneData {
    uint32_t source, font_source;
    const uint8_t *glyphs;
    size_t glyph_count;
    const uint8_t *bytes;
    size_t size, original_size;
    uint8_t original_hash[32];
    const PuyoStoryCopy *copies;
    size_t copy_count;
    uint8_t target_hash[32];
} PuyoSceneData;

typedef struct PuyoTextData {
    uint32_t source;
    const uint8_t *bytes;
    size_t size;
    const uint8_t (*pairs)[2];
    size_t pair_count, font_bytes, original_size;
    uint8_t original_hash[32];
} PuyoTextData;

typedef struct PuyoFontGuard {
    uint32_t source;
    size_t size;
    uint8_t hash[32];
} PuyoFontGuard;

#include "localization_story_all.inc"

enum {
    STORY_FONT_BYTES = 0x2000,
    STORY_SCRIPT_CAPACITY = 1024,
    TUTORIAL_FONT_BYTES = 0x3600,
    ENDING_FONT_BYTES = 0x1600,
    STREAM_CAPACITY = TUTORIAL_FONT_BYTES + (TUTORIAL_FONT_BYTES + 126) / 127 + 1,
    FONT_NONE = 0, FONT_SCENE = 1, FONT_TEXT = 2, FONT_TUTORIAL_EMPTY = 3,
    ENDING_FONT_SIGNATURE = 0x100,
    OBJECT_BASE = 0xFFE000, OBJECT_STRIDE = 0x40, OBJECT_COUNT = 64,
    ORIGINAL_TUTORIAL_FONT = 0x62088
};

/* All mutable simulation state is pointer-free and travels with the normal
 * rollback image. Fonts/streams are deterministic caches of committed data.
 * The native object itself owns every text cursor; none lives on the host. */
typedef struct PuyoStoryState {
    uint32_t enabled;
    uint32_t font_kind, font_record, font_source;
    uint32_t forced_text;          /* text id + 1 until its native C82 entry */
    uint32_t loaded_text_font;
    uint32_t text_objects[OBJECT_COUNT]; /* text id + 1 by native object slot */
} PuyoStoryState;

static PuyoStoryState s_state;
/* English templates contain placeholders where native control/geometry
 * spans are unchanged. Those bytes are read from the player's original. */
static uint8_t s_scene_scripts[17][STORY_SCRIPT_CAPACITY];
static int s_prepared;
static uint8_t s_font[TUTORIAL_FONT_BYTES], s_stream[STREAM_CAPACITY];
static size_t s_stream_size;
static char s_error[192];

_Static_assert(STORY_FONT_BYTES == 64 * 4 * 32, "Original story font allocation");
_Static_assert(ENDING_FONT_BYTES == 44 * 4 * 32, "Ending font fits below VRAM 8000");
_Static_assert(TUTORIAL_FONT_BYTES == 108 * 4 * 32, "Tutorial font fits below VRAM A000");
_Static_assert(sizeof(PuyoStoryState)==70*sizeof(uint32_t), "Pointer-free deterministic state");

static int original_bytes_match(uint32_t source, size_t size, const uint8_t hash[32])
{
    uint8_t actual[32];
    return source < 0x80000 && size <= 0x80000 - source &&
           rmod_sha256_bytes(g_rom + source, size, actual) && !memcmp(actual, hash, 32);
}

int puyo_story_preflight(char *error, size_t capacity)
{
    static const struct { uint32_t pc; uint16_t word; } sites[] = {
        {0xC82,0x007C}, {0xCB6,0x4A02}, {0xCCE,0x1584},
        {0xE126,0x8000}, {0xE13A,0x214A}, {0xE1E4,0x214A},
        {0xD258,0x2348}, {0xD298,0x6700}, {0xD2BA,0x2149}
    };
    const char *reason = NULL;
    s_prepared = 0;
    for (size_t i=0; i<sizeof sites/sizeof *sites; ++i)
        if (glue_peek16(sites[i].pc) != sites[i].word) {
            reason = "The text reader was changed; original Japanese is selected.";
            goto done;
        }
    for (unsigned i=0; i<17; ++i) {
        const PuyoSceneData *p=&puyo_scenes[i];
        if (p->glyph_count>64 || p->size>STORY_SCRIPT_CAPACITY ||
            p->source>=0x80000 || p->size>0x80000-p->source) {
            reason = "The English story data does not fit this cartridge; Japanese is selected.";
            goto done;
        }
        if (glue_peek32(0xE3CC+i*4) != p->source ||
            glue_peek32(0x9548+i*4) != p->font_source ||
            !original_bytes_match(p->source,p->original_size,p->original_hash)) {
            reason = "The story text conflicts with another cartridge edit; Japanese is selected.";
            goto done;
        }
        memcpy(s_scene_scripts[i],p->bytes,p->size);
        for (size_t j=0;j<p->copy_count;++j) {
            const PuyoStoryCopy *copy=&p->copies[j];
            if (copy->offset>p->size || copy->size>p->size-copy->offset ||
                copy->source<p->source || copy->source-p->source>p->original_size ||
                copy->size>p->original_size-(copy->source-p->source) ||
                !original_bytes_match(copy->source,copy->size,copy->hash)) {
                reason = "The original story controls changed; Japanese is selected.";
                goto done;
            }
            memcpy(s_scene_scripts[i]+copy->offset,g_rom+copy->source,copy->size);
        }
        uint8_t target_hash[32];
        if (!rmod_sha256_bytes(s_scene_scripts[i],p->size,target_hash) ||
            memcmp(target_hash,p->target_hash,sizeof target_hash)) {
            reason = "The English story data could not be prepared; Japanese is selected.";
            goto done;
        }
    }
    for (unsigned i=5; i<23; ++i) {
        const PuyoTextData *p=&puyo_text_records[i];
        if (!p->bytes) continue; /* The original null entry remains null. */
        size_t limit=i==5 || i==6 ? ENDING_FONT_BYTES : TUTORIAL_FONT_BYTES;
        if (p->font_bytes!=limit || p->pair_count>limit/(4u*32u) ||
            p->source>=0x80000 || p->size>0x80000-p->source) {
            reason = "The English lesson data does not fit this cartridge; Japanese is selected.";
            goto done;
        }
        if (glue_peek32(0xD34A+i*4) != p->source ||
            !original_bytes_match(p->source,p->original_size,p->original_hash)) {
            reason = "The lesson text conflicts with another cartridge edit; Japanese is selected.";
            goto done;
        }
    }
    for (size_t i=0; i<sizeof puyo_font_guards/sizeof *puyo_font_guards; ++i) {
        const PuyoFontGuard *p=&puyo_font_guards[i];
        if (!original_bytes_match(p->source,p->size,p->hash)) {
            reason = "The text font conflicts with another cartridge edit; Japanese is selected.";
            goto done;
        }
    }
done:
    s_prepared = !reason;
    if (error && capacity) snprintf(error,capacity,"%s",reason ? reason : "");
    return !reason;
}

void puyo_story_reset(int enabled)
{
    memset(&s_state,0,sizeof s_state);
    s_state.enabled=enabled!=0;
    s_stream_size=0;
    s_error[0]=0;
}

static void encode_font(size_t size)
{
    size_t out=0;
    for (size_t at=0; at<size;) {
        size_t count=size-at;
        if (count>127) count=127;
        s_stream[out++]=(uint8_t)count;
        memcpy(s_stream+out,s_font+at,count);
        out+=count;at+=count;
    }
    s_stream[out++]=0;
    s_stream_size=out;
}

static void put_pixel(unsigned tile, unsigned x, unsigned y, unsigned color)
{
    size_t at=tile*32u+y*4u+x/2u;
    unsigned shift=x&1u ? 0u : 4u;
    s_font[at]=(uint8_t)((s_font[at]&~(15u<<shift))|(color<<shift));
}

static void prepare_scene_font(unsigned scene)
{
    const PuyoSceneData *p=&puyo_scenes[scene];
    memset(s_font,0x11,STORY_FONT_BYTES);
    for (unsigned cell=0; cell<p->glyph_count; ++cell)
        for (unsigned y=0; y<16; ++y)
            for (unsigned x=0; x<16; ++x) {
                unsigned tile=(cell/16)*64+(cell%16)*2+(y/8)*32+x/8;
                unsigned color=puyo_story_latin_rows[p->glyphs[cell]][y]&(0x80u>>(x/2)) ? 15u : 1u;
                put_pixel(tile,x%8,y%8,color);
            }
    encode_font(STORY_FONT_BYTES);
}

static void prepare_text_font(unsigned identity)
{
    const PuyoTextData *p=&puyo_text_records[identity];
    memset(s_font,0,p->font_bytes);
    for (unsigned cell=0; cell<p->pair_count; ++cell)
        for (unsigned y=0; y<16; ++y)
            for (unsigned x=0; x<16; ++x) {
                unsigned glyph=p->pairs[cell][x/8];
                unsigned tile=cell*4+(y/8)*2+x/8;
                unsigned color=puyo_tutorial_latin_rows[glyph][y]&(0x80u>>(x%8)) ? 15u : 0u;
                put_pixel(tile,x%8,y%8,color);
            }
    /* The original bank is the bound; only referenced dense cells need an
     * upload. Cell zero is always the blank pair used by native clearing. */
    encode_font(p->pair_count*4u*32u);
}

static int object_slot(uint32_t address)
{
    address &= 0xFFFFFF;
    if (address<OBJECT_BASE || address>=OBJECT_BASE+OBJECT_COUNT*OBJECT_STRIDE ||
        (address-OBJECT_BASE)%OBJECT_STRIDE) return -1;
    return (int)((address-OBJECT_BASE)/OBJECT_STRIDE);
}

static int text_data(unsigned identity, uint32_t *source, const uint8_t **bytes, size_t *size)
{
    if (identity<23 && puyo_text_records[identity].bytes) {
        const PuyoTextData *p=&puyo_text_records[identity];
        *source=p->source;*bytes=p->bytes;*size=p->size;return 1;
    }
    return 0;
}

static void bind_text_object(void)
{
    int slot=object_slot(g_cpu.A[1]);
    if (slot<0) return;
    s_state.text_objects[slot]=0;
    unsigned offset=g_cpu.D[0]&0xFFFF;
    if (offset%4 || offset/4>=23) return;
    unsigned identity=offset/4;
    uint32_t source;const uint8_t *bytes;size_t size;
    if (text_data(identity,&source,&bytes,&size) &&
        glue_peek32(g_cpu.A[1]+0x32)==source)
        s_state.text_objects[slot]=identity+1;
}

static int current_text(unsigned *identity, uint32_t *source, const uint8_t **bytes, size_t *size)
{
    int slot=object_slot(g_cpu.A[0]);
    if (slot<0 || !s_state.text_objects[slot]) return 0;
    *identity=s_state.text_objects[slot]-1;
    return text_data(*identity,source,bytes,size);
}

static void load_text_font(unsigned identity)
{
    if (identity>=23 || !puyo_text_records[identity].pair_count) return;
    unsigned signature=identity==5 || identity==6 ? ENDING_FONT_SIGNATURE : identity+1;
    if (s_state.loaded_text_font==signature) return;

    /* D258's native allocator (2AB0/2A54) owns FFE000..FFEFFF. The original
     * decompressor uses FF0000..FF0103, so it cannot overwrite that object
     * or its parent. Reload only at the first glyph, AFTER the original
     * tutorial's TextStart clear. Endings share one pair bank for captions
     * intentionally retained across their two scripts. */
    M68KState saved=g_cpu;
    int saved_return=g_rte_pending, saved_split=g_split_sp_popped;
    prepare_text_font(identity);
    s_state.forced_text=identity+1;
    g_cpu.A[0]=ORIGINAL_TUTORIAL_FONT;
    g_cpu.D[0]=(g_cpu.D[0]&0xFFFF0000u)|0x6A00u;
    g_rte_pending=g_split_sp_popped=0;
    /* The native dispatcher owns a nested continuation frame and C82 is a
     * leaf with an ordinary native RTS. No guest stack/return slot is added. */
    recomp_call_addr(0xC82);
    g_cpu=saved;
    g_rte_pending=saved_return;g_split_sp_popped=saved_split;
    s_state.forced_text=0;
    s_state.loaded_text_font=signature;
}

static void classify_text_word(uint16_t word)
{
    /* Native D292 compares the high byte in the original source, rather
     * than D0. Recreate that CMPI.B result before native D298's BEQ. */
    uint8_t source=(uint8_t)(word>>8), result=(uint8_t)(source-0xFFu);
    uint16_t flags=0;
    if (!result) flags|=SR_Z;
    if (result&0x80) flags|=SR_N;
    if (((source^0xFFu)&(source^result)&0x80u)!=0) flags|=SR_V;
    if (source<0xFFu) flags|=SR_C;
    g_cpu.SR=(uint16_t)((g_cpu.SR&~0x0Fu)|flags);
}

int puyo_story_instruction(uint32_t pc)
{
    if (!s_state.enabled) return 0;
    if (pc==0xC82) {
        s_state.font_kind=FONT_NONE;
        if (s_state.forced_text && g_cpu.A[0]==ORIGINAL_TUTORIAL_FONT &&
            (g_cpu.D[0]&0xFFFF)==0x6A00) {
            unsigned identity=s_state.forced_text-1;
            /* Consume the request now. C82 may service a pending interrupt
             * after its final unmask; an unrelated later upload must not
             * inherit our forced source once this stream has ended. */
            s_state.forced_text=0;
            s_state.font_kind=FONT_TEXT;s_state.font_record=identity;
            s_state.font_source=ORIGINAL_TUTORIAL_FONT;
        } else {
            s_state.loaded_text_font=0;
            unsigned scene=glue_peek8(0xFF0113);
            if (g_cpu.A[0]==ORIGINAL_TUTORIAL_FONT && (g_cpu.D[0]&0xFFFF)==0x6600) {
                /* Match the reference font start while preserving its lower
                 * graphics prefix and the battle font at A000. The first
                 * text glyph replaces this blank bank with its pair font. */
                memset(s_font,0,TUTORIAL_FONT_BYTES);
                encode_font(TUTORIAL_FONT_BYTES);
                g_cpu.D[0]=(g_cpu.D[0]&0xFFFF0000u)|0x6A00u;
                s_state.font_kind=FONT_TUTORIAL_EMPTY;s_state.font_record=0;
                s_state.font_source=ORIGINAL_TUTORIAL_FONT;
            } else if (scene<17 && g_cpu.A[0]==puyo_scenes[scene].font_source &&
                (g_cpu.D[0]&0xFFFF)==0) {
                prepare_scene_font(scene);
                s_state.font_kind=FONT_SCENE;s_state.font_record=scene;
                s_state.font_source=puyo_scenes[scene].font_source;
            }
        }
    } else if ((pc==0xCB6 || pc==0xCCE) && s_state.font_kind) {
        uint32_t cursor=g_cpu.A[0];
        if (cursor>s_state.font_source && cursor<=s_state.font_source+s_stream_size) {
            uint8_t value=s_stream[cursor-s_state.font_source-1];
            unsigned reg=pc==0xCB6 ? 2u : 4u;
            g_cpu.D[reg]=(g_cpu.D[reg]&0xFFFFFF00u)|value;
            if (pc==0xCB6 && !value) s_state.font_kind=FONT_NONE;
        }
    } else if (pc==0xE126 || pc==0xE13A || pc==0xE1E4) {
        unsigned scene=glue_peek8(0xFF0113);
        if (scene<17) {
            const PuyoSceneData *p=&puyo_scenes[scene];
            uint32_t cursor=g_cpu.A[2]&0xFFFFFF;
            if (cursor>p->source && cursor<=p->source+p->size) {
                size_t offset=cursor-p->source-1;
                if (pc==0xE1E4 && offset) {
                    glue_poke8(g_cpu.A[0]+0x12,s_scene_scripts[scene][offset-1]);
                    glue_poke8(g_cpu.A[0]+0x13,s_scene_scripts[scene][offset]);
                } else if (pc!=0xE1E4)
                    g_cpu.D[0]=(g_cpu.D[0]&0xFFFFFF00u)|s_scene_scripts[scene][offset];
            }
        }
    } else if (pc==0xD258) {
        bind_text_object();
    } else if (pc==0xD298 || pc==0xD2BA) {
        unsigned identity;uint32_t source;const uint8_t *bytes;size_t size;
        if (current_text(&identity,&source,&bytes,&size)) {
            uint32_t cursor=g_cpu.A[1]&0xFFFFFF;
            if (cursor>=source+2 && cursor<=source+size) {
                size_t offset=cursor-source-2;
                if (offset+1<size) {
                    uint16_t word=(uint16_t)((bytes[offset]<<8)|bytes[offset+1]);
                    if (pc==0xD298) {
                        if ((word>>8)!=0xFF) load_text_font(identity);
                        g_cpu.D[0]=(g_cpu.D[0]&0xFFFF0000u)|word;
                        classify_text_word(word);
                    } else g_cpu.D[1]=(g_cpu.D[1]&0xFFFF0000u)|word;
                }
            }
        }
    }
    return 0;
}

int puyo_story_upload_active(void)
{
    return s_state.enabled && (s_state.forced_text || s_state.font_kind);
}

const char *puyo_story_error(void) { return s_error; }

size_t puyo_story_state_save(void *dst, size_t capacity)
{
    if (!dst) return sizeof s_state;
    if (capacity<sizeof s_state) return 0;
    memcpy(dst,&s_state,sizeof s_state);return sizeof s_state;
}

int puyo_story_state_validate(const void *src, size_t size)
{
    PuyoStoryState next;
    if (!src || size!=sizeof next) return 0;
    memcpy(&next,src,sizeof next);
    if (next.enabled>1 || next.font_kind>FONT_TUTORIAL_EMPTY || next.forced_text>23 ||
        (next.font_kind==FONT_SCENE && next.font_record>=17) ||
        (next.font_kind==FONT_TEXT && (next.font_record>=23 ||
         !puyo_text_records[next.font_record].pair_count))) return 0;
    if ((!next.enabled && (next.font_kind || next.forced_text)) ||
        (next.font_kind==FONT_SCENE &&
         next.font_source!=puyo_scenes[next.font_record].font_source) ||
        ((next.font_kind==FONT_TEXT || next.font_kind==FONT_TUTORIAL_EMPTY) &&
         next.font_source!=ORIGINAL_TUTORIAL_FONT)) return 0;
    if (next.loaded_text_font && next.loaded_text_font!=ENDING_FONT_SIGNATURE) {
        unsigned identity=next.loaded_text_font-1;
        if (identity>=23 || !puyo_text_records[identity].pair_count ||
            puyo_text_records[identity].font_bytes!=TUTORIAL_FONT_BYTES) return 0;
    }
    for (unsigned i=0;i<OBJECT_COUNT;++i)
        if (next.text_objects[i]) {
            unsigned identity=next.text_objects[i]-1;
            uint32_t source;const uint8_t *bytes;size_t bytes_size;
            if (identity>=23 || !text_data(identity,&source,&bytes,&bytes_size)) return 0;
        }
    if (next.forced_text && !puyo_text_records[next.forced_text-1].pair_count) return 0;
    return 1;
}

int puyo_story_state_load(const void *src, size_t size)
{
    PuyoStoryState next;
    if (!puyo_story_state_validate(src, size)) return 0;
    memcpy(&next, src, sizeof next);
    if (next.enabled && !s_prepared && !puyo_story_preflight(s_error,sizeof s_error)) return 0;
    s_state=next;
    if (next.font_kind==FONT_SCENE) prepare_scene_font(next.font_record);
    else if (next.font_kind==FONT_TEXT) prepare_text_font(next.font_record);
    else if (next.font_kind==FONT_TUTORIAL_EMPTY) {
        memset(s_font,0,TUTORIAL_FONT_BYTES);encode_font(TUTORIAL_FONT_BYTES);
    }
    else if (next.forced_text) prepare_text_font(next.forced_text-1);
    return 1;
}

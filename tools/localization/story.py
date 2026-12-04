"""Original-geometry English story/tutorial authoring from V1.1 data.

DRACO_PAGINATION preserves the authored 16x16 pagination. It contains English
mod script data already present in the runtime table, never Japanese bytes.
All other scene wording and all glyph shapes are derived from the reference.
"""
from pathlib import Path
from collections import defaultdict
import re
import struct
import hashlib
import json
from .common import check_images, decode, original_copies

DRACO_PAGINATION = bytes.fromhex(
    "83028194d8b485030d1a1f8306871e14111c830687110183048281b9d5a48501"
    "081200221a1f86210e19190e0013111e1b0e1d1e001811038303830687221a1f"
    "02171786140e2011001e1a860f111d1e0018118306871519000e86101a191e11"
    "1d1e018500830682812ad704840a0700101a191e111d1e06898301000d04221a"
    "1f830687100e19021e8618110e1905050583018306870e000f110e1f1e228610"
    "1a191e111d1e0106840b83048281acd718850208001d11110505058683020d1a"
    "1f001e14151916830687221a1f00100e1986101a181b111e1183018306870e13"
    "0e15191d1e001822860f110e1f1e2205050583028281b9d5a48504090a000c07"
    "0d010101830485010b14151d00211517170f11001a1911830687141117178689"
    "8302001a12000e861b1f221a830687101a191e111d1e0185008304828000"
)

def generate(original: bytes, reference: bytes, output_dir: Path):
    check_images(original, reference)
    (output_dir / "game").mkdir(parents=True, exist_ok=True)
    JAPANESE, ENGLISH = original, reference
    u32 = lambda data, at: struct.unpack_from('>I', data, at)[0]
    u16 = lambda data, at: struct.unpack_from('>H', data, at)[0]

    def original_story_size(source):
        at=source
        while True:
            token=JAPANESE[at];at+=1
            if token==0x80:return at-source
            if token==0x81:at+=3
            elif token in (0x83,0x84,0x85):at+=1

    def original_text_size(source):
        at=source
        while True:
            word=u16(JAPANESE,at);at+=2
            if word==0xff00:return at-source
            if word>>8==255:at+=2

    def compressed_size(source):
        at=source
        while True:
            token=JAPANESE[at];at+=1
            if not token:return at-source
            at+=1 if token&128 else token

    NAMES = ['Lesson 1','Stage 2','Stage 7','Stage 1','Lesson 2','Stage 8',
             'Stage 5','Stage 4','Stage 9','Stage 10','Stage 11','Stage 12',
             'Stage 13','Lesson 3','Stage 3','Stage 6','Lesson End']

    def story_tokens(data, source, english):
        result = []
        at = source
        while True:
            value = data[at]; at += 1
            if value < 128:
                result.append(('glyph', value))
            elif value == 0x80:
                result.append(('end',)); break
            elif value == 0x81:
                if english:
                    packed, speaker = data[at:at+2]
                    destination = u16(data, at+2); at += 4
                    result.append(('frame', packed & 31, packed >> 5, speaker, destination))
                else:
                    packed = data[at]; destination = u16(data, at+1); at += 3
                    result.append(('frame', packed, destination))
            elif value in (0x83,0x84,0x85):
                result.append((value, data[at])); at += 1
            elif value in (0x82,0x86,0x87,0x89):
                result.append((value,))
            else:
                raise ValueError((hex(source), hex(at-1), hex(value)))
        return result

    def story_character(code):
        if code == 0: return ' '
        if 1 <= code <= 10: return chr(code + 47)
        if 16 <= code <= 41 or 48 <= code <= 73: return chr(code + 49)
        return {80:'é',96:'.',97:',',98:"'",99:'-',100:'?',101:'!',102:'“',103:'”'}[code]

    class StoryBuilder:
        def __init__(self, glyphs):
            self.glyphs = glyphs; self.out=[]; self.width=self.height=self.col=self.row=0
        def emit(self,*values): self.out.extend(values)
        def page(self): self.emit(0x83,6,0x87); self.col=self.row=0
        def newline(self):
            if self.row >= self.height: self.page()
            elif self.col:
                if self.row + 1 >= self.height: self.page()
                else: self.emit(0x86); self.col=0; self.row+=1
        def glyph(self, code):
            if self.row >= self.height: self.page()
            self.emit(self.glyphs.index(code)); self.col+=1
            if self.col == self.width: self.col=0; self.row+=1
        def word_run(self, codes):
            words=[]; current=[]
            for value in codes:
                if value == 0:
                    if current: words.append(current); current=[]
                else: current.append(value)
            if current: words.append(current)
            for word in words:
                if self.row >= self.height: self.page()
                gap=bool(self.col)
                if len(word)+gap > self.width-self.col and self.col:
                    self.newline(); gap=False
                if gap: self.glyph(0)
                for code in word: self.glyph(code)
        def frame(self, packed, destination):
            self.width=packed&15; self.height=(packed>>4)&7; self.col=self.row=0
            assert self.width and self.height
            self.emit(0x81,packed,destination>>8,destination&255)
        def advance(self):
            if self.row >= self.height: self.page()
            self.emit(0x89); self.col+=1
            if self.col == self.width: self.col=0; self.row+=1

    scenes=[]
    for scene,name in enumerate(NAMES):
        original_source=u32(JAPANESE,0xe3cc+scene*4)
        font_source=u32(JAPANESE,0x9548+scene*4)
        english_source=u32(ENGLISH,0xe3cc+scene*4)
        old=story_tokens(JAPANESE,original_source,False)
        reference=story_tokens(ENGLISH,english_source,True)
        frames=[token[1:] for token in old if token[0]=='frame']
        ref_frames=[token for token in reference if token[0]=='frame']
        mapping=list(range(len(frames)))
        if name=='Stage 12': mapping=[0,0]+list(range(1,9))
        elif name=='Lesson End': mapping=list(range(5))+[4]
        assert len(mapping)==len(ref_frames),(name,len(frames),len(ref_frames))
        glyphs=[0]+sorted({t[1] for t in reference if t[0]=='glyph'}-{0},key=story_character)
        assert len(glyphs)<=64,(name,len(glyphs))
        pauses=defaultdict(list); frame=-1
        for token in old:
            if token[0]=='frame':frame+=1
            elif token[0]==0x83:pauses[frame].append(token[1])
        builder=StoryBuilder(glyphs); frame=-1; pause_counts=defaultdict(int); run=[]
        def flush():
            if run:builder.word_run(run);run.clear()
        for token in reference:
            kind=token[0]
            if kind=='glyph':run.append(token[1]);continue
            flush()
            if kind=='frame':
                frame+=1; packed,dest=frames[mapping[frame]]
                assert bool(packed&128)==bool(token[3]),(name,frame,'speaker')
                builder.frame(packed,dest)
            elif kind==0x83:
                old_frame=mapping[frame] if frame>=0 else -1
                candidates=pauses[old_frame]; n=pause_counts[frame];pause_counts[frame]+=1
                delay=candidates[min(n,len(candidates)-1)] if candidates else max(0,round(token[1]/10))
                builder.emit(0x83,delay)
            elif kind==0x86:builder.newline()
            elif kind==0x87:builder.emit(0x87);builder.col=builder.row=0
            elif kind==0x89:builder.advance()
            elif kind==0x82:builder.emit(0x82)
            elif kind in (0x84,0x85):builder.emit(kind,token[1])
            elif kind=='end':builder.emit(0x80,0)
            else:raise ValueError(token)
        flush()
        # Keep the accepted Draco stream byte-for-byte. Its local glyph ordering
        # is the same space-first, Unicode-sorted alphabet used above.
        if scene==3:
            builder.out=list(DRACO_PAGINATION)
        assert original_source+len(builder.out)<len(JAPANESE)
        scenes.append(dict(name=name,scene=scene,source=original_source,font=font_source,
                           glyphs=glyphs,bytes=builder.out,original_size=original_story_size(original_source),
                           original_windows=len(frames),reference_windows=len(ref_frames)))

    def read_text_record(source):
        at=source;tokens=[]
        while True:
            word=u16(ENGLISH,at);at+=2
            if word>>8==255:
                if word==0xff00:tokens.append(('command',word,0));break
                assert word in (0xff04,0xff08,0xff0c,0xff10,0xff14),(hex(source),hex(word))
                argument=u16(ENGLISH,at);at+=2;tokens.append(('command',word,argument))
            else:
                tile=word&0x7ff;assert tile>=0x350 and not((tile-0x350)&1),(hex(source),hex(word))
                glyph=(tile-0x350)//2;assert glyph<128
                tokens.append(('glyph',glyph,word&0xf800))
        return tokens

    def split_pairs(tokens):
        out=[];at=0
        while at<len(tokens):
            token=tokens[at];at+=1
            if token[0]=='command':out.append(token);continue
            left=token[1];right=0;attributes=token[2]
            if at<len(tokens) and tokens[at][0]=='glyph' and tokens[at][2]==attributes:
                right=tokens[at][1];at+=1
            out.append(('pair',(left,right),attributes))
        return out

    record_ids=[5,6]+list(range(7,15))+list(range(16,23))
    records=[]
    ending_pairs=[(0,0)]
    for identity in (5,6):
        ptr=u32(ENGLISH,0xd34a+identity*4)
        for token in split_pairs(read_text_record(ptr)):
            if token[0]=='pair' and token[1] not in ending_pairs:ending_pairs.append(token[1])
    assert len(ending_pairs)<=44
    for identity in record_ids:
        source=u32(JAPANESE,0xd34a+identity*4)
        translated=u32(ENGLISH,0xd34a+identity*4)
        tokens=split_pairs(read_text_record(translated))
        if identity not in (5,6):
            cleared=False
            for token in tokens:
                if token[0]=='command' and token[1:]==(0xff0c,0x2b):cleared=True
                if token[0]=='pair':
                    assert cleared,(identity,'tutorial text must clear before a new pair bank')
                    break
        pairs=list(ending_pairs) if identity in (5,6) else ([(0,0)] if any(t[0]=='pair' for t in tokens) else [])
        for token in tokens:
            if token[0]=='pair' and token[1] not in pairs:pairs.append(token[1])
        limit=44 if identity in (5,6) else 108
        assert len(pairs)<=limit,(identity,len(pairs),limit)
        words=[]
        for token in tokens:
            if token[0]=='command':words.extend(token[1:])
            else:words.append(0x350+4*pairs.index(token[1])+token[2])
        data=[v for word in words for v in (word>>8,word&255)]
        assert source+len(data)<len(JAPANESE)
        records.append(dict(identity=identity,source=source,bytes=data,pairs=pairs,
                            original_size=original_text_size(source),
                            font_bytes=0x1600 if identity in (5,6) else 0x3600))

    def glyph_rows(raw,code,background):
        data=raw[code*64:code*64+64];assert len(data)==64
        result=[]
        for y in range(16):
            pixels=[n for b in data[y*4:y*4+4] for n in (b>>4,b&15)]
            assert all(p in (background,15) for p in pixels),(code,pixels)
            result.append(sum((p==15)<<(7-x) for x,p in enumerate(pixels)))
        return result

    story_font=decode(ENGLISH,u32(ENGLISH,u32(ENGLISH,0x941e)))[0]
    tutorial_font=decode(ENGLISH,u32(ENGLISH,0x1f5c))[0]
    story_codes=sorted({g for scene in scenes for g in scene['glyphs']})
    tutorial_codes=sorted({g for rec in records for pair in rec['pairs'] for g in pair})
    lines=['/* English data transcribed from Scrambled Beans V1.1 USA reference.',
           ' * See translations/README.md and verbatim NOTICES. No Japanese text/font asset is embedded.',
           ' * Story windows retain original geometry. Tutorial/ending pairs use the original four-tile writer. */',
           'static const uint8_t puyo_story_latin_rows[128][16] = {']
    for code in story_codes:
        lines.append('    [%d] = {%s},'%(code,','.join('0x%02x'%x for x in glyph_rows(story_font,code,1))))
    lines+=['};','static const uint8_t puyo_tutorial_latin_rows[128][16] = {']
    for code in tutorial_codes:
        lines.append('    [%d] = {%s},'%(code,','.join('0x%02x'%x for x in glyph_rows(tutorial_font,code,0))))
    lines+=['};']

    def byte_array(name,data):
        lines.append('static const uint8_t '+name+'[] = {')
        for at in range(0,len(data),16):lines.append('    '+','.join('0x%02x'%v for v in data[at:at+16])+',')
        lines.append('};')

    for scene in scenes:
        source=scene['source']; original_size=scene['original_size']
        template,copies=original_copies(bytes(scene['bytes']),[(source,JAPANESE[source:source+original_size])])
        scene['copies']=copies
        rebuilt=bytearray(template)
        for copy in copies: rebuilt[copy['offset']:copy['offset']+copy['size']]=JAPANESE[copy['source']:copy['source']+copy['size']]
        assert rebuilt==bytes(scene['bytes'])
        byte_array('puyo_scene_%d_glyphs'%scene['scene'],scene['glyphs'])
        byte_array('puyo_scene_%d_text'%scene['scene'],template)
        if copies:
            lines.append('static const PuyoStoryCopy puyo_scene_%d_copies[] = {'%scene['scene'])
            for copy in copies:
                lines.append('    {%du,0x%Xu,%du,{%s}},'%(copy['offset'],copy['source'],copy['size'],','.join('0x%02x'%v for v in copy['sha256'])))
            lines.append('};')
    for rec in records:
        byte_array('puyo_text_%d_bytes'%rec['identity'],rec['bytes'])
        lines.append('static const uint8_t puyo_text_%d_pairs[][2] = {'%rec['identity'])
        if rec['pairs']:
            for pair in rec['pairs']:lines.append('    {%d,%d},'%pair)
        else:lines.append('    {0,0},')
        lines.append('};')
    lines.append('static const PuyoSceneData puyo_scenes[17] = {')
    for scene in scenes:
        i=scene['scene'];digest=hashlib.sha256(JAPANESE[scene['source']:scene['source']+scene['original_size']]).digest()
        copies='puyo_scene_%d_copies'%i if scene['copies'] else 'NULL'
        target=hashlib.sha256(bytes(scene['bytes'])).digest()
        lines.append('    {0x%Xu,0x%Xu,puyo_scene_%d_glyphs,%d,puyo_scene_%d_text,sizeof puyo_scene_%d_text,%d,{%s},%s,%du,{%s}}, /* %s */'%(scene['source'],scene['font'],i,len(scene['glyphs']),i,i,scene['original_size'],','.join('0x%02x'%v for v in digest),copies,len(scene['copies']),','.join('0x%02x'%v for v in target),scene['name']))
    lines+=['};','static const PuyoTextData puyo_text_records[23] = {']
    for rec in records:
        i=rec['identity'];digest=hashlib.sha256(JAPANESE[rec['source']:rec['source']+rec['original_size']]).digest()
        lines.append('    [%d] = {0x%Xu,puyo_text_%d_bytes,sizeof puyo_text_%d_bytes,puyo_text_%d_pairs,%d,0x%Xu,%d,{%s}},'%(i,rec['source'],i,i,i,len(rec['pairs']),rec['font_bytes'],rec['original_size'],','.join('0x%02x'%v for v in digest)))
    lines.append('};')
    lines.append('static const PuyoFontGuard puyo_font_guards[] = {')
    for source in sorted({s['font'] for s in scenes}|{0x62088,0x2fc00}):
        length=compressed_size(source);digest=hashlib.sha256(JAPANESE[source:source+length]).digest()
        lines.append('    {0x%Xu,%d,{%s}},'%(source,length,','.join('0x%02x'%v for v in digest)))
    lines.append('};')
    (output_dir/'game/localization_story_all.inc').write_bytes(('\n'.join(lines)+'\n').encode())

    coverage={'reference_sha256':hashlib.sha256(ENGLISH).hexdigest(),
              'scenes':[{k:v for k,v in s.items() if k not in ('bytes','copies')}|{'text_bytes':len(s['bytes']),'copy_spans':len(s['copies'])} for s in scenes],
              'text_records':[{k:v for k,v in rec.items() if k not in ('bytes','pairs')}|{'text_bytes':len(rec['bytes']),'pairs':len(rec['pairs'])} for rec in records],
              'story_latin_code_count':len(story_codes),'tutorial_latin_code_count':len(tutorial_codes),
              'ending_common_pairs':len(ending_pairs),'draco_accepted_stream_preserved':True}
    return coverage

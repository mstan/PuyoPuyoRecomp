"""Options, cast, staff and warning record authoring; runtime uses the ROM."""
from pathlib import Path
import hashlib
import json
import struct
from .common import check_images, original_copies

def generate(original: bytes, reference: bytes, output_dir: Path):
    check_images(original, reference)
    (output_dir / "game").mkdir(parents=True, exist_ok=True)
    BASE, STRIDE = 0x40000, 512
    records, bindings, notes = [], [], []

    def word(data, p): return int.from_bytes(data[p:p+2], 'big')
    def long(data, p): return int.from_bytes(data[p:p+4], 'big')
    def key(i): return BASE + i * STRIDE
    def record(label, old_ptr, old_bytes, data, palette=0xffff):
        assert 0 < len(data) <= STRIDE, (label, len(data))
        i = len(records)
        assert key(i) + len(data) <= len(original)
        padded = old_bytes[:len(data)].ljust(len(data), b'\0')
        delta = bytes(a ^ b for a, b in zip(padded, data))
        records.append(dict(label=label, original=old_ptr, original_size=len(old_bytes),
                            size=len(data), data=data, delta=delta, palette=palette,
                            sha256=hashlib.sha256(old_bytes).digest() if old_bytes else bytes(32)))
        return i
    def bind(ptr, i, offset, kind):
        item = (ptr, i, offset, kind)
        assert not any(x[0] == ptr and x[3] == kind and x != item for x in bindings), item
        if ptr and item not in bindings: bindings.append(item)
    def string(data, p, prefix=0):
        end = data.index(255, p+prefix) + 1
        assert end-p < STRIDE
        return data[p:end]

    # The original generic options formatter can consume the complete English
    # record tables. Only its data loads are redirected, including the 14 rows.
    for mode in range(3):
        old_table, ref_table = long(original,0x1d3f4+4*mode), long(reference,0x1d3f4+4*mode)
        old_count, count = word(original,old_table), word(reference,ref_table)
        ids=[]
        for n in range(count):
            old_ptr = long(original,old_table+2+4*n) if n<old_count else 0
            ref_ptr = long(reference,ref_table+2+4*n)
            before = string(original,old_ptr,4) if old_ptr else b''
            i=record(f'options_table_{mode}_row_{n}',old_ptr,before,string(reference,ref_ptr,4))
            ids.append(i)
            if old_ptr: bind(old_ptr+4,i,4,'OPTIONS_GLYPH')
        data=struct.pack('>H',count)+b''.join(struct.pack('>I',key(i)) for i in ids)
        before=original[old_table:old_table+2+old_count*4]
        i=record(f'options_table_{mode}',old_table,before,data)
        bind(old_table,i,0,'OPTIONS_TABLE')
        notes.append(dict(surface=f'options mode {mode}',old_rows=old_count,english_rows=count))

    # Music/voice/function records include one native sound-command byte. Keep
    # those commands unchanged and redirect only the printable suffix.
    for family,count in enumerate((18,3,7)):
        ot,rt=long(original,0x1d122+family*4),long(reference,0x1d122+family*4)
        old_count=original[0x1cf71+family]
        ids=[]
        for n in range(count):
            op=long(original,ot+n*4) if n<old_count else 0
            rp=long(reference,rt+n*4)
            before,after=string(original,op,1) if op else b'',string(reference,rp,1)
            if before: assert before[0] == after[0], ('sound command changed',family,n)
            i=record(f'sound_{family}_{n}',op,before,after)
            ids.append(i)
            if op: bind(op+1,i,1,'OPTIONS_GLYPH')
        data=b''.join(struct.pack('>I',key(i)) for i in ids)
        i=record(f'sound_table_{family}',ot,original[ot:ot+4*old_count],data)
        bind(ot,i,0,'SOUND_TABLE')
        notes.append(dict(surface=f'sound family {family}',old_rows=old_count,english_rows=count))

    for operand,count,label in ((0x1d96e,3,'button_config'),(0x1d9be,4,'computer_level')):
        ot,rt=operand,operand
        for n in range(count):
            op,rp=long(original,ot+n*4),long(reference,rt+n*4)
            i=record(f'{label}_{n}',op,string(original,op),string(reference,rp))
            bind(op,i,0,'OPTIONS_GLYPH')

    for operand,label in ((0x1db60,'input_on'),(0x1db70,'input_off'),
                          (0x1da96,'voices_yes'),(0x1daa6,'voices_no'),
                          (0x1dac0,'input_test'),(0x1dae8,'sound_test')):
        op,rp=long(original,operand),long(reference,operand)
        i=record(label,op,string(original,op),string(reference,rp))
        bind(op,i,0,'OPTIONS_GLYPH')

    rp=long(reference,0x1da18)
    for op in (0x1da34,0x1da40):
        i=record('match_best_of_'+hex(op),op,string(original,op),string(reference,rp))
        bind(op,i,0,'OPTIONS_GLYPH')

    # Original checksum messages use the same native options font writer.
    for operand,label in ((0x1cd82,'checksum_warning'),(0x1cd94,'checksum_incorrect')):
        op,rp=long(original,operand),long(reference,operand)
        i=record(label,op,string(original,op),string(reference,rp))
        bind(op,i,0,'OPTIONS_GLYPH')

    # Cast records keep the original count/destination/8x16 glyph grammar.
    ot,rt=long(original,0xdef0),long(reference,0xdef0)
    for n in range(20):
        op,rp=long(original,ot+4*n),long(reference,rt+4*n)
        before=original[op:op+4+word(original,op)]
        after=reference[rp:rp+4+word(reference,rp)]
        assert word(reference,rp) <= 20
        i=record('cast_'+str(n),op,before,after)
        bind(op,i,0,'CAST_RECORD')

    # Staff sprites count non-space glyphs. English adds a palette word; the
    # existing native writer receives it through a register feed, not new code.
    def staff_record(data,p,english):
        count=word(data,p+2);header=6 if english else 4;at=p+header;remaining=count
        assert 0<count<=20, (hex(p),count)
        while remaining:
            if data[at]:remaining-=1
            at+=1
            assert at-p<STRIDE
        payload=data[p:p+4]+data[p+header:at]
        palette=word(data,p+4) if english else 0xa500
        return payload,palette,data[p:at]
    def staff_sequence(data,p):
        start=p;items=[]
        while True:
            delay=word(data,p);p+=2
            if delay in (0,0x8000): return items,delay,data[start:p]
            target=long(data,p);p+=4;items.append((delay,target))
            assert len(items)<80
    old_sequences=[long(original,0xac9a)]+[long(original,0xad16+4*n) for n in range(4)]
    ref_sequences=[long(reference,0xac9a)]+[long(reference,0xad16+4*n) for n in range(4)]
    old_by_payload={}
    for seq in old_sequences:
        for _,ptr in staff_sequence(original,seq)[0]:
            raw,pal,before=staff_record(original,ptr,False)
            old_by_payload.setdefault(raw[4:],(ptr,before))
    staff_cache={}
    for group,(op,rp) in enumerate(zip(old_sequences,ref_sequences)):
        old_items,_,before=staff_sequence(original,op)
        items,end,_=staff_sequence(reference,rp)
        out=[]
        for n,(delay,ptr) in enumerate(items):
            if ptr not in staff_cache:
                data,palette,_=staff_record(reference,ptr,True)
                match=old_by_payload.get(data[4:])
                old_ptr,old_bytes=match if match else (0,b'')
                # When deriving from the old native record, its header matches
                # the adapted English record grammar (without palette word).
                i=record('staff_'+hex(ptr),old_ptr,old_bytes,data,palette)
                staff_cache[ptr]=i
            out.extend((struct.pack('>H',delay),struct.pack('>I',key(staff_cache[ptr]))))
        data=b''.join(out)+struct.pack('>H',end)
        i=record('staff_sequence_'+str(group),op,before,data)
        bind(op,i,0,'STAFF_SEQUENCE')
        notes.append(dict(surface='staff sequence '+str(group),english_lines=len(items)))

    # Rank/default-initials and mode strips are owned by the separate rank module.

    # Existing battle abbreviations and the five control streams are exactly
    # retained by the actual English ROM; do not synthesize replacements.
    assert original[0x1460e:0x14656] == reference[0x1460e:0x14656]
    for n in range(5):
        op,rp=long(original,0xd34a+4*n),long(reference,0xd34a+4*n)
        def ending(data,p):
            start=p
            while True:
                a=word(data,p);p+=2
                if a&0xff00==0xff00:
                    p+=2
                    if a==0xff00:return data[start:p]
        assert ending(original,op)==ending(reference,rp)

    def array(name,data):
        s='static const uint8_t '+name+'[] = {\n'
        for at in range(0,len(data),16):s+='    '+', '.join('0x%02x'%b for b in data[at:at+16])+',\n'
        return s+'};\n'
    # Only original staff glyph records are eligible: do not manufacture
    # an arbitrary raw-code match to disguise newly authored English data.
    staff_candidates=[(ptr+4,raw[4:]) for ptr,raw in old_by_payload.values()]
    for r in records:
        r['copies']=[]
        if r['label'].startswith('staff_') and not r['label'].startswith('staff_sequence_'):
            _,copies=original_copies(r['data'][4:],staff_candidates)
            for copy in copies: copy['offset']+=4
            delta=bytearray(r['delta'])
            for copy in copies: delta[copy['offset']:copy['offset']+copy['size']]=bytes(copy['size'])
            r['delta']=bytes(delta);r['copies']=copies
            base=bytearray(r['data'])
            # The runtime begins with original bytes plus this delta.
            old=original[r['original']:r['original']+r['original_size']][:r['size']].ljust(r['size'],b'\0')
            base=bytearray(a^b for a,b in zip(old,r['delta']))
            for copy in copies:base[copy['offset']:copy['offset']+copy['size']]=original[copy['source']:copy['source']+copy['size']]
            assert base==r['data']
    out='/* Localized record deltas from credited V1.1 USA reference.\n * Unchanged source bytes are read from the player\'s original cartridge.\n * See translations/NOTICES and TEXT_COVERAGE.md. */\n'
    for i,r in enumerate(records):
        out+=array('puyo_text_delta_'+str(i),r['delta'])
        if r['copies']:
            out+='static const PuyoTextCopy puyo_text_copies_%d[] = {\n'%i
            for copy in r['copies']:
                out+='    {%du,0x%Xu,%du,{'%(copy['offset'],copy['source'],copy['size'])+','.join('0x%02x'%v for v in copy['sha256'])+'}},\n'
            out+='};\n'
    out+='static const PuyoTextRecord puyo_text_records[] = {\n'
    for i,r in enumerate(records):
        out+='    {0x%Xu, %du, %du, 0x%04Xu, {'%(r['original'],r['original_size'],r['size'],r['palette'])
        out+=','.join('0x%02x'%b for b in r['sha256'])+'}, puyo_text_delta_%d, '%i
        out+=('puyo_text_copies_%d'%i if r['copies'] else 'NULL')+', %du, {'%len(r['copies'])
        out+=','.join('0x%02x'%b for b in hashlib.sha256(r['data']).digest())+'}}, /* %s */\n'%r['label']
    out+='};\nstatic const PuyoTextBinding puyo_text_bindings[] = {\n'
    for ptr,i,offset,kind in bindings:out+='    {0x%Xu, %du, %du, PUYO_TEXT_%s},\n'%(ptr,i,offset,kind)
    out+='};\n'
    positions=[]
    for pc,operand,reg,kind in ((0x1d910,0x1d90e,5,'absolute'),(0x1d926,0x1d924,5,'absolute'),
        (0x1d9a8,0x1d9a6,5,'absolute'),(0x1d9f2,0x1d9f0,5,'absolute'),
        (0x1da0e,0x1da0c,6,'absolute'),(0x1da2c,0x1da2a,5,'absolute'),
        (0x1da94,0x1da92,5,'absolute'),(0x1dabe,0x1dabc,5,'absolute'),
        (0x1dae6,0x1dae4,5,'absolute'),(0x1d05c,0x1d05a,5,'relative'),
        (0x1d060,0x1d05e,6,'absolute'),(0x1d096,0x1d094,5,'absolute'),
        (0x1d09a,0x1d098,6,'absolute'),
        (0x1cd7c,0x1cd7a,5,'absolute'),(0x1cd80,0x1cd7e,6,'absolute'),
        (0x1cd8e,0x1cd8c,5,'absolute'),(0x1cd92,0x1cd90,6,'absolute')):
        expected=0x0645 if kind=='relative' else 0x3a3c if reg==5 else 0x3c3c
        assert word(original,operand-2)==expected and word(reference,operand-2)==expected,hex(operand)
        positions.append((pc,reg,word(original,operand),word(reference,operand),kind))
    out+='static const PuyoTextArgument puyo_text_arguments[] = {\n'
    for pc,reg,old,new,kind in positions:out+='    {0x%Xu, %d, 0x%04X, 0x%04X, %d},\n'%(pc,reg,old,new,kind=='relative')
    out+='};\n'
    (output_dir/'game/localization_text.inc').write_bytes(out.encode())
    summary=dict(reference_sha256=hashlib.sha256(reference).hexdigest(),records=len(records),
                 bindings=len(bindings),max_record=max(r['size'] for r in records),
                 notes=notes,copy_spans=sum(len(r['copies']) for r in records),record_labels=[r['label'] for r in records],
                 untranslated_or_unhandled=[])
    return summary

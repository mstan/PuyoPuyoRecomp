"""Battle and stage record authoring from the checked English reference."""
from pathlib import Path
import hashlib
from .common import check_images

def generate(original: bytes, reference: bytes, output_dir: Path):
    check_images(original, reference)
    (output_dir / "game").mkdir(parents=True, exist_ok=True)
    def word(b, p): return int.from_bytes(b[p:p+2], 'big')
    def long(b, p): return int.from_bytes(b[p:p+4], 'big')

    def counted(b, p): return 2 + word(b, p) + 1

    def structured(b, p):
        start = p
        count = word(b, p) + 1; p += 2
        for _ in range(count):
            if (p - start) & 1: p += 1
            position = word(b, p); p += 2
            if not position: p += 2
            p += 2  # attributes / font bank
            while b[p] != 0xff: p += 1
            p += 1
        return p-start

    records = []
    for name, field, kind in [
        ('level',0x14226,0), ('select_1p',0x141f6,0),
        ('select_2p',0x141fa,0), ('next_players_score',0x141ea,0),
        ('join',0x1420e,0), ('games_won',0x1421e,0),
        ('time',0x8222,1), ('time_clear',0x8236,1),
    ]:
        op, rp = long(original,field),long(reference,field)
        parse = structured if kind == 0 else counted
        records.append((name,op,parse(original,op),rp,parse(reference,rp),kind,field))

    # Recover the four actual reference LEA operands from its stage-selection
    # routine, rather than interpreting conditional assembler or shipping code.
    custom = long(reference,0x82ae)
    stage = []
    for at in range(custom,custom+0x70,2):
        if word(reference,at)==0x43f9: stage.append(long(reference,at+2))
    assert len(stage)==4
    for name,op,rp in [('lesson',0x82f8,stage[1]),('stage_1_9',0x82ee,stage[0]),
                       ('stage_10_12',0x82ee,stage[2]),('final',0x8302,stage[3])]:
        records.append((name,op,counted(original,op),rp,counted(reference,rp),2,0))

    lines = ['/* Credited EnglishUSA V1.1 battle record XOR deltas. Unchanged',
             ' * retail bytes derive from the player cartridge. See BATTLE_COVERAGE.md. */']
    def data(name,b):
        lines.append('static const uint8_t '+name+'[] = {')
        for p in range(0,len(b),16): lines.append('    '+', '.join('0x%02x'%v for v in b[p:p+16])+',')
        lines.append('};')
    for i,(name,op,old_size,rp,size,kind,field) in enumerate(records):
        old = original[op:op+old_size]
        target = reference[rp:rp+size]
        base = (old+b'\0'*size)[:size]
        delta = bytes(x^y for x,y in zip(base,target))
        assert bytes(x^y for x,y in zip(base,delta))==target
        assert size<=512
        data('battle_'+name+'_delta',delta)
    lines.append('static const PuyoBattleRecord puyo_battle_records[] = {')
    for i,(name,op,old_size,rp,size,kind,field) in enumerate(records):
        digest=hashlib.sha256(original[op:op+old_size]).digest()
        target=hashlib.sha256(reference[rp:rp+size]).digest()
        lines.append('    {"%s", 0x%Xu, 0x%Xu, %du, %du, %du,'%(name,op,field,old_size,size,kind))
        lines.append('     {'+', '.join('0x%02x'%v for v in digest)+'},')
        lines.append('     {'+', '.join('0x%02x'%v for v in target)+'}, battle_'+name+'_delta},')
    lines.append('};')

    sites=[0x1515c,0x1517e,0x1518a,0x15194,0x15196,0x151e6,
           0x8310,0x8312,0x832a,0x834e,0xc272,0x82de,0x6c2c]
    lines.append('static const struct { uint32_t pc; uint16_t opcode; } puyo_battle_hook_sites[] = {')
    for pc in sites:lines.append('    {0x%Xu, 0x%04Xu},'%(pc,word(original,pc)))
    lines.append('};')
    lines.append('static const struct { uint32_t source, size; uint8_t hash[32]; } puyo_battle_guards[] = {')
    for p,n in [(0x8310,0x6c),(0x1514a,0xba),(0xc26e,10),(0x82ac,0x42),
                (0x3678,6),(0x6c28,8),(0x157ba,0x20)]:
        digest=hashlib.sha256(original[p:p+n]).digest()
        lines.append('    {0x%Xu, %du, {'%(p,n)+', '.join('0x%02x'%v for v in digest)+'}},')
    lines.append('};')
    lines.append('enum { PUYO_BATTLE_OPPONENT_POSITION = 0x%X, PUYO_BATTLE_TIME_POSITION = 0x%X };'%(
        word(reference,0xc270),word(reference,0x6c2a)))
    (output_dir/'game/localization_battle.inc').write_bytes(('\n'.join(lines)+'\n').encode())
    return {"records":len(records),"hook_sites":sites}

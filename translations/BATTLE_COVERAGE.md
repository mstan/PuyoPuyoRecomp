# English battle and stage labels

`puyo_localization_battle.c` supplies the credited V1.1 battle text records
to the original native queue/countdown readers. It does not install the
fan patch's replacement instructions, expand the cartridge, or reserve RAM.
The graphics/font adapter supplies the corresponding translated glyphs.

## Reference

Data follows [Scrambled Beans / RadioTails' Puyo Puyo English V1.1](https://github.com/Scrambled-Beans/puyo1-md-translation/releases/tag/V1.1),
source revision `ac98f0b7d30f5e9aa8fbdd7ef4728de6fdc37a78`.
The full release credits and legal notice are retained under `NOTICES/`.
Reference image SHA-256:
`7dc0045953df45fe8486a3e6b07bc09808df2a4cc84fad2af822149125fc943f`.
The reference is authoring material only; the original Japanese cartridge
(CRC32 `7F26614E`) remains the sole retail input.

The source map is `code/Original/2P and Endless.asm`,
`code/Original/Opponent.asm`, `code/Custom/Opponent.asm`,
`text/2P and Endless.asm` and `text/Opponent.asm` at that revision.
Record addresses below were read from actual reference pointer fields and
the four LEA operands of its opponent selector, rather than inferred from
unchecked cartridge addresses.

## Records

Every record derives from the player's original bytes plus an XOR delta.
Unchanged labels have zero deltas rather than embedded retail records.
Original source bytes/pointers and complete reconstructed English results
have SHA-256 guards in `localization_battle.inc`.

| Surface | Original field | Original record / bytes | V1.1 record / bytes |
|---|---:|---:|---:|
| LV | `$14226` | `$14314` / 9 | `$9CAEE` / 9 |
| Select Level, 1P | `$141F6` | `$143BA` / 19 | `$9CAF8` / 19 |
| Select Level, 2P | `$141FA` | `$143CE` / 19 | `$9CB0C` / 19 |
| Next, 1P, 2P, Score | `$141EA` | `$1431E` / 38 | `$9CB20` / 38 |
| Press Start to join | `$1420E` | `$142EE` / 37 | `$9CB46` / 31 |
| Games Won | `$1421E` | `$14270` / 15 | `$9CCDA` / 33 |
| Time and both live digits | `$8222` | `$8244` / 8 | `$9CD7A` / 10 |
| Timer erase | `$8236` | `$824C` / 8 | `$9CD84` / 10 |
| Lesson number | Native stage selector | `$82F8` / 10 | `$9C338` / 14 |
| Stages 1–9 | Native stage selector | `$82EE` / 10 | `$9C346` / 14 |
| Stages 10–12 | Native stage selector | `$82EE` / 10 | `$9C354` / 14 |
| Final stage | Native stage selector | `$8302` / 14 | `$9C362` / 16 |

The original stage counter still supplies both number digits. The native
reader still chooses player placeholders and current timer values, applies
palette/bank data, observes blinking/erase flags, writes the plane, and
finishes/deletes its native objects. The adapter changes the selected data
and positions; it does not replace those game handlers.

## Native reader hooks

The structured queue reader uses host cursor `$70000 + record*512`, ending
below `$71800`. The original read instructions still execute within the
original image's readable range; hooks supply their results from immutable
host records. No bytes at those cursor addresses are written.

| Hook | Adaptation |
|---|---|
| `$1515C` | Bind a selected original battle record to its host record. |
| `$1517E` | Supply its original-format graphics count. |
| `$1518A` | Supply the plane position and MOVE flags before native BNE. |
| `$15194` | Supply palette/font attributes. |
| `$15196` | Supply the next glyph/control byte. |
| `$151E6` | Replace the fetched board-relative offset, including native ADD.W result/flags. |
| `$8310` | Bind timer or lesson/stage record, selecting all four stage variants. |
| `$8312` | Supply the counted record's letter count. |
| `$832A` | Supply its next glyph/number placeholder before native substitution. |
| `$834E` | Feed a tall number glyph's extra top tile through native `$157BA` and the normal VDP data port, then continue the original two-row writer. |
| `$C272` | Stage label position `$C740`, matching reference. |
| `$82DE` | Correct final-stage position subtraction from four to two, including SUBQ.W flags. |
| `$6C2C` | Timer position `$CC20`, matching reference. |

For glyphs `$4C..$6A`, the reference's writer adds one top tile. The hook
does the same with the already compiled native VRAM-address helper while
the original reader has interrupts masked. The following original call
resets the VDP address for the normal two-row path. Native code continues;
there is no interpreter selection or guest instruction write.

The curry object's `$3678` assignment is already byte-identical to V1.1:
sprite group 33. Its first five group/frame mappings are also identical.
Those bytes are guarded, with no redundant instruction hook. The graphics
adapter handles the changed VS/Endless level mappings and the native
level-selector group assignment separately.

Original `$61400` font uploads at commands `$168C`, `$1D7C`, `$1E34` and
`$1F60` must select the Battle font; `$1988/$1ECE` select Story; the other
original uses select Upper. These contexts were checked against the actual
reference upload pointers. Tutorial Score therefore gets the same Battle
glyph indices as its text record.

## State and validation boundary

Only enabled state is mutable and serialized here. Guest registers and
objects own all text cursors, counts and live numbers. Host records are
deterministic caches; an English snapshot loaded after an Off launch
prepares them with all original-source guards before adopting enabled state.
No cartridge layout bytes are owned by this module.

Authoring reconstructed all twelve records from original bytes plus their
XOR deltas and compared them with the exact V1.1 records. This is source
coverage evidence. Native execution, rendered appearance and human review
are separate; they are not marked passed by this document.

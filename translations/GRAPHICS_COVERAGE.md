# English graphics coverage

This is the source map for the title's graphics adapter. It records what is
authored and how the original game draws it. It is not a gameplay or visual
acceptance result.

## Reference and credits

The translated artwork, glyph shapes, tile layouts and sprite records are
from **Scrambled Beans / RadioTails**, *Puyo Puyo Mega Drive English V1.1*,
source revision `ac98f0b7d30f5e9aa8fbdd7ef4728de6fdc37a78`:

- [Source](https://github.com/Scrambled-Beans/puyo1-md-translation/tree/ac98f0b7d30f5e9aa8fbdd7ef4728de6fdc37a78)
- [V1.1 release](https://github.com/Scrambled-Beans/puyo1-md-translation/releases/tag/V1.1)
- Archive SHA-256: `0b75d06b0ac1f0a01adedd090e6ae8cdd5afaf7e2dfcd5e69531dd024476c1cd`
- Reference image SHA-256: `7dc0045953df45fe8486a3e6b07bc09808df2a4cc84fad2af822149125fc943f`

The release's complete credits and legal notice are retained under
`NOTICES/`. No whole patch, reference image, original asset or recompiler
output is included. The original Japanese cartridge, CRC32 `7F26614E`, is
the only retail input. The reference image was used only to author the
changes; it is never a build or runtime input.

## Reconstruction and native drawing

`localization_assets.inc` stores explicit original-relative operations:

- Retained bytes come from the player's original asset at the same offset.
- `FILL` paints or clears constant-color rows using only a value and length.
  It does not store the removed original glyph bits as an erase mask.
- `COPY` names an unchanged block in an immutable decoded original asset or
  the raw player cartridge. Moved retail glyphs and map fragments therefore
  remain player-derived rather than being compiled into replacement arrays.
- `XOR` stores only the remaining unequal-byte difference masks. Equal bytes
  and new zero padding are implicit.

The title decodes all player-owned bases before preparing any translated
output, so a moved glyph may safely reference an asset uploaded later. It
checks the complete target SHA-256 and presents a literal stream to the
original native `$C82` decompressor. The game's decoder, VRAM uploader,
plane writer and sprite writer still perform the drawing. Original compressed
bytes, reader opcodes, map pointers and sprite records have guards.

The committed authoring check reports exact common substrings in every
payload table against raw and decoded originals. Difference masks can still
have incidental common byte patterns; neither compression nor encoding is
used to make those matches disappear.

The adapter does not grow the image or write guest instructions. Its three
mutable state words (enabled, active upload and layout-applied) are
serialized. Prepared host assets are immutable; virtual reader cursors remain inside the
original image's readable range. No guest RAM bank is reserved for them.

The loaded image receives guarded layout data only: plane width, height and
position fields; two queue counts; and game-over letter positions. These
spans are restored before the original cartridge check and applied as one
transaction before the first translated upload. Off uses the original data.
An incompatible source reports a plain-language reason and selects Japanese.

Snapshot loading restores the saved layout-applied state transactionally,
since the engine's snapshot need not include cartridge bytes. Loading a
snapshot from before the first upload therefore restores original layout
bytes for the cartridge checksum; loading a later snapshot restores the
translated layout before resuming its saved reader. Failure leaves the
previous layout and reader state in place.

| Asset | Original source | V1.1 source | Decoded bytes | VRAM destination |
|---|---:|---:|---:|---:|
| Title | `$7A300` | `$803C2` | 40960 | `$0000` |
| Main menu | `$6C400` | `$8608C` | 35008 | `$0000` |
| Options font | `$63136` | `$899F4` | 6144 | `$A000` |
| Cast font | `$61DD0` | `$8B116` | 6144 | `$A000` |
| Upper font | `$61400` | `$8B328` | 6144 | `$A000` |
| Battle font | `$61400` | `$89CB6` | 6144 to 7168 | `$A000` |
| Story font | `$61400` | `$8A6AE` | 6144 to 8192 | `$A000` |
| Continue | `$29800` | `$8F15E` | 40960 | `$0000` |
| High scores | `$2CD00` | `$8C3BE` | 16384 | `$6000` |
| Cabin board | `$69300` | `$94BF8` | 8192 | `$0000` |
| Toy board | `$69B00` | `$924A0` | 8192 | `$0000` |
| Win / Lose | `$27800` | `$8BA4E` | 8192 | `$4000` |

The three original `$61400` uses are distinguished by the native upload
command: `$168C/$1D7C/$1E34/$1F60` use the battle font,
`$1988/$1ECE` use the story font,
and the other original uses take the upper font. Options/cast glyph indices
are the V1.1 indices consumed by the corresponding host text records. Every
output allocation ends at or before VRAM `$C000`.

## Surface map

| Visible surface | Source | Adapter |
|---|---|---|
| Title logo, subtitle, copyright, Press Start | Title art, original Title changes and sprite mappings | Title output deltas, foreground map and changed sprite records. The original logo accent actors retain their native lifetime and draw outside the visible area. |
| Four modes, selected/unselected states, prompts | Main Menu art/maps, original Menu and custom Menu Red Puyo changes | Complete reference art/maps; native cursor X follows the reference label widths. |
| Difficulty and level selectors | Main Menu art/maps, VS Endless Sprites | Reference map sizes/positions and separate VS/Endless level sprite records. |
| Options, input/sound tests, staff text font | Font Options | Font output deltas; the nonstory text adapter supplies exact text records. |
| Opponent/cast names | Font Cast, Font Story | Font output deltas and nonstory text records. |
| Battle headings, stage labels, score/time text | Font Battle, Font Upper | Context-specific font output deltas and nonstory text records. |
| Win, Lose, Try Again | Win Lose art and corresponding sprite mappings | Output deltas and changed sprite records. |
| High scores and modes | High Scores art/maps | Output deltas and eight native plane maps; the text adapter supplies mode tile offsets. |
| Continue | Continue art and original Continue changes | Output deltas and native tile-start substitution (`$24C0`); native width and lower-row path remain unchanged. |
| Pause and Game Over | Upper font, corresponding sprite mappings | Changed sprite records and guarded game-over landing-position data. |
| Cabin and Toy board decoration | Board Cabin, Board Toy | Changed output runs only. |
| Stone board and base mode art | Board Stone, original `$28B00` mode art | Decoded reference is identical to original. Uses the player's asset; no duplicate is compiled. |
| Seventeen story/lesson scripts and scene fonts | Dialogue text and Font Dialog | Separate story adapter, retaining the original 16x16 dialogue cells and scene handlers. |
| Tutorial and ending captions | Font Tutorial, Font Ending | Separate per-record glyph adapter using native uploads at `$6A00`. Ending artwork through `$67FF` is identical to original and remains player-derived. |

The reference blanks old Japanese glyphs at ending VRAM `$6800..$69FF`.
The translated captions never reference those tiles, so this adapter leaves
the unused original bytes alone. It does not overwrite the unchanged
colored ending background at `$6600..$67FF`.

## Plane maps and guarded layout spans

The original byte-map writer consumes host tile bytes reconstructed from
the player's original map plus original-relative operations. Header source pointers
stay original; larger title/menu maps need no image extension. All 27 headers
refer to only 14 unique source-and-result recipes. The eight high-score
headers share three recipes rather than duplicating their arrays. Each
recipe has original-source and complete reconstructed-output SHA-256 guards.
Only authored fill/copy operands and remaining difference masks are compiled,
not a complete replacement map.

- Title: header `$17548`, 56 to 238 bytes.
- Mode prompt: `$17446`, 660 to 704 bytes.
- Difficulty prompt: `$17452`, 736 to 920 bytes.
- Sixteen mode-label headers: `$1724A`, `$17256`, `$17262`, `$1726E`,
  `$1728C`, `$17298`, `$172A4`, `$172B0`, `$172CE`, `$172DA`, `$172E6`,
  `$172F2`, `$17310`, `$1731C`, `$17328`, `$17334`. The four label widths
  are 19, 23, 23 and 13 tiles, in all selected/unselected combinations.
- Eight high-score headers: `$176A4`, `$176B0`, `$176BC`, `$176C8`,
  `$176D4`, `$176E0`, `$176EC`, `$176F8`. Sizes are unchanged. Only
  authored operations are stored; unchanged bytes are read from the
  corresponding original map at runtime.

Guarded layout spans are four bytes at each of the nineteen title/menu
headers plus two; `$17500` and `$17340` (two bytes each); and `$C816`
(sixteen bytes). The title queue count changes from eight to five entries
and the mode-screen queue from nineteen to eighteen, retaining the original
pointer-list prefixes. No pointer is redirected into the expanded reference.

## Sprite records

The native writer selects a record using its original group and frame. The
adapter supplies translated count, Y, size, priority, tile and X fields at
the same reads. Longer records require no writer or object-lifetime change.

- Press Start/copyright fields: `$113D8`, `$113DC`.
- Win/Lose/Try Again: `$11724`, `$11728`, `$1172C`.
- Menu stage display: `$13826`.
- Pause: `$13896`, `$1389A`.
- Game-over animation: `$1318C`, `$13190`, `$13194`.
- Eight game-over letter fields starting at `$11BDE`.
- VS level group at original `$11ABC` and Endless level group at original
  `$13062`, selected by the native mode object. Only changed records are
  included; the original unused credits group supplies the Endless records.

There are 31 changed records. Their bytes are reconstructed from the
player's original record plus fill, copy and remaining XOR operations.
When the new record is larger, it still derives any borrowed blocks from
the player's cartridge and keeps zero padding implicit.
The 14 map recipes and 31 sprite recipes share 45 immutable record caches.
The group/frame pointer fields, original records and full target results
are guarded. For unused original fields with no valid old record, only
their exact pointer bytes are guarded and the new English record is authored
over an empty base; no invalid original record is read.

## Native hook contract

| Hook PCs | Reader point / changed data |
|---|---|
| `$C82`, `$CB6`, `$CCE` | Select guarded output, supply control/literal bytes, restore original compressed-source end pointer at terminator. |
| `$156AA`, `$156B6` | Select a translated plane map and supply the tile before its native VDP write. |
| `$F080`, `$F082`, `$F0AA`, `$F0B8`, `$F0C0`, `$F0C2`, `$F0C4` | Feed changed sprite fields into the original sprite writer. |
| `$B13E`, `$B1D8` | Native menu cursor X for the four reference label widths. |
| `$36B4` | VS/Endless level selector's sprite group, after native initialization. |
| `$C6A8` | Continue text's reference tile start, before the native tile write. |

The dispatcher lets the story adapter claim nested font uploads first.
Otherwise every hook continues the original compiled instruction; none
switches the processor to an interpreter.

The post-read hooks preserve the native flag contract. At `$F082`, the next
instruction is `SUBQ.W #1,D2`, which computes flags from the supplied sprite
count. Y/X substitutions precede the original `ADD.W` instructions; sprite
field and plane-tile substitutions precede original moves that overwrite
their flags before any conditional branch. No hook must reproduce stale
flags from the replaced input read.

The authored output SHA-256 values and original source hashes are beside
each asset/record definition in `localization_assets.inc`; the complete output
is checked at runtime after applying its operations. The committed authoring
producer is `tools/localization/assets.py`, called by the main authoring tool.
It accepts explicit original/reference bytes and output directory, with no
machine-local path, download or build-time dependency. Source-only authoring
reconstructs all twelve assets, all map bindings and all sprite records and
compares their complete results with exact V1.1 bytes. The adapter has passed a syntax-only C parse
with warnings enabled. Build, native-reader execution, rendered coverage and
human review remain separate steps; this document does not mark them passed.

The snapshot's pure `puyo_assets_state_validate` checks numeric activation,
upload and layout-state invariants without writing cartridge bytes or
preparing caches. Apply then reconstructs any missing asset/map/sprite caches
before restoring the saved guarded layout. This supports the shared player
save-slot envelope as well as rewind and rollback.

The artwork producer currently emits 432 fill operations, 1,441 original
copy operations and 2,285 remaining XOR spans, with 15,081 XOR payload bytes.
A fill covers at least one four-byte graphics row; a copy names at least an
eight-byte original block. These are transparent reconstruction operations,
not an encoding of removed Japanese pixels. Every operation is range-checked
and every complete reconstructed asset/map/sprite result is SHA-checked.

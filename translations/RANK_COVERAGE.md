# Ranking and initials

This module covers the ranking/name-entry and high-score mode text in the
Scrambled-Beans Puyo Puyo V1.1 USA reference. The English wording, positions,
glyph selection and initial names follow that translation, credited in the
translation notices. It does not apply its cartridge/code patch.

Reference identities:

- Original Japanese cartridge SHA-256:
  `963abf6672c5875b26fd4cd010aa6d280ba9fe3081be46ec86b399e61262b167`.
- English V1.1 USA reference SHA-256:
  `7dc0045953df45fe8486a3e6b07bc09808df2a4cc84fad2af822149125fc943f`.
- Translation source revision: `ac98f0b7d30f5e9aa8fbdd7ef4728de6fdc37a78`,
  `text/Rank.asm`, `text/High Scores.asm`, `code/Original/Rank.asm`,
  `code/Original/High Scores.asm`, `code/Custom/Rank Lines.asm`, and
  `font tables/Font Rank.asm`.

| Surface | Reference behavior | Native data feed |
| --- | --- | --- |
| Rank label | `RANK ` at X=4, line=11 | At `$B5D6`, adjust D5 to the reference position. The original string at `$B718` is already identical and remains the source. |
| Name-entry heading | `ENTER YOUR` at X=1, line=7; `INITIALS!` at X=4, line=8 | At `$B5F0`, call the existing native `$B792` writer for the first row, preserving CPU/continuation state. At `$B5F6`, position the second row for the original call. At `$B794`, feed the selected host string after the original byte load. |
| Selectable initials | Space, A–Z and period; both directions wrap | At `$B660`, the data comparison permits period through the original branch. At `$B67A`/`$B680` and `$B900`/`$B906`, remember the original down-wrap store and replace only its resulting data value with period. |
| Empty initial animation | Mini-Puyo moved to glyph 31 | At `$B77C`, supply 31 after the original immediate load. At `$B7D2`, supply the comparison flags for the reference's `$BC` tile. Exclamation at glyph 28 therefore renders normally. |
| High-score mode labels | ` STORY MODE ` and `ENDLESS MODE`, X=9, Y=26 | At `$BC52`, supply D5=`$D910`; at `$BD96`/`$BD98`, bind and feed the matching text; at `$BDB2`, supply the reference tile base `$A400`. |
| Default initials | STN, RLU, MIN, WIT, NAS; ZMB, HPY, DRC, SHZ, ZOH | At `$34C`, apply eleven changed-byte XOR values to the word just copied by the native default-score initialization. Scores and all unchanged data come from the original cartridge. |

The second input path's original `$B8E0` comparison is already equivalent to
the reference for upward selection: original `value < 28` and reference
`value <= 27` admit the same values. It needs only the downward-wrap correction.
The first path preserves its branch opcode and supplies a comparison against
28 so its existing carry branch admits period. Its following native clear
replaces the comparison flags before any later game logic uses them.

Font_Rank's authored codes are space=0, A–Z=1–26, period=27,
exclamation=28 and terminator=255. The separate asset module owns the upper
font and high-score artwork. No new font allocation is required here.

The default-score recipe is restricted to the original native copy from
`$352..$3F1` into `$FFFC04..$FFFCA3`. Both source and just-written destination
are checked. No ongoing player entry or persistent score is translated or
rewritten by that recipe. No unmodified retail table is committed.

Every text cursor remains a bounded guest address owned by the native reader.
The module stores no host pointer in guest memory. Its six numeric state words
(enabled, row, row owner, mode, mode owner, pending wrap destination) accompany
normal save/load and rollback. Nested calls preserve the full CPU, native
return flag and split-stack flag. MOVE/ADD/CMP condition codes follow their
corresponding native operations; X is preserved for MOVE/CMP.

Preflight checks the original instruction sites, data pointers and SHA-256
identities of the original prompt/mode strings and default-score table.
Failure supplies a plain error for the shared Mods host; the caller can start
the original Japanese game. The original image, guest code and image size
remain unchanged.

Source comparison against the actual reference verified these strings,
positions, glyph constants and all eleven default-initial differences.
Runtime presentation and controller behavior remain for the combined title
candidate's single build and owner review; this module was not built or run
separately.

The `$B792` writer is a real original routine entry. The preceding blink helper
ends with RTS at `$B790`; the original game calls `$B792` directly at `$B5DC`
and `$B5FC`. It needs A1=text and D5=plane position, without a caller prologue;
D0 is loaded immediately, and its own D5 pushes/pops balance. The baseline
native output already contains its independent function and dispatch entry.
The title's extra entry repeats that discovered boundary; it does not split
an enclosing routine. The host supplies those inputs and preserves CPU/A7,
return and split-stack state. The combined candidate will confirm the native
bodies again, including `$157BA` used by the battle adapter.

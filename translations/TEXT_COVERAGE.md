# Options, names and staff text

This is authored source coverage, not build, gameplay or visual acceptance.
Text and glyph codes come from the actual V1.1 USA reference identified in
[the credits](README.md). The original Japanese cartridge stays the input.

`localization_text.inc` contains 171 bounded record deltas. A record derives
unchanged bytes from guarded original data, then applies only its authored XOR
values in host memory. New English-only rows are authored directly. Bounded
native read cursors select immutable host records; no host pointer is stored
in the guest. Original instructions, generic formatters and VDP writers stay.

| Surface | Coverage |
|---|---|
| Options screens | All 14 main rows, 12 input rows and 8 sound rows, with the reference positions and attributes. |
| Sound labels | All 18 music entries, 3 voice entries and 7 command entries. The existing sound-command prefixes are retained; the extra retail-driver music entry receives its reference label. |
| Dynamic options | Button configurations, computer levels, ON/OFF, YES/NO, match BEST OF, input and sound test labels. |
| Cast | All 20 name records with their reference widths and positions. |
| Staff | All 56 main sequence lines, including the translation credits, and all four three-line final prompts. Native scrolling and sprite slots remain; the palette is fed as data. |
| Checksum warning | Both warning lines through the original options writer, with their reference position and palette. Original cartridge validation is retained. |

Native instruction guards, original record SHA256 checks and the engine's
original-image target identity protect activation. The only loaded-image
change here is a guarded one-byte music-entry count (17 to 18) in the original
data table at `$1CF71`; it is restored before the original checksum, then
activated at the later font upload. No instruction operand is patched.
The data classification comes from the original ROM bytes: the reader uses
LEA `$1CF6E` and an indexed byte read, RTS is at `$1CF6C`, and the following
table is `5F 5F 5F 11 03 07`. That reader runs on the counted fallback; it is
not compiled between `$1CDA2` and `$1D024`. Absence from compiled instruction
ranges is therefore not proof that the count byte is data.

Data bindings use host records addressed by bounded cursor keys beginning at
`$40000`, with a 512-byte stride and a maximum record size of 338 bytes.
Readers override only the corresponding post-load value/flags. Options and
sound use the original `$1D6C4` glyph writer, Cast `$DF5C`, and Staff `$ADA2`.
Staff's original eight sprite slots hold at most 20 non-space glyphs per row;
all authored lines meet that bound.

The two-word state tracks activation and the music-table overlay. Loading a
snapshot restores that guarded overlay and prepares missing derived host data
when an English snapshot is loaded after a Japanese start. No saved original
initials or player score data are altered by this module.

Unchanged four-character battle names at `$1460E..$14655` and native control
streams 0?4 at `$D34A` are byte-identical in the actual reference; their source
remains the player's cartridge. The battle adapter covers changed HUD/stage
records and the ranking adapter covers mode strips and default initials.

# Story, lesson, tutorial and ending coverage

Prepared source data and adapters; no build or gameplay qualification is claimed here. English wording and glyphs come from the official Scrambled Beans V1.1 USA reference, with its notices and credits preserved in this package.

- Reference input SHA256: `7dc0045953df45fe8486a3e6b07bc09808df2a4cc84fad2af822149125fc943f`. It is reference material only; the original Japanese cartridge remains the runtime and recompiler input.
- The 17 original scene IDs all have complete English streams. Their source text is decoded from the actual reference cartridge pointers, rather than guessed from assembly conditionals.
- The Draco script stays byte-for-byte identical to the previous implementation. Other scenes use the same original 16x16 glyph cells, original windows/row pitch and original pause handlers, with extra pages.
- Stage 12 splits its first original enemy box into two reference exchanges; both use that original box geometry. Lesson End uses the last original box again for its extra reference exchange. No dialogue wording is omitted.
- Tutorial and ending text packs two reference 8x16 letters into each native four-tile 16x16 cell beginning at the reference VRAM `$6A00` font start. This retains the original D306 writer and reproduces the reference text positions. Each script has a bounded pair bank; both endings share one bank so retained captions keep the same glyph IDs. Cell zero is blank.
- All 14 nonempty tutorial scripts execute native `FF0C 002B` clearing before the first glyph. The fifteenth tutorial script is an original empty/end entry. The original null slot stays null. The initial native tutorial font upload is redirected to a blank `$6A00-$9FFF` bank, preventing the original larger upload from overwriting the battle font at `$A000`.
- The ending background below VRAM `$6800` is identical in the original and English reference. Its original native upload stays intact; only the `$6A00-$7FFF` font area receives the English pair bank.

## Scene records

| Scene | English scene | Original script | Original font | Glyph cells | Original / reference windows | Host text bytes |
|---:|---|---|---|---:|---:|---:|
| 0 | Lesson 1 | `$E60C` | `$47E06` | 36 / 64 | 6 / 6 | 309 |
| 1 | Stage 2 | `$E6AC` | `$47374` | 31 / 64 | 3 / 3 | 150 |
| 2 | Stage 7 | `$E70C` | `$4700E` | 28 / 64 | 4 / 4 | 144 |
| 3 | Stage 1 | `$E778` | `$46900` | 35 / 64 | 5 / 5 | 318 |
| 4 | Lesson 2 | `$E81C` | `$4B2DE` | 19 / 64 | 4 / 4 | 118 |
| 5 | Stage 8 | `$E87A` | `$48FBA` | 30 / 64 | 4 / 4 | 224 |
| 6 | Stage 5 | `$E904` | `$48ABC` | 37 / 64 | 4 / 4 | 301 |
| 7 | Stage 4 | `$E986` | `$49DE6` | 23 / 64 | 2 / 2 | 118 |
| 8 | Stage 9 | `$E9D8` | `$476DC` | 33 / 64 | 5 / 5 | 374 |
| 9 | Stage 10 | `$EA88` | `$4A13E` | 42 / 64 | 8 / 8 | 441 |
| 10 | Stage 11 | `$EB8C` | `$483D6` | 36 / 64 | 6 / 6 | 265 |
| 11 | Stage 12 | `$EC46` | `$49576` | 34 / 64 | 9 / 10 | 521 |
| 12 | Stage 13 | `$ED4E` | `$4A9B0` | 44 / 64 | 11 / 11 | 606 |
| 13 | Lesson 3 | `$E410` | `$4B548` | 32 / 64 | 5 / 5 | 215 |
| 14 | Stage 3 | `$E4AE` | `$4B9C8` | 42 / 64 | 5 / 5 | 275 |
| 15 | Stage 6 | `$E542` | `$4BEF0` | 45 / 64 | 7 / 7 | 371 |
| 16 | Lesson End | `$EEA4` | `$28500` | 32 / 64 | 5 / 6 | 437 |

## Tutorial and ending records

| D34A ID | English record | Original source | Dense cells | Referenced font bytes / allocation | Host text bytes |
|---:|---|---|---:|---:|---:|
| 5 | Ending 2 | `$D886` | 39 | 4992 / 5632 | 110 |
| 6 | Ending 1 | `$D8E0` | 39 | 4992 / 5632 | 34 |
| 7 | Tutorial 1 | `$D48C` | 21 | 2688 / 13824 | 62 |
| 8 | Tutorial 2 | `$D4CA` | 26 | 3328 / 13824 | 96 |
| 9 | Tutorial 3 | `$D524` | 19 | 2432 / 13824 | 52 |
| 10 | Tutorial 4 | `$D580` | 26 | 3328 / 13824 | 74 |
| 11 | Tutorial 5 | `$D5C2` | 29 | 3712 / 13824 | 92 |
| 12 | Tutorial 6 | `$D61A` | 59 | 7552 / 13824 | 202 |
| 13 | Tutorial 15 (empty) | `$D6AC` | 0 | 0 / 13824 | 4 |
| 14 | Tutorial 14 | `$D6AE` | 53 | 6784 / 13824 | 196 |
| 16 | Tutorial 7 | `$D3A6` | 14 | 1792 / 13824 | 42 |
| 17 | Tutorial 8 | `$D3BE` | 11 | 1408 / 13824 | 44 |
| 18 | Tutorial 9 | `$D3DE` | 12 | 1536 / 13824 | 42 |
| 19 | Tutorial 10 | `$D3F8` | 4 | 512 / 13824 | 22 |
| 20 | Tutorial 11 | `$D410` | 9 | 1152 / 13824 | 28 |
| 21 | Tutorial 12 | `$D42A` | 16 | 2048 / 13824 | 58 |
| 22 | Tutorial 13 | `$D44A` | 32 | 4096 / 13824 | 110 |

Original D34A IDs 0-4 remain native unless the title explicitly registers extra records. They are outside the story/tutorial translation ownership; the complete translation integration records their unchanged-reference status separately.

## Native integration

`puyo_story_preflight` is pure: it checks configured instruction words, original script/font pointer identities, and SHA256 guards of the original text/compressed font sources. Call it before activating any localization mutation. `puyo_story_reset` latches the enabled flag and clears derived upload state.

Required instruction hook sites: `$C82`, `$CB6`, `$CCE`, `$E126`, `$E13A`, `$E1E4`, `$D258`, `$D298`, `$D2BA`. All handlers return zero so the original instruction continues. The original native uploader, readers, clear/delay/position/control handlers and scene-end handler execute. No guest instruction bytes, program-image size or free RAM span is changed.

- Scene byte feeds use the native object cursor and the current original scene ID. Native control rewinds are retained.
- D258 binds a text record to its original native object slot at `$FFE000 + $40*n`, 64 slots. This makes extended host streams unambiguous even where their guest cursor ranges overlap another original script.
- D298 supplies the host word and reproduces the native memory `CMPI.B #$FF` flags before the original branch. D2BA supplies its argument. Original command handlers still own cursor updates and progression.
- The first translated tutorial/ending glyph reloads its pair bank through native `$C82`, preserving the complete CPU registers/SR/USP/stack pointer and the native return/split flags. The original decompressor uses `$FF0000-$FF0103`; the text object/parent pool is separate. No guest stack return slot or private decoder is introduced.
- The root dispatcher must capture `puyo_story_upload_active()` before calling this module and again afterwards, and suppress its generic graphics handler if either was true. This includes the terminator which clears upload activity. A forced font request is consumed at its matching C82 entry, so a later interrupt upload cannot inherit it.
- Mutable upload flags, loaded font signature and object-record bindings travel through the existing rollback callbacks; font bytes and literal streams are derived caches.

The tables and adapters have source-level validation; runtime qualification of the new coverage remains pending.

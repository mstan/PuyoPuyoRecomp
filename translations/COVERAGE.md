# Complete localization source map

Authored coverage is separate from build, rendered behavior and human review.
The actual credited V1.1 USA reference is the content source; the original
Japanese cartridge is the only retail input. No whole patch, expanded image,
rewritten 68000 instructions or interpreter language mode is used.

| Text or graphic surface | Source adapter |
|---|---|
| Title, four modes, highlight, difficulty, level selector and prompts | [Graphics](GRAPHICS_COVERAGE.md) |
| All 17 story and lesson scenes; all tutorial entries; both endings | [Story](STORY_COVERAGE.md) |
| All 20 cast names; original matching four-character battle names | [Text](TEXT_COVERAGE.md) |
| Options, input controls, sound labels and warning messages | [Text](TEXT_COVERAGE.md) |
| Rank, name entry, period selection, default initials, high-score mode strips | [Ranking](RANK_COVERAGE.md) |
| Stage/lesson/final headings, timer, score, next, join, levels and games won | [Battle](BATTLE_COVERAGE.md) |
| Pause, continue, game over, win/lose/try again | [Graphics](GRAPHICS_COVERAGE.md) |
| Localized cabin/toy board decoration and glyph fonts | [Graphics](GRAPHICS_COVERAGE.md) |
| Full staff and translation credits; four final prompts | [Text](TEXT_COVERAGE.md) |

All reference localization surfaces above have authored data. This table does
not mark them visually accepted. Unchanged Stone board art, base mode art,
four-character battle-name bytes and control streams 0?4 are identical in
the actual reference and are read from the player's cartridge. Unused old
Japanese ending glyph tiles are never addressed by the English captions;
the unchanged colored background remains untouched.

Dialogue keeps the original 16x16 cells and windows with added pages for the
complete English wording. Tutorial/ending captions pair 8x16 reference glyphs
inside original four-tile cells. Exact fan-patched instruction timing and its
unrelated cartridge-header, region, checksum, bug-fix or save-memory changes
are not localization data and are not transplanted.

Localization is one manifest-declared feature and English choice in the
shared Mods host. Fresh settings enable it; Off starts original Japanese.
Previously saved choices migrate to shared settings. Guard/conflict failures
show a plain sentence on Mods and retain the original game. Every module's
numeric execution state accompanies the title's normal snapshot; immutable
host caches regenerate from committed content and the player's cartridge.

Player save slots use the shared build-bound envelope and the same pure-validated
PYL3 localization blob as rewind/rollback. Captures occur at the original
common-frame wait (`$310` calling `$32C`), with its original `$314` return
on the guest stack. Cold resume consumes that one wait return and enters
`$314`, without resetting the game. Older machine-only slots are rejected.
The shared host uses the original cartridge identity while the title restores
its guarded data overlays. Runtime save/restart checks remain separate from
this source contract.

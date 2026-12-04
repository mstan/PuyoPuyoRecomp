# Localization reference and credits

English text, artwork and glyphs follow **Scrambled Beans**' Puyo Puyo Mega
Drive V1.1 translation, coordinated by **RadioTails**, with Japanese
translation by **Lost in Localization**, **SnowyAria**, and **Poppin'★Neni**.
The complete upstream credits name its programmers, graphic editors and
other contributors. They are preserved verbatim in
`NOTICES/Scrambled-Beans-Translation-Credits.txt`; the legal notice is also
preserved verbatim, with its original encoding and line endings.

- [Translation source](https://github.com/Scrambled-Beans/puyo1-md-translation)
- [V1.1 release](https://github.com/Scrambled-Beans/puyo1-md-translation/releases/tag/V1.1)
- Source revision: `ac98f0b7d30f5e9aa8fbdd7ef4728de6fdc37a78`
- Archive: `Puyo_Puyo_Mega_Drive_-_English_-_V1.1.7z`
- Archive SHA256: `0b75d06b0ac1f0a01adedd090e6ae8cdd5afaf7e2dfcd5e69531dd024476c1cd`
- Reference image SHA256: `7dc0045953df45fe8486a3e6b07bc09808df2a4cc84fad2af822149125fc943f`

The built-in mod covers localized text and graphics through host data and the
original native reader, decompressor, tilemap and sprite paths. The player
supplies only the original Japanese cartridge. Its on-disk image and 68000
instructions remain unchanged; no whole fan patch or reference image is a
build/runtime input, and no original retail asset is bundled. Unchanged
asset bytes come from the player's cartridge. Changed artwork is reconstructed
from credited delta data with source and output hashes.

Story dialogue retains the original 16x16 cells, windows and row
pitch, adding pages for complete English wording. Other captions combine
reference 8x16 glyphs into the original native four-tile cells. Tutorials and
endings use bounded fonts at VRAM `$6A00`; ending background art is retained.
These adapt the data to the original renderer rather than transplanting the
fan translation's rewritten code or adding save memory.

The [complete surface map](COVERAGE.md) and source maps describe authored coverage and reader contracts, separately
from build, runtime and human acceptance: [story](STORY_COVERAGE.md),
[graphics](GRAPHICS_COVERAGE.md), [options, names and staff](TEXT_COVERAGE.md),
[ranking](RANK_COVERAGE.md), and [battle labels](BATTLE_COVERAGE.md).

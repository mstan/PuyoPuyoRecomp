# Localization reference and credits

English wording follows **Scrambled Beans**' Puyo Puyo Mega Drive English
translation, coordinated by **RadioTails**, with Japanese translation by
**Lost in Localization**, **SnowyAria**, and **Poppin'★Neni**. The full upstream
credits name its programmers, graphic editors, other translators, and tools.
They are preserved verbatim in `NOTICES/Scrambled-Beans-Translation-Credits.txt`;
the accompanying legal notice is also preserved verbatim.

- Source: https://github.com/Scrambled-Beans/puyo1-md-translation
- Reference release: https://github.com/Scrambled-Beans/puyo1-md-translation/releases/tag/V1.1
- Source revision: `ac98f0b7d30f5e9aa8fbdd7ef4728de6fdc37a78`
- Release archive: `Puyo_Puyo_Mega_Drive_-_English_-_V1.1.7z`
- Archive SHA256: `0b75d06b0ac1f0a01adedd090e6ae8cdd5afaf7e2dfcd5e69531dd024476c1cd`

This integration uses the translation as reference content. It does not apply
or distribute the whole fan patch or rewrite 68000 instructions. The player
supplies the original Japanese cartridge only. Main-menu labels reuse the
original cartridge's own Latin font; its font and art bytes are not bundled.
The original logo and existing English surfaces are preserved.

Slice 1 includes the four mode labels and the complete Draco / Stage 1
exchange. Its 35 Latin glyphs are drawn in the original 16x16 cells, with
extra pages inside the original windows. The original row pitch, pause units,
animations and scene-end handlers remain in use. Glyph shapes reference
`art/Font_Dialog.unc` at the revision above, SHA256
`9e4c7505ed75891b23e762a84eb8b718e7503a74fb5746df10c1a88b7bc455c2`.
Each 8x16 reference glyph is doubled horizontally to form a 16x16 cell;
only the 35 needed Latin bit masks are included as authored mod data.
The original native decompressor uploads their host-derived font, and the
original native reader and tile writer consume the host text records.

The legal notice and credits below are byte-for-byte copies of the two text
files in the reference release, with their original encoding and line endings.

# Puyo Puyo

A native Genesis recompilation using the shared Genesis engine and recomp-ui.
Supply the **original Japanese cartridge** (512 KiB, CRC32 `7F26614E`) as a
`.bin` or `.md` file. Open Puyo Puyo, select your cartridge, and press **Play**.
The launcher remembers your selection and the original file stays unchanged.

**English is enabled by default.** The built-in Localization mod covers the
story, lessons, tutorial and endings, menus and their artwork, character names,
battle labels, ranking and initials, options, credits and final prompts.
Turn **Localization** off on the Mods page for the original Japanese.
Changes take effect when the game starts. No translation file is needed.
The original cartridge has no battery-backed save memory.

English text and graphics reference **Scrambled Beans**' V1.1 translation,
coordinated by **RadioTails**, with Japanese translation by **Lost in
Localization**, **SnowyAria**, and **Poppin'★Neni**. The full credits and legal
notice are included in `translations/NOTICES/`; see
[translation credits](translations/CREDITS.txt).

The repository contains title metadata, game-specific data and hook bodies,
and original cover art. It includes no game image or generated game code.
Building, launcher controls and packaging use the
[shared engine](https://github.com/mstan/segagenesisrecomp).
The counted fallback stays available when native code cannot execute an
original game instruction; English uses the original native drawing paths.

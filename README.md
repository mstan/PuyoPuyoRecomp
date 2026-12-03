# Puyo Puyo

A native Genesis recompilation using the shared Genesis engine and recomp-ui.
Supply the **original Japanese cartridge** (512 KiB, CRC32 `7F26614E`) as a
`.bin` or `.md` file. The launcher remembers your selection. Your original
file stays unchanged; pre-translated images are not accepted as the game input.

Open Puyo Puyo, select your cartridge, and press **Play**. Under **Mods**,
**English localization** translates the menus and dialogue. It is enabled
initially; turn it off to play the original Japanese version. No second image
or separate preparation step is needed.

The English localization is by Scrambled Beans, coordinated by RadioTails,
with translation by Lost in Localization, SnowyAria and the credited team.
It uses their [English translation release](https://github.com/Scrambled-Beans/puyo1-md-translation/releases/tag/V1.1).
The complete upstream archive, credits and terms accompany the release.

The repository contains title metadata, its game hooks, original cover art
and a pinned resource recipe. It includes no game image or generated game
code. Building and packaging use the engine's shared entry points; see the
[engine documentation](https://github.com/mstan/segagenesisrecomp).
The counted fallback stays available when native code cannot execute an entry.

# Puyo Puyo

A native Genesis recompilation using the shared Genesis engine and recomp-ui.
Supply the **original Japanese cartridge** (512 KiB, CRC32 `7F26614E`) as a
`.bin` or `.md` file. Open Puyo Puyo, select your cartridge, and press **Play**.
The launcher remembers your selection and the original file stays unchanged.

This release plays the original Japanese version. The original cartridge has
no battery-backed save memory. If you previously selected a translated image,
choose the original Japanese cartridge once.

The repository contains title metadata, its game hooks and original cover art.
It includes no game image or generated game code. Building and packaging use
the engine's shared entry points; see the
[engine documentation](https://github.com/mstan/segagenesisrecomp).
The counted fallback stays available when native code cannot execute an entry.

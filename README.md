# Puyo Puyo

A native Genesis recompilation using the shared Genesis engine and recomp-ui.
Supply your own original cartridge image through the launcher. No game image
or generated game code is included in this repository.

The current title data supports the 1 MiB English USA v1.0 translation,
CRC32 `6B5EBD1C`. Other revisions need their own verified identity and discovery
data. The source image remains unchanged.

Clone recursively. Windows builds use MinGW and Ninja; Linux builds use a
native C/C++ compiler and SDL2. With Python, CMake and Git installed, run:

```text
python segagenesisrecomp/tools/build_title.py --title . --rom /path/to/original.bin --build-dir /path/to/build
```

The engine owns build profiles, runtime fallback, launcher, diagnostics and
packaging. Quick is the development default; release builds explicitly select
the optimized release profile. The counted interpreter handles missing native
entries. LLE is a separate named build selection.

The cover is original vector artwork in `assets/cover.svg`.

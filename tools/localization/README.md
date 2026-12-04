# Localization authoring

This is maintainer tooling. It is excluded from the player package and is
never invoked by the build or the game. The player supplies the original
Japanese cartridge only; the committed generated tables are the built-in mod.

## Inputs and reproduction

`../generate_localization.py` reads these two files without changing them:

- Original Japanese cartridge: 512 KiB, CRC32 `7F26614E`, SHA256
  `963abf6672c5875b26fd4cd010aa6d280ba9fe3081be46ec86b399e61262b167`.
- [Official Scrambled Beans / RadioTails V1.1 archive](https://github.com/Scrambled-Beans/puyo1-md-translation/releases/tag/V1.1),
  `Puyo_Puyo_Mega_Drive_-_English_-_V1.1.7z`, SHA256
  `0b75d06b0ac1f0a01adedd090e6ae8cdd5afaf7e2dfcd5e69531dd024476c1cd`.

The source revision is `ac98f0b7d30f5e9aa8fbdd7ef4728de6fdc37a78`.
The complete translation credits and legal notice are in
`../../translations/NOTICES/`. Keep them verbatim.

Python 3.11 or later and an installed 7-Zip/7zz are sufficient. No Python
packages or network access are required. Pass `--seven-zip` when its executable
is not on PATH. Choose a non-C scratch directory for this workstation.

```text
python tools/generate_localization.py --rom /inputs/puyo-japan.bin --reference-archive /references/Puyo_Puyo_Mega_Drive_-_English_-_V1.1.7z
```

The tool verifies the archive, reads its IPS member through stdout and applies
it to a temporary **in-memory reference only**. It verifies that reference as
SHA256 `7dc0045953df45fe8486a3e6b07bc09808df2a4cc84fad2af822149125fc943f`.
No translated image or patch is written, committed, used for recompilation,
or required at runtime. The final `.inc` files are written under `game/`.
Use `--output-dir` to select a different source root. The default scratch
parent is beside that output root, named `<output-dir>.localization-work`;
`--work-dir` overrides it. System TEMP is not used.

All five outputs are reproducible from these inputs:

- `assets.py`: twelve graphics assets, fourteen shared map recipes, thirty-one
  sprite recipes and guarded layout fields. Runtime bases come from the
  player's image. Recipes use explicit constant FILL, COPY from guarded original data, and
  sparse unequal XOR spans. Cleared original artwork is a FILL operation,
  not its original bits disguised as an XOR mask; moved matches read the
  original at runtime. Implicit zero tails are not whole arrays.
  Clears of 1-3 bytes stay XOR; their accepted exact-match caps are 7 raw / 11 decoded bytes.
- `text.py`: options, sound labels, cast, credits/final prompts and warnings.
  Staff glyph fragments that are already in the original credits are guarded
  COPY records, not literals in a newly reflowed English row.
- `battle.py`: battle/stage/time records and guarded native-reader sites.
- `story.py`: all story/lesson/tutorial/ending records and glyph bitmasks.
  Fonts are decoded from the actual reference pointers, not local asset
  excerpts. Unchanged native control/geometry spans are COPY records from
  that same original scene; only their placeholders are committed. A small explicit English-script seed preserves the stable Draco
  pagination; it is the same authored translation data as the runtime table.
- `rank.py`: English rank strings checked against the reference, plus the
  eleven original-relative initial-letter XOR changes. Scores remain derived
  from the original cartridge.

## Exact shared-byte report

```text
python tools/generate_localization.py --rom /inputs/puyo-japan.bin --reference-archive /references/Puyo_Puyo_Mega_Drive_-_English_-_V1.1.7z --check --work-dir /scratch/localization --report /evidence/localization.json
```

`--check` regenerates every table in a disposable directory, compares the
complete files with the committed versions and reports SHA256 identities.
It then parses every committed `uint8_t` initializer in the five `.inc` files,
including designated rows and implicit zero initialization, plus the packed
rank offset/XOR recipe. For each table it reports the exact longest common
contiguous substring against the raw cartridge **and every decoded original
graphics asset**, with offsets and sample bytes in JSON. A suffix automaton
indexes one corpus at a time; no sampling or rolling-hash approximation is used.
Duplicate decoded originals share an index but retain each asset name.
The corpus decodes the 12 graphics assets only; compressed story, tutorial and ending fonts are not decoded by this byte check.

No common match is hidden by an entropy filter. Constant byte masks, short
periodic patterns and expected/target layout fields are labelled. A second
statistic reports the longest nontrivial run of at least sixteen bytes, so a
longer zero/mask run cannot hide it. The field name `nontrivial` describes
only that syntactic filter: one nonzero boundary byte followed by blank slots
can still qualify (the source report includes such a 384-byte match). It is
not proof of meaningful copied asset data. These classifications do not claim zero
shared bytes, change the true maximum or establish ownership from a byte
match alone. Inspect any substantive run with its generator and runtime use:
XOR differences are not replacement asset bytes, and expected-byte guards
are comparison metadata. Complete retail data must still come from the
player's image.

Add `--package-dir /staging/PuyoPuyoRecomp` to include every file in one actual
staged package. The report labels those separately; compiled-game-code,
padding and licence-text coincidences require source/provenance review and
must not be misreported as an embedded runtime asset. The source maps stay
in the repository; the player package carries the translation credits and
notices only.

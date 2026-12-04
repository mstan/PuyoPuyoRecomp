"""Authored rank strings and changed-initials recipe from the checked reference."""
from pathlib import Path
import hashlib
from .common import check_images, u32

STRINGS = (
    ("rank_enter_your", "ENTER YOUR"),
    ("rank_initials", "INITIALS!"),
    ("rank_story_mode", " STORY MODE "),
    ("rank_endless_mode", "ENDLESS MODE"),
)

def encode(text):
    special = {" ": 0, ".": 27, "!": 28}
    return bytes((ord(c) - ord("A") + 1) if "A" <= c <= "Z" else special[c]
                 for c in text) + bytes((255,))

def generate(original: bytes, reference: bytes, output_dir: Path):
    check_images(original, reference)
    (output_dir / "game").mkdir(parents=True, exist_ok=True)
    lines = ["/* English text and the changed-initials recipe from Scrambled-Beans'",
             " * Puyo Puyo V1.1 USA translation (source ac98f0b7). See NOTICES/ and",
             " * translations/RANK_COVERAGE.md. Unchanged retail tables are never embedded.",
             " * Font_Rank: space=0, A..Z=1..26, period=27, exclamation=28, end=255. */"]
    positions = {}
    for name, text in STRINGS:
        data = encode(text)
        where = reference.find(data)
        if where < 0:
            raise ValueError("Expected rank wording is absent from V1.1: " + text)
        positions[name] = where
        lines += ["static const uint8_t " + name + "[] = {",
                  "    " + ",".join(str(v) for v in data), "};"]
    source = u32(original, 0x33c)
    target = u32(reference, 0x33c)
    if source != 0x352:
        raise ValueError("Unexpected original default-scoreboard pointer")
    changes = [(i, original[source+i] ^ reference[target+i]) for i in range(160)
               if original[source+i] != reference[target+i]]
    if len(changes) != 11 or any(i % 16 >= 3 for i, _ in changes):
        raise ValueError("Default-score differences are not the eleven initials bytes")
    lines += ["", "/* Byte offset/XOR in the original 160-byte default scoreboard. Only eleven",
              " * initial letters change. Scores, blocks, padding and all other bytes come",
              " * from the player's original cartridge at its normal initialization copy. */",
              "static const struct { uint8_t offset, bits; } rank_default_initial_xor[] = {"]
    lines += ["    " + ",".join("{%d,%d}" % pair for pair in changes[:6]) + ",",
              "    " + ",".join("{%d,%d}" % pair for pair in changes[6:]), "};", "",
              "static const struct { uint32_t source, size; uint8_t hash[32]; } rank_guards[] = {"]
    for i, (at, size) in enumerate(((0x352,160),(0xb718,6),(0xb71e,11),(0xbd6a,10),(0xbd74,9))):
        digest = hashlib.sha256(original[at:at+size]).digest()
        lines.append("    {0x%X,%d,{" % (at,size) + ",".join("0x%02x"%b for b in digest) + "}}" + ("," if i != 4 else ""))
    lines.append("};")
    (output_dir / "game/localization_rank.inc").write_text("\n".join(lines)+"\n", encoding="utf-8", newline="\n")
    return {"strings": positions, "initials_changes": len(changes)}

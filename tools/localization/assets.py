"""Author original-relative English artwork recipes; not a build/runtime step.

The caller supplies immutable original Japanese and V1.1 English reference
bytes. Only differences and hashes are emitted. Runtime reconstructs from the
player's original cartridge, never from this reference image.
"""
from pathlib import Path
import argparse
import hashlib
import json

ORIGINAL_SHA256 = "963abf6672c5875b26fd4cd010aa6d280ba9fe3081be46ec86b399e61262b167"
REFERENCE_SHA256 = "7dc0045953df45fe8486a3e6b07bc09808df2a4cc84fad2af822149125fc943f"
SPECS = (
    ("title", 0x16C4, 0, None), ("menu", 0x175E, 0, None),
    ("options", 0x17C6, 0xA000, None), ("cast", 0x1BE6, 0xA000, None),
    ("upper", 0x16CC, 0xA000, "upper"), ("battle", 0x1D7C, 0xA000, "battle"),
    ("story", 0x1988, 0xA000, "story"), ("continue", 0x1A36, 0, None),
    ("highscores", 0x1D0A, 0x6000, None), ("cabin", 0x1D74, 0, None),
    ("toy", 0x164E, 0, None), ("winlose", None, 0x4000, None),
)


def word(data, at):
    return int.from_bytes(data[at:at + 2], "big")


def long(data, at):
    return int.from_bytes(data[at:at + 4], "big")


def decode(data, at):
    """Decode the original title's bounded byte-LZ format."""
    start, out = at, bytearray()
    while at < len(data):
        control = data[at]
        at += 1
        if not control:
            return bytes(out), at - start
        if control < 128:
            if at + control > len(data):
                raise ValueError("Incomplete compressed asset")
            out.extend(data[at:at + control])
            at += control
        else:
            if at >= len(data):
                raise ValueError("Incomplete compressed backreference")
            distance = data[at] + 1
            at += 1
            if distance > len(out):
                raise ValueError("Asset reads an unseeded ring byte")
            for _ in range((control & 127) + 3):
                out.append(out[-distance])
        if len(out) > 0x10000:
            raise ValueError("Asset exceeds the original upload allocation")
    raise ValueError("Missing compressed terminator")


def decode_original_assets(original):
    """Return each of the twelve adapted assets' original decoded bytes."""
    return {name: decode(original, long(original, command + 4) if command is not None
                         else 0x27800)[0]
            for name, command, _, _ in SPECS}


def generate(original, reference, output_dir):
    """Write game/localization_assets.inc beneath output_dir and return metadata."""
    if hashlib.sha256(original).hexdigest() != ORIGINAL_SHA256:
        raise ValueError("Expected the original Japanese cartridge")
    if hashlib.sha256(reference).hexdigest() != REFERENCE_SHA256:
        raise ValueError("Expected the credited V1.1 USA reference")
    output_dir = Path(output_dir)
    lines = ["/* Authored English operations: retain/copy player-owned original bytes,",
             " * fill cleared/painted areas, then apply only remaining XOR differences.",
             " * No original tile/mapping replacement arrays are compiled. Reproduce",
             " * with the committed authoring tool; credits: translations/README.md. */"]
    # COPY recipes name immutable decoded originals, or the original raw ROM.
    # Prefer a decoded source to a coincidental byte match in compressed data.
    copy_sources = list(decode_original_assets(original).values()) + [original]
    copy_index = {}
    for source_index, blob in enumerate(copy_sources):
        for at in range(max(0, len(blob) - 7)):
            key = blob[at:at + 8]
            if key not in copy_index:
                copy_index[key] = (source_index, at)

    def fill_length(data, at):
        end = at + 1
        while end < len(data) and data[end] == data[at]:
            end += 1
        return end - at

    def copy_at(data, at):
        if at + 8 > len(data):
            return None
        found = copy_index.get(data[at:at + 8])
        if found is None:
            return None
        source_index, start = found
        blob = copy_sources[source_index]
        size = 8
        while at + size < len(data) and start + size < len(blob) and data[at + size] == blob[start + size]:
            size += 1
        return source_index, start, size

    operation_counts = {"xor": 0, "fill": 0, "copy": 0}

    def data(name, payload):
        lines.append("static const uint8_t " + name + "[] = {")
        # C does not permit zero-sized arrays: an unused zero sentinel is metadata.
        values = payload or bytes(1)
        for at in range(0, len(values), 16):
            lines.append("    " + ", ".join("0x%02x" % b for b in values[at:at + 16]) + ",")
        lines.append("};")

    def digest(payload):
        return "{" + ", ".join("0x%02x" % b for b in hashlib.sha256(payload).digest()) + "}"

    def emit_recipe(name, old, new):
        # FILL is an authored paint/clear operation on at least a full 4-byte
        # graphics row. COPY names an existing >=8-byte player-owned block.
        # Neither operation stores the old bytes that a raw XOR erase would.
        operations, packed = [], bytearray()
        at = 0
        while at < len(new):
            previous = old[at] if at < len(old) else 0
            if previous == new[at]:
                at += 1
                continue
            size = fill_length(new, at)
            if size >= 4:
                operations.append((at, size, new[at], 1, 0))
                operation_counts["fill"] += 1
                at += size
                continue
            copied = copy_at(new, at)
            if copied is not None:
                source_index, source_at, size = copied
                operations.append((at, size, source_at, 2, source_index))
                operation_counts["copy"] += 1
                at += size
                continue
            start, offset = at, len(packed)
            while at < len(new):
                value = new[at] ^ (old[at] if at < len(old) else 0)
                if not value or fill_length(new, at) >= 4 or copy_at(new, at) is not None:
                    break
                packed.append(value)
                at += 1
            if at == start:
                raise ValueError("Authoring made no progress")
            operations.append((start, at - start, offset, 0, 0))
            operation_counts["xor"] += 1
        rebuilt = bytearray(old[:len(new)])
        rebuilt.extend(bytes(len(new) - len(rebuilt)))
        for start, size, operand, kind, source_index in operations:
            if kind == 1:
                rebuilt[start:start + size] = bytes([operand]) * size
            elif kind == 2:
                rebuilt[start:start + size] = copy_sources[source_index][operand:operand + size]
            else:
                for relative in range(size):
                    rebuilt[start + relative] ^= packed[operand + relative]
        if bytes(rebuilt) != new:
            raise ValueError("Inexact reconstruction: " + name)
        data(name + "_xor", packed)
        lines.append("static const PuyoAssetRun " + name + "_runs[] = {")
        for start, size, operand, kind, source_index in operations or [(0, 0, 0, 0, 0)]:
            lines.append("    {%du, %du, %du, %du, %du}," %
                         (start, size, operand, kind, source_index))
        lines.append("};")
        return len(packed), len(operations)

    assets = []
    for name, command, destination, context in SPECS:
        source = long(original, command + 4) if command is not None else 0x27800
        target = long(reference, command + 4) if command is not None else long(reference, 0x605C)
        old, consumed = decode(original, source)
        new, _ = decode(reference, target)
        if len(old) > len(new) or destination + len(new) > 0xC000:
            raise ValueError("Invalid reference allocation: " + name)
        payload, runs = emit_recipe("asset_" + name, old, new)
        assets.append(dict(name=name, source=source, compressed_size=consumed,
                           original_size=len(old), size=len(new), destination=destination,
                           context={None: 0, "upper": 1, "battle": 2, "story": 3}[context],
                           original_hash=digest(original[source:source + consumed]),
                           target_hash=digest(new), payload=payload, runs=runs,
                           reference_source=target))
    lines.append("static const PuyoAssetDefinition puyo_asset_definitions[] = {")
    for item in assets:
        lines.append('    {"%s", 0x%Xu, %du, %du, %du, 0x%Xu, %du,' %
                     (item["name"], item["source"], item["compressed_size"],
                      item["original_size"], item["size"], item["destination"], item["context"]))
        lines.append("     " + item["original_hash"] + ", " + item["target_hash"] + ",")
        lines.append("     asset_%s_runs, %du, asset_%s_xor, %du}," %
                     (item["name"], item["runs"], item["name"], item["payload"]))
    lines.append("};")

    hooks = (0xC82, 0xCB6, 0xCCE, 0x156AA, 0x156B6, 0xF080, 0xF082,
             0xF0AA, 0xF0B8, 0xF0C0, 0xF0C2, 0xF0C4, 0xB13E, 0xB1D8, 0xC6A8, 0x36B4)
    lines.append("static const struct { uint32_t pc; uint16_t opcode; } puyo_asset_hook_sites[] = {")
    for pc in hooks:
        lines.append("    {0x%Xu, 0x%04Xu}," % (pc, word(original, pc)))
    lines.append("};")

    headers = [0x17548, 0x17446, 0x17452]
    headers += [at - 2 for at in (0x1724C, 0x17258, 0x17264, 0x17270,
                0x1728E, 0x1729A, 0x172A6, 0x172B2, 0x172D0, 0x172DC,
                0x172E8, 0x172F4, 0x17312, 0x1731E, 0x1732A, 0x17336)]
    headers += [0x176A4, 0x176B0, 0x176BC, 0x176C8, 0x176D4, 0x176E0, 0x176EC, 0x176F8]
    records, record_ids, maps, patches = [], {}, [], []

    def record(source, old_size, new):
        key = (source, old_size, new)
        if key in record_ids:
            return record_ids[key]
        identity = len(records)
        old = original[source:source + old_size] if old_size else b""
        payload, runs = emit_recipe("record_%d" % identity, old, new)
        records.append(dict(source=source, original_size=old_size, size=len(new),
                            original_hash=digest(old), target_hash=digest(new),
                            payload=payload, runs=runs))
        record_ids[key] = identity
        return identity

    for header in headers:
        if word(original, header) != 4 or word(reference, header) != 4:
            raise ValueError("Unexpected original plane command")
        source, target = long(original, header + 6), long(reference, header + 6)
        old_size = original[header + 2] * original[header + 3]
        size = reference[header + 2] * reference[header + 3]
        maps.append((header, record(source, old_size, reference[target:target + size])))
        for start, count in ((header + 2, 4), (header + 10, 2)):
            before, after = original[start:start + count], reference[start:start + count]
            if before != after:
                patches.append((start, before, after))

    fields = [0x113D8, 0x113DC, 0x11724, 0x11728, 0x1172C, 0x13826,
              0x13896, 0x1389A, 0x1318C, 0x13190, 0x13194]
    fields += [0x11BDE + 4 * i for i in range(8)]
    specs = [(field, long(original, field), long(reference, field)) for field in fields]
    for field in (0x112F2, 0x112DE):
        old, new = long(original, field), long(reference, field)
        specs += [(old + 4 * i, long(original, old + 4 * i), long(reference, new + 4 * i))
                  for i in range(10)]
    sprites = []
    for field, source, target in specs:
        count = word(reference, target)
        if not 0 < count <= 80:
            raise ValueError("Invalid sprite count")
        size, old_count = 2 + count * 8, word(original, source) if source + 2 <= len(original) else 0
        old_size = 2 + old_count * 8 if 0 < old_count <= 80 and source + 2 + old_count * 8 <= len(original) else 0
        new = reference[target:target + size]
        if old_size == size and original[source:source + size] == new:
            continue
        sprites.append((field, source, record(source, old_size, new)))

    lines.append("static const PuyoRecordDefinition puyo_record_definitions[] = {")
    for index, item in enumerate(records):
        lines.append("    {0x%Xu, %du, %du, %s, %s," %
                     (item["source"], item["original_size"], item["size"],
                      item["original_hash"], item["target_hash"]))
        lines.append("     record_%d_runs, %du, record_%d_xor, %du}," %
                     (index, item["runs"], index, item["payload"]))
    lines.append("};")
    lines.append("static const PuyoMapDefinition puyo_map_definitions[] = {")
    for header, identity in maps:
        lines.append("    {0x%Xu, %du}," % (header, identity))
    lines.append("};")
    lines.append("static const PuyoSpriteDefinition puyo_sprite_definitions[] = {")
    for field, source, identity in sprites:
        lines.append("    {0x%Xu, 0x%Xu, %du}," % (field, source, identity))
    lines.append("};")

    for start, count in ((0x17500, 2), (0x17340, 2), (0xC816, 16)):
        before, after = original[start:start + count], reference[start:start + count]
        if before != after:
            patches.append((start, before, after))
    for index, (_, before, after) in enumerate(patches):
        data("layout_%d_before" % index, before)
        data("layout_%d_after" % index, after)
    lines.append("static const PuyoLayoutPatch puyo_layout_patches[] = {")
    for index, (start, before, _) in enumerate(patches):
        lines.append("    {0x%Xu, %du, layout_%d_before, layout_%d_after}," %
                     (start, len(before), index, index))
    lines.append("};")

    destination = output_dir / "game/localization_assets.inc"
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_bytes(("\n".join(lines) + "\n").encode("ascii"))
    return dict(reference_sha256=REFERENCE_SHA256, assets=assets,
                maps=[dict(header=h, record=i) for h, i in maps],
                sprites=[dict(field=f, source=s, record=i) for f, s, i in sprites],
                records=records, layout_patches=[dict(offset=p, bytes=len(b)) for p, b, _ in patches],
                payload_bytes=sum(a["payload"] for a in assets) + sum(a["payload"] for a in records),
                operation_counts=operation_counts)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--original", type=Path, required=True)
    parser.add_argument("--reference", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    args = parser.parse_args()
    result = generate(args.original.read_bytes(), args.reference.read_bytes(), args.output_dir)
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()

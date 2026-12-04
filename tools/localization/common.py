"""Bounded authoring readers for the original cartridge and public reference."""
import hashlib
import struct

ORIGINAL_SHA256 = "963abf6672c5875b26fd4cd010aa6d280ba9fe3081be46ec86b399e61262b167"
REFERENCE_SHA256 = "7dc0045953df45fe8486a3e6b07bc09808df2a4cc84fad2af822149125fc943f"
ARCHIVE_SHA256 = "0b75d06b0ac1f0a01adedd090e6ae8cdd5afaf7e2dfcd5e69531dd024476c1cd"

def u16(data, address):
    return struct.unpack_from(">H", data, address)[0]

def u32(data, address):
    return struct.unpack_from(">I", data, address)[0]

def check_images(original, reference):
    if len(original) != 0x80000 or hashlib.sha256(original).hexdigest() != ORIGINAL_SHA256:
        raise ValueError("Expected the original Japanese cartridge (CRC32 7F26614E)")
    if len(reference) != 0x100000 or hashlib.sha256(reference).hexdigest() != REFERENCE_SHA256:
        raise ValueError("The V1.1 USA reference image does not match the credited release")

def decode(data, source):
    """Return (decoded bytes, consumed bytes) for the game's bounded LZ stream."""
    start = source
    output = bytearray()
    while source < len(data):
        control = data[source]
        source += 1
        if not control:
            return bytes(output), source - start
        count = control if control < 128 else (control & 127) + 3
        if len(output) + count > 0x10000:
            raise ValueError("Decoded asset exceeds the game's format bound")
        if control < 128:
            if source + count > len(data):
                raise ValueError("Truncated literal asset data")
            output.extend(data[source:source + count])
            source += count
        else:
            if source >= len(data):
                raise ValueError("Truncated copy distance")
            distance = data[source] + 1
            source += 1
            if distance > len(output):
                raise ValueError("Asset copy reads before initialized output")
            for _ in range(count):
                output.append(output[-distance])
    raise ValueError("Missing asset terminator")


def original_copies(data, candidates, minimum=8):
    """Find unchanged spans in semantically related original records.

    candidates is (ROM offset, original record bytes), never a search over
    unrelated code. Return a zero-placeholder template and guarded COPY
    metadata; the actual original bytes remain a runtime image dependency.
    """
    template = bytearray(data)
    copies = []
    at = 0
    while at + minimum <= len(data):
        best = None
        prefix = data[at:at+minimum]
        for source, original in candidates:
            found = original.find(prefix)
            while found >= 0:
                size = minimum
                while at+size < len(data) and found+size < len(original) and data[at+size] == original[found+size]:
                    size += 1
                if best is None or size > best[1]:
                    best = (source+found, size, original[found:found+size])
                found = original.find(prefix, found+1)
        if best is None:
            at += 1
            continue
        source, size, original = best
        copies.append(dict(offset=at, source=source, size=size,
                           sha256=hashlib.sha256(original).digest()))
        template[at:at+size] = bytes(size)
        at += size
    return bytes(template), copies

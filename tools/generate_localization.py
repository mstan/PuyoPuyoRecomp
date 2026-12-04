#!/usr/bin/env python3
"""Reproduce Puyo's built-in localization data from read-only authoring inputs.

This tool is for maintainers. The game's build and players never invoke it.
The original cartridge remains unchanged. The official translation archive is
read as reference content; its IPS is applied only to an in-memory reference,
not to the recompiler input or any file.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from localization import assets, battle, rank, story, text
from localization.common import ARCHIVE_SHA256, check_images

MODULES = (assets, battle, rank, story, text)


def ips_reference(original, patch):
    if not patch.startswith(b"PATCH"):
        raise ValueError("The archive member is not an IPS reference patch")
    output = bytearray(original)
    at = 5
    while True:
        if at + 3 > len(patch):
            raise ValueError("Truncated IPS reference patch")
        address = patch[at:at+3]
        at += 3
        if address == b"EOF":
            if at + 3 == len(patch):
                final_size = int.from_bytes(patch[at:at+3], "big")
                if final_size > 0x200000:
                    raise ValueError("Unexpected IPS reference size")
                del output[final_size:]
                output.extend(bytes(max(0, final_size-len(output))))
            elif at != len(patch):
                raise ValueError("Unexpected IPS trailing data")
            return bytes(output)
        offset = int.from_bytes(address, "big")
        if at + 2 > len(patch):
            raise ValueError("Truncated IPS record")
        size = int.from_bytes(patch[at:at+2], "big")
        at += 2
        if size:
            payload = patch[at:at+size]
            if len(payload) != size:
                raise ValueError("Truncated IPS record data")
            at += size
        else:
            if at + 3 > len(patch):
                raise ValueError("Truncated IPS repeated byte")
            size = int.from_bytes(patch[at:at+2], "big")
            payload = patch[at+2:at+3] * size
            at += 3
        if offset + size > 0x200000:
            raise ValueError("IPS record exceeds the expected reference bound")
        output.extend(bytes(max(0, offset+size-len(output))))
        output[offset:offset+size] = payload


def read_reference(original, archive, seven_zip):
    with archive.open("rb") as stream:
        digest = hashlib.file_digest(stream, "sha256").hexdigest()
    if digest != ARCHIVE_SHA256:
        raise ValueError("Use the credited official V1.1 archive; its SHA256 differs")
    executable = seven_zip or shutil.which("7z") or shutil.which("7zz")
    if not executable:
        raise ValueError("7-Zip is required for authoring; pass --seven-zip if it is not on PATH")
    result = subprocess.run([str(executable), "x", "-so", "-bso0", "-bsp0", "-bd",
                             str(archive), "Puyo Puyo (Mega Drive) - English - V1,1/Puyo Puyo (English).ips"],
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if result.returncode:
        raise ValueError("Could not read the official reference patch from the archive: " +
                         result.stderr.decode("utf-8", "replace").strip())
    reference = ips_reference(original, result.stdout)
    check_images(original, reference)
    return reference


def generate(original, reference, output):
    output.mkdir(parents=True, exist_ok=True)
    return {module.__name__.split(".")[-1]: module.generate(original, reference, output)
            for module in MODULES}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rom", type=Path, required=True, help="Original Japanese cartridge, read-only")
    parser.add_argument("--reference-archive", type=Path, required=True,
                        help="Official Puyo_Puyo_Mega_Drive_-_English_-_V1.1.7z, read-only")
    parser.add_argument("--seven-zip", type=Path, help="Installed 7z/7zz executable")
    parser.add_argument("--output-dir", type=Path, default=Path(__file__).resolve().parents[1],
                        help="Title source root receiving game/localization_*.inc")
    parser.add_argument("--check", action="store_true",
                        help="Reproduce into scratch, compare every .inc, and report exact shared-byte runs")
    parser.add_argument("--package-dir", type=Path,
                        help="Also inspect every file in this one staged package; requires --check")
    parser.add_argument("--work-dir", type=Path,
                        help="Scratch parent for --check; defaults beside --output-dir")
    parser.add_argument("--report", type=Path, help="Write the complete authoring/check JSON outside the package")
    args = parser.parse_args()
    if args.package_dir is not None and not args.check:
        parser.error("--package-dir requires --check")
    original = args.rom.read_bytes()
    reference = read_reference(original, args.reference_archive, args.seven_zip)
    if args.check:
        output = args.output_dir.resolve()
        work = args.work_dir or output.parent / (output.name + ".localization-work")
        work.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix="puyo-localization-", dir=work) as scratch:
            generated = Path(scratch)
            details = generate(original, reference, generated)
            differences = []
            for path in sorted((generated / "game").glob("localization_*.inc")):
                expected = args.output_dir / "game" / path.name
                if not expected.exists() or expected.read_bytes() != path.read_bytes():
                    differences.append(path.name)
                else:
                    print("REPRODUCIBLE", path.name, hashlib.sha256(path.read_bytes()).hexdigest(), flush=True)
            if differences:
                raise ValueError("Generated tables differ: " + ", ".join(differences))
        from localization.check import audit
        details["byte_check"] = audit(args.output_dir, original,
                                       assets.decode_original_assets(original), args.package_dir)
    else:
        details = generate(original, reference, args.output_dir)
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(details, indent=2)+"\n", encoding="utf-8", newline="\n")
    print("Reference inputs unchanged; authoring output complete.", flush=True)
    return 0

if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, OSError) as error:
        print("localization authoring: " + str(error), file=sys.stderr)
        raise SystemExit(1)

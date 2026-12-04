"""Exact longest common substring reports for committed tables/package files.

A suffix automaton indexes one original corpus at a time. Querying each table
is linear in its byte length. No hash collisions, fixed sampling or raw-ROM-
only assumption is used. Equal strings can be guards, padding or coincidence;
this reports their bytes/offsets honestly instead of treating a match alone
as evidence that a retail asset was embedded.
"""
from array import array
from pathlib import Path
import hashlib
import re

class SuffixIndex:
    def __init__(self, data):
        self.edges = [{}]
        self.links = array("i", [-1])
        self.lengths = array("I", [0])
        self.positions = array("i", [-1])
        last = 0
        for pos, value in enumerate(data):
            current = len(self.edges)
            self.edges.append({})
            self.lengths.append(self.lengths[last] + 1)
            self.links.append(0)
            self.positions.append(pos)
            previous = last
            while previous >= 0 and value not in self.edges[previous]:
                self.edges[previous][value] = current
                previous = self.links[previous]
            if previous >= 0:
                target = self.edges[previous][value]
                if self.lengths[previous] + 1 == self.lengths[target]:
                    self.links[current] = target
                else:
                    clone = len(self.edges)
                    self.edges.append(self.edges[target].copy())
                    self.lengths.append(self.lengths[previous] + 1)
                    self.links.append(self.links[target])
                    self.positions.append(self.positions[target])
                    while previous >= 0 and self.edges[previous].get(value) == target:
                        self.edges[previous][value] = clone
                        previous = self.links[previous]
                    self.links[target] = self.links[current] = clone
            last = current

    def longest(self, data):
        state = length = best = complex_best = 0
        source_end = query_end = complex_source_end = complex_query_end = -1
        periodic = [0, 0, 0, 0, 0]
        for pos, value in enumerate(data):
            # Keep the longest suffix having period 1, 2, 3 or 4. This lets
            # the report find a shorter nontrivial match even when a longer
            # uniform-mask or implicit-zero match dominates the same table.
            for period in (1, 2, 3, 4):
                if pos < period:
                    periodic[period] = pos + 1
                elif value == data[pos-period]:
                    periodic[period] += 1
                else:
                    periodic[period] = period
            while state and value not in self.edges[state]:
                state = self.links[state]
                length = self.lengths[state]
            target = self.edges[state].get(value)
            if target is None:
                state = length = 0
            else:
                state = target
                length += 1
                if length > best:
                    best = length
                    source_end = self.positions[state]
                    query_end = pos
                if length >= 16 and length > complex_best and all(
                        length > periodic[period] for period in (1, 2, 3, 4)):
                    complex_best = length
                    complex_source_end = self.positions[state]
                    complex_query_end = pos
        return {"length": best, "source_offset": source_end-best+1,
                "table_offset": query_end-best+1,
                "nontrivial": {"length": complex_best,
                               "source_offset": complex_source_end-complex_best+1,
                               "table_offset": complex_query_end-complex_best+1}}

NUMBER = re.compile(r"(?<![A-Za-z0-9_])(?:0[xX][0-9a-fA-F]+|[0-9]+)[uUlL]*")
ARRAY = re.compile(r"static\s+const\s+uint8_t\s+(\w+)\s*((?:\[[^]]*\]\s*)+)="
                   r"\s*\{(.*?)\};", re.S)

def numbers(text):
    return [int(re.sub(r"[uUlL]+$", "", match.group()), 0)
            for match in NUMBER.finditer(text)]

def source_tables(root):
    result = []
    for path in sorted((root / "game").glob("localization_*.inc")):
        text = re.sub(r"/\*.*?\*/|//[^\n]*", "", path.read_text(encoding="utf-8"), flags=re.S)
        for match in ARRAY.finditer(text):
            name, dimensions, body = match.groups()
            dims = re.findall(r"\[([^]]*)\]", dimensions)
            if len(dims) == 1:
                values = numbers(body)
                size = int(dims[0], 0) if dims[0].strip() else len(values)
                if len(values) > size:
                    raise ValueError("Too many initializer bytes: " + name)
                data = bytes(values) + bytes(size-len(values))
            elif len(dims) == 2:
                width = int(dims[1], 0)
                rows, next_row = {}, 0
                for row in re.finditer(r"(?:\[([0-9]+)\]\s*=\s*)?\{([^{}]*)\}", body):
                    index = int(row[1]) if row[1] is not None else next_row
                    values = numbers(row[2])
                    if len(values) > width:
                        raise ValueError("Initializer row too wide: " + name)
                    rows[index] = bytes(values) + bytes(width-len(values))
                    next_row = index + 1
                count = int(dims[0], 0) if dims[0].strip() else max(rows, default=-1)+1
                if any(index >= count for index in rows):
                    raise ValueError("Initializer row outside array: " + name)
                data = b"".join(rows.get(i, bytes(width)) for i in range(count))
            else:
                raise ValueError("Unsupported byte table dimensions: " + name)
            if any(token in name for token in ("_before", "_after")):
                role = "guarded layout metadata"
            elif "xor" in name or "delta" in name:
                role = "authored XOR differences"
            else:
                role = "authored English text, glyph or control data"
            result.append({"id": path.relative_to(root).as_posix()+":"+name,
                           "role": role, "bytes": data})
        # This recipe is a packed pair of byte fields, not a uint8_t array.
        special = re.search(r"rank_default_initial_xor\[\]\s*=\s*\{(.*?)\};", text, re.S)
        if special:
            result.append({"id": path.relative_to(root).as_posix()+":rank_default_initial_xor",
                           "role": "authored offset/XOR recipe", "bytes": bytes(numbers(special[1]))})
    return result

def describe(data, match, role):
    length, at = match["length"], match["table_offset"]
    shared = data[at:at+length]
    if not shared:
        category = "no common byte"
    elif len(set(shared)) == 1:
        category = "constant-byte run (0x%02x)" % shared[0]
    elif any(shared == (shared[:p]*((length+p-1)//p))[:length] for p in (2,3,4) if length >= 2*p):
        category = "short-period repeated pattern"
    elif role == "guarded layout metadata":
        category = "expected/target layout fields; not an asset payload"
    elif length < 16:
        category = "short byte coincidence (<16)"
    else:
        category = "nontrivial shared run; inspect recipe and runtime use"
    result = dict(match, category=category, sample_hex=shared[:32].hex())
    if "nontrivial" in match:
        result["nontrivial"] = describe(data, match["nontrivial"], role)
    return result

def audit(root, original, decoded, package_dir=None):
    tables = source_tables(root)
    if package_dir is not None:
        files = sorted(path for path in package_dir.rglob("*") if path.is_file())
        if len(files) > 2048 or sum(path.stat().st_size for path in files) > 256*1024*1024:
            raise ValueError("Package check is limited to one package (2048 files / 256 MiB)")
        tables += [{"id": "package:"+path.relative_to(package_dir).as_posix(),
                    "role": "packaged file; inspect source/code provenance", "bytes": path.read_bytes()}
                   for path in files]
    rows = [{"table": table["id"], "role": table["role"], "size": len(table["bytes"]),
             "sha256": hashlib.sha256(table["bytes"]).hexdigest(), "decoded_original": {}}
            for table in tables]
    raw = SuffixIndex(original)
    for row, table in zip(rows, tables):
        row["raw_original"] = describe(table["bytes"], raw.longest(table["bytes"]), table["role"])
    del raw
    # Identical original fonts occur under several asset names. Index once,
    # but retain a named result for every original asset in the report.
    groups = {}
    for name, data in decoded.items():
        groups.setdefault(data, []).append(name)
    for data, names in groups.items():
        index = SuffixIndex(data)
        for row, table in zip(rows, tables):
            match = describe(table["bytes"], index.longest(table["bytes"]), table["role"])
            for name in names:
                row["decoded_original"][name] = match
        del index
    def largest(field, nontrivial=False, payloads_only=False):
        choices = []
        for row in rows:
            if payloads_only and row["role"] == "guarded layout metadata":
                continue
            matches = [("raw",row["raw_original"])] if field == "raw" else row["decoded_original"].items()
            for name, match in matches:
                if nontrivial:
                    match = match["nontrivial"]
                choices.append(dict(table=row["table"], role=row["role"], corpus=name, **match))
        return max(choices, key=lambda item:item["length"], default={"length":0})
    result = {"method": "Exact suffix-automaton longest common substring, every committed byte table versus raw original and every decoded original asset; includes implicit zero initializers. Matches are reported, never silently excluded by entropy.",
              "raw_rom_sha256": hashlib.sha256(original).hexdigest(),
              "decoded_assets": {name: {"size":len(data),"sha256":hashlib.sha256(data).hexdigest()} for name,data in decoded.items()},
              "tables": rows, "longest_raw":largest("raw"), "longest_decoded":largest("decoded"),
              "longest_nontrivial_payload_raw":largest("raw", True, True),
              "longest_nontrivial_payload_decoded":largest("decoded", True, True)}
    for row in rows:
        raw = row["raw_original"]
        decoded_summary = ",".join(name+":"+str(value["length"]) for name,value in row["decoded_original"].items())
        print("TABLE %s bytes=%d raw=%d raw_nontrivial=%d [%s] decoded={%s}" %
              (row["table"],row["size"],raw["length"],raw["nontrivial"]["length"],raw["category"],decoded_summary), flush=True)
    print("LONGEST_RAW", result["longest_raw"], flush=True)
    print("LONGEST_DECODED", result["longest_decoded"], flush=True)
    print("LONGEST_NONTRIVIAL_PAYLOAD_RAW", result["longest_nontrivial_payload_raw"], flush=True)
    print("LONGEST_NONTRIVIAL_PAYLOAD_DECODED", result["longest_nontrivial_payload_decoded"], flush=True)
    return result

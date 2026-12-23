"""Read-only compatibility checks for the Steam 4.1.9 interaction routes."""
import argparse
from collections import Counter
import csv
import hashlib
import mmap
from pathlib import Path
import re
import struct
import sys
from typing import NamedTuple

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
STATION = {"Craft", "Trade", "Native", "Collect", "Hold", "Talk"}
DIRECT = {"Animal", "Capture", "Chest", "Door", "Interior", "Key", "Puzzle", "Talk", "Root"}
STATUSES = ("independent", "shared", "missing", "verify")


class Object(NamedTuple):
    name: str
    parent: int
    other: frozenset


class Rule(NamedTuple):
    name: str
    parent: int
    status: str
    route: str
    check: str


def require(condition, message):
    if not condition:
        raise ValueError(message)


def read_objects(data):
    """Parse only object names, immediate parents and Other event numbers."""
    def word(pos, section):
        require(section[0] <= pos <= section[1] - 4, "pointer outside section")
        return struct.unpack_from("<I", data, pos)[0]

    def pointers(pos, section):
        count = word(pos, section)
        require(count <= (section[1] - pos - 4) // 4, "truncated pointer list")
        return [word(pos + 4 + i * 4, section) for i in range(count)]

    file = (0, len(data))
    require(data[:4] == b"FORM" and word(4, file) == len(data) - 8, "invalid FORM")
    sections = {}
    offset = 8
    while offset < len(data):
        tag = data[offset:offset+4]
        end = offset + 8 + word(offset + 4, file)
        require(end <= len(data) and tag not in sections, "invalid section")
        sections[tag] = (offset + 8, end)
        offset = end
    require(b"OBJT" in sections and b"STRG" in sections, "missing catalogue")
    objects, strings = sections[b"OBJT"], sections[b"STRG"]
    result = {}
    for i, pos in enumerate(pointers(objects[0], objects)):
        start = word(pos, objects)
        size = word(start - 4, strings)
        require(0 < size < 256 and start + size < strings[1] and data[start + size] == 0,
                f"invalid name at object {i}")
        name = data[start:start+size].decode("ascii")
        parent = word(pos + 24, objects)
        # This build has no physics vertices before the 15 event lists.
        events = pointers(pos + 80, objects)
        require(len(events) == 15, f"unexpected event layout for {name}")
        other = frozenset(word(p, objects) for p in pointers(events[7], objects))
        result[i] = Object(name, -100 if parent == 0xffffff9c else parent, other)
    return result


def rules():
    rows = {}
    with (HERE / "routes.csv").open(encoding="utf-8-sig", newline="") as src:
        for r in csv.DictReader(src):
            i = int(r["id"])
            require(i not in rows and r["status"] in STATUSES and r["check"],
                    f"invalid or duplicate audit rule {i}")
            require(r["route"] in STATION | DIRECT | {"NPC", "Review", "Boss", "Pickup", "Menu", "Automatic"},
                    f"unknown route for {i}")
            rows[i] = Rule(r["name"], int(r["parent"]), r["status"], r["route"], r["check"])
    return rows


def validate(objects, rows):
    def lineage(i):
        seen = set()
        while i != -100:
            require(i in objects and i not in seen, f"invalid object ancestry at {i}")
            seen.add(i)
            i = objects[i].parent
        return seen

    for i, rule in rows.items():
        obj = objects.get(i)
        require(obj and (obj.name, obj.parent) == (rule.name, rule.parent),
                f"expected {i} {rule.name} parent {rule.parent}, got {obj}")
        if rule.route in (STATION | DIRECT | {"NPC", "Pickup"}) - {"Root"}:
            required = (10, 11) if i == 65 else (10,) if rule.route in {"Pickup", "Capture"} else (11,)
            for event in required:
                require(any(event in objects[p].other for p in lineage(i)),
                        f"{obj.name} missing Other_{event}")
    result = rows.copy()
    for i, obj in objects.items():
        if i in rows:
            continue
        parents = lineage(i)
        if 47 in parents and 11 not in obj.other:
            result[i] = Rule(obj.name, obj.parent, "shared", "NPC", "Inherited NPC request checks")
        elif 11 in obj.other and i not in {2, 13, 325} and not parents.intersection({227, 238}):
            # Data, screenshot and mod controllers and UI events aren't world targets.
            raise ValueError(f"unclassified Other_11 handler {i} {obj.name}, review before mapping")
        elif parents.intersection({64, 80, 81}) and obj.name.startswith("obj"):
            result[i] = Rule(obj.name, obj.parent, "verify", "Review", "Check tool or passive behaviour")
    return result


def source_checks(rows, sources):
    # Treat a malformed table row as an error instead of silently parsing a subset.
    table = sources["couch_stations.h"]
    found = {}
    pattern = r'\{\s*(\d+)\s*,\s*"(\w+)"\s*,\s*"([^"]+)"\s*,\s*Route::(\w+)\s*\}'
    entries = re.search(r"\bentries\[\]\s*=\s*\{(.*?)\};", table, re.S)
    require(entries and not re.sub(pattern, "", entries[1]).replace(",", "").strip(),
            "unexpected station table format")
    for number, name, label, route in re.findall(pattern, entries[1]):
        i = int(number)
        require(i not in found, f"duplicate station {i}")
        found[i] = (name, route)
        if i == 134:
            require(label == "spirit forge", "incorrect Spirit Forge label")
    expected = {i: (r.name, r.route) for i, r in rows.items() if r.route in STATION}
    # Two puzzle objects also have a native action label in the station registry.
    for i in (193, 207):
        expected[i] = (rows[i].name, "Native")
    for i in sorted(found.keys() | expected.keys()):
        require(found.get(i) == expected.get(i),
                f"station {i} expected {expected.get(i)}, got {found.get(i)}")
    require("objSpiritCrystal" in sources["fixture"] and
            not any("objSpiritForge" in text for text in sources.values()),
            "Spirit Forge must resolve to objSpiritCrystal in both tests and game")
    for name in ("couch_items.cpp", "couch_craft.cpp", "couch_trade.cpp"):
        require("stations::Match(" in sources[name], f"{name} missing station lookup")
    # Resolve the current focus scan, including IDs hidden behind C++ constants.
    items = sources["couch_items.cpp"]
    constants = dict(re.findall(r"\b(k\w+|parStructure)\s*=\s*(\d+)\b", items + sources["yyc.h"]))
    focus = re.search(r"for\s*\(\s*int\s+parent\s*:\s*\{([^}]+)\}", items)
    require(focus, "focus scan changed, review parser")
    ids = set()
    for token in focus[1].split(","):
        token = token.strip().split("::")[-1]
        ids.add(int(constants.get(token, token)))
    expected_ids = {i for i, r in rows.items() if r.route in DIRECT} | {47}
    require(ids == expected_ids, f"unmatched focus IDs {sorted(ids ^ expected_ids)}")
    for name, i in [("kShrine", 131), ("kSlots", 132), ("kBeet", 167), ("kDrops", 281)]:
        require(constants.get(name) == str(i), f"expected {name} to point at {rows[i].name}")
    for name, body, route, pattern in (
        ("puzzle", items, "Puzzle", r"Piece\(int object\)\s*\{(.*?)default:"),
        ("boss", sources["couch_balance.h"], "Boss", r"Boss\(int object\)\s*\{(.*?)\}"),
    ):
        match = re.search(pattern, body, re.S)
        require(match, f"{name} mapping changed, review parser")
        mapped = set(map(int, re.findall(r"(?:case\s+|object\s*==\s*)(\d+)", match[1])))
        require(mapped == {i for i, r in rows.items() if r.route == route}, f"{name} IDs changed")


def sources():
    files = ("couch_stations.h", "couch_items.cpp", "couch_craft.cpp", "couch_trade.cpp", "couch_balance.h", "yyc.h")
    data = {n: (ROOT / "native/src" / n).read_text(encoding="utf-8-sig") for n in files}
    data["fixture"] = (ROOT / "tools/gametest/couch_craft_test/test.cpp").read_text(encoding="utf-8-sig")
    return {k: re.sub(r"//[^\n]*|/\*.*?\*/", "", v, flags=re.S) for k, v in data.items()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path, help="Path to the installed data.win")
    parser.add_argument("--list", choices=STATUSES + ("all",), help="Show classified objects")
    args = parser.parse_args()
    rows = rules()
    source_checks(rows, sources())
    pin = re.search(r"(?m)^\s*Data\s*=\s*'([0-9A-F]{64})'", (ROOT / "Deploy.ps1").read_text(encoding="utf-8-sig"))
    with args.data.open("rb") as file, mmap.mmap(file.fileno(), 0, access=mmap.ACCESS_READ) as data:
        require(pin and hashlib.sha256(data).hexdigest().upper() == pin[1],
                "unsupported data.win, use the Steam build pinned in Deploy.ps1")
        objects = read_objects(data)
    report = validate(objects, rows)
    counts = Counter(r.status for r in report.values())
    print(f"PASS {len(objects)} local objects, {len(rows)} curated rules, {len(report)} classified")
    print(", ".join(f"{key} {counts[key]}" for key in STATUSES))
    print("Static routing checks only. Runtime behaviour remains unverified.")
    for i, r in sorted(report.items()):
        if args.list in (r.status, "all"):
            print(f"{i:3} {r.name:30} {r.status:12} {r.route:10} {r.check}")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, csv.Error, KeyError) as exc:
        sys.exit(f"FAIL {exc}")

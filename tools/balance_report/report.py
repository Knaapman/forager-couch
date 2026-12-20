"""Read Forager Couch logs locally. Never open a game, save or network connection."""

import argparse
import json
import re
from collections import Counter
from pathlib import Path


STEPS_PER_MINUTE = 60 * 60
# IDs from couch_actor.cpp for Steam build 6160665. A P2 hit can also be
# harvesting a rock or tree. Never classify by tool, current room or HP.
BOSSES = {
    27: "Slime King", 32: "Skeleton King", 34: "Great Demon",
    36: "Thunder Elemental", 41: "Ice Wizard", 42: "Dark Beet", 45: "Toxic Guardian",
}
COUNTERS = ("steps", "xpBase", "xpAward", "hits", "damage", "meals", "revives", "falls")
RODS = ("rodAwards", "rodXp")
REMAINDER = ("otherBase", "otherAward")
OPTIONAL = ("p1Hits", "p1Damage", "pickups", "p1Scaled", "p2Scaled",
            "p1BossHits", "p2BossHits", "p1BossDamage", "p2BossDamage") + RODS
SEAT_COUNTERS = ("hits", "damage", "scaled", "bossHits", "bossDamage", "meals", "pickups", "falls", "revives")


def column(seat, metric):
    if seat == 2 and metric in ("hits", "damage"):
        return metric  # Preserve the original two-player names.
    return f"p{seat}{metric[0].upper()}{metric[1:]}"


SEAT_COLUMNS = tuple(column(seat, key) for seat in range(1, 5) for key in SEAT_COUNTERS)
PARTY_ONLY = tuple(key for key in SEAT_COLUMNS if key not in COUNTERS + OPTIONAL)
FRACTIONAL = {"xpBase", "xpAward", "damage", "rodXp"} | {
    key for key in SEAT_COLUMNS if key.endswith("Damage")
}
STAMP = re.compile(r"^\[t=\d+(?:\.\d+)?s\]\s+")
HIT = re.compile(
    r"P2 hit id=(\d{1,10}) tool=-?\d+ hp=(\d{1,12}(?:\.\d+)?) -> "
    r"(-?\d{1,12}(?:\.\d+)?)(?: destroyed)?(?: object=(\d{1,10}))?"
)
EVENTS = {
    "P2 join slot=": "joins",
    "P1 down id=": "p1Down",
    "P2 downed": "p2Down",
    "P2 revived P1": "p2HelpedP1",
    "P1 revived P2": "p1HelpedP2",
    "P2 revived by bottled fairy": "fairySaves",
    "P1 rescue failed": "p1RescueFailures",
}


def participants(mask):
    return [seat for seat in range(1, 5) if mask & (1 << (seat - 1))]


def validate_party(row, data):
    if "roster" not in data:
        if any(key in data for key in PARTY_ONLY):
            raise ValueError("missing roster")
        return
    if not re.fullmatch(r"[1-9][0-9]?", data["roster"]):
        raise ValueError("bad roster")
    mask = int(data["roster"])
    if mask > 15 or not mask & 1 or (row["mode"] == "solo") != (mask == 1):
        raise ValueError("inconsistent roster")
    seats = participants(mask)
    row["roster"] = mask
    row["players"] = len(seats)
    if not all(key in row for key in OPTIONAL):
        raise ValueError("missing party counter")
    for seat in range(1, 5):
        if seat not in seats:
            if any(row.get(column(seat, metric), 0) for metric in SEAT_COUNTERS):
                raise ValueError("inactive participant")
            continue
        if not all(column(seat, key) in row for key in SEAT_COUNTERS):
            raise ValueError("partial participant")
        stats = {key: row[column(seat, key)] for key in SEAT_COUNTERS}
        if (max(stats["scaled"], stats["bossHits"]) > stats["hits"] or
                stats["bossDamage"] > stats["damage"] or
                (stats["bossDamage"] and not stats["bossHits"])):
            raise ValueError("invalid combat subtotal")
    for key in ("meals", "falls", "revives", "pickups"):
        known = sum(row[column(seat, key)] for seat in seats)
        # Native pickups without an identifiable collector stay unassigned.
        if known > row[key] or (key != "pickups" and known != row[key]):
            raise ValueError("inconsistent party subtotal")


def parse_window(message):
    """Validate a whole delta. Missing counters must not silently become zero."""
    data = {}
    for pair in message.split():
        key, sep, value = pair.partition("=")
        if not sep or not key or not value or key in data:
            raise ValueError("bad field")
        data[key] = value
    if data.get("mode") not in ("solo", "coop"):
        raise ValueError("bad mode")
    row = {"mode": data["mode"]}
    for key in ("pace", "preset"):
        if key in data:
            if not re.fullmatch(r"[a-zA-Z0-9._-]{1,32}", data[key]):
                raise ValueError("bad setting")
            row[key] = data[key]
    for key in COUNTERS + OPTIONAL + PARTY_ONLY:
        if key not in data and key not in COUNTERS:
            continue
        pattern = r"\d{1,16}(?:\.\d{1,10})?" if key in FRACTIONAL else r"\d{1,16}"
        if not re.fullmatch(pattern, data.get(key, "")):
            raise ValueError("bad counter")
        row[key] = float(data[key]) if key in FRACTIONAL else int(data[key])
    validate_party(row, data)
    if any(key in row for key in RODS):
        if not all(key in row for key in RODS):
            raise ValueError("incomplete mining counters")
        # A matched rod passes the same amount at every pace. An unmatched
        # callback can be a missed rod, so the remainder isn't manual XP.
        rods = row["rodXp"]
        if rods > min(row["xpBase"], row["xpAward"]) or (rods and not row["rodAwards"]):
            raise ValueError("invalid mining subtotal")
        row["otherBase"] = round(row["xpBase"] - rods, 10)
        row["otherAward"] = round(row["xpAward"] - rods, 10)
    return row


def summarize(windows):
    # Keep unlike settings and incomplete metric coverage separate. A 15-step
    # tail must not count as much as a full minute when computing rates.
    groups = {}
    for sample in windows:
        label = {k: sample[k] for k in ("mode", "pace", "preset", "roster", "players") if k in sample}
        keys = tuple(k for k in COUNTERS + OPTIONAL + PARTY_ONLY + REMAINDER if k in sample)
        group = groups.setdefault((tuple(label.items()), keys),
                                  {**label, "windows": 0, "total": Counter()})
        group["windows"] += 1
        group["total"].update({k: sample[k] for k in keys})
    for group in groups.values():
        amounts = group["total"]
        steps = amounts["steps"]
        if "rodXp" in amounts:
            paid = amounts["xpAward"]
            group["rodSharePercent"] = round(100 * amounts["rodXp"] / paid, 2) if paid else None
        group["perActiveMinute"] = {
            k: round(v * STEPS_PER_MINUTE / steps, 3)
            for k, v in amounts.items() if k != "steps"
        } if steps else None
        group["total"] = {k: round(v, 6) for k, v in amounts.items()}
        if "roster" in group:
            group["participants"] = {
                f"P{seat}": {
                    label: {metric: group[label][column(seat, metric)] for metric in SEAT_COUNTERS}
                    if group[label] is not None else None
                    for label in ("total", "perActiveMinute")
                }
                for seat in participants(group["roster"])
            }
    return list(groups.values())


GROWTH = re.compile(
    r"growth mode=(solo|coop) script=(single|spawn) source=(unknown|gml_[A-Za-z0-9_]{0,68}) "
    r"result=(none|live|unknown) object=(-1|[0-9]{1,5})"
)
POTION = re.compile(
    r"potion P1 item=(89|9[0-6]) (ambiguous|unavailable|interrupted|candidate=([0-9]{1,2})|"
    r"row=([0-9]{1,2}) inactive by step=([0-9]{1,6}))"
)


def analyze(lines):
    windows, malformed = [], []
    events = dict.fromkeys(EVENTS.values(), 0)
    bosses = {}
    growth, potions, caps = Counter(), [], 0
    build = None
    diagnostic = False
    untyped = 0
    encounter = 0
    for number, line in enumerate(lines, 1):
        body = STAMP.sub("", line.strip(), count=1)
        if body.startswith(("trial ", "arena ", "lab travel ")):
            diagnostic = True
        if not body.startswith("couch: "):
            continue
        msg = body[7:]
        if re.fullmatch(r"build couch-[0-9]{1,3}\.[0-9]{1,3}\.[0-9]{1,3}(?:-alpha\.[0-9]{1,4})?(?:-dev|-study|-lab)?", msg):
            build = msg[6:]
        if msg == "growth sample capped":
            caps += 1
        elif msg.startswith("growth "):
            growth_sample = GROWTH.fullmatch(msg)
            if growth_sample:
                growth[growth_sample.groups()] += 1
        elif msg.startswith("potion P1 "):
            probe = POTION.fullmatch(msg)
            if probe:
                entry = {"item": int(probe[1])}
                if probe[3]:
                    entry.update(status="candidate", row=int(probe[3]))
                elif probe[4]:
                    entry.update(status="inactive", row=int(probe[4]), byStep=int(probe[5]))
                else:
                    entry["status"] = probe[2]
                potions.append(entry)
        if msg == "stats" or msg.startswith("stats "):
            try:
                windows.append(parse_window(msg[5:]))
            except ValueError:
                malformed.append(number)
            continue
        for prefix, field in EVENTS.items():
            if msg.startswith(prefix):
                events[field] += 1
                if field == "joins":
                    encounter += 1
                break
        if not msg.startswith("P2 hit "):
            continue
        match = HIT.fullmatch(msg)
        if not match or not match[4]:
            untyped += 1
            continue
        obj = int(match[4])
        if obj not in BOSSES:
            continue
        target = int(match[1])
        before, after = float(match[2]), float(match[3])
        # Only the change inside this event belongs here. Between events the
        # target could take damage from any source, heal, or change phase.
        loss = max(0.0, before - max(0.0, after))
        item = bosses.setdefault((encounter, obj, target), {
            "join": encounter, "object": obj, "target": target, "boss": BOSSES[obj],
            "events": 0, "damagingHits": 0, "observedLoss": 0.0,
        })
        item["events"] += 1
        item["damagingHits"] += int(loss > 0)
        item["observedLoss"] = round(item["observedLoss"] + loss, 3)
    return {
        "build": build, "diagnosticMarkers": diagnostic, "groups": summarize(windows), "samples": windows,
        "invalidWindowLines": malformed, "events": events, "unclassifiedHitLines": untyped,
        "p2BossHits": list(bosses.values()),
        "potionObservations": potions, "growthCaps": caps,
        "growthCalls": [
            dict(mode=m, script=fn, source=src, result=r, object=int(obj), calls=amount)
            for (m, fn, src, r, obj), amount in sorted(growth.items())
        ],
    }


def table(row):
    return " ".join(f"{key}={value}" for key, value in row.items())


def display(index, report, raw):
    print(f"Log {index}" + ("  [diagnostic markers present]" if report["diagnosticMarkers"] else ""))
    if report["build"]:
        print("  Build", report["build"])
    if not report["groups"]:
        print("  No usable stats windows. Rates unavailable.")
    if report["invalidWindowLines"]:
        print("  Invalid stats rows skipped at lines", *report["invalidWindowLines"])
    for group in report["groups"]:
        print(" ", table({k: v for k, v in group.items()
                          if k not in ("total", "perActiveMinute", "rodSharePercent", "participants")}))
        if "rodSharePercent" in group:
            share = group["rodSharePercent"]
            if share is None:
                print("    No XP awarded in this interval.")
            else:
                print(f"    Matched mining rods supplied {share:g}% of awarded XP.")
            print("    Other XP includes unmatched rods and all other sources.")
        def show(summary, indent, hidden=()):
            totals = {k: v for k, v in summary["total"].items() if k not in hidden}
            rates = summary["perActiveMinute"]
            print(indent + "totals     ", table(totals))
            print(indent + "per minute ", table({k: v for k, v in rates.items() if k not in hidden})
                  if rates else "unavailable (zero active steps)")

        members = group.get("participants", {})
        show(group, "    ", SEAT_COLUMNS if members else ())
        for name, summary in members.items():
            show(summary, f"    {name} ")
    if raw:
        for sample in report["samples"]:
            print("  sample", table(sample))
    print("  events", table(report["events"]))
    if report["unclassifiedHitLines"]:
        print("  P2 hit lines without usable object IDs", report["unclassifiedHitLines"])
    for row in report["potionObservations"]:
        print("  P1 potion observation", table(row))
    if report["growthCalls"]:
        print("  Growth script calls. Natural spawns are unconfirmed.")
        for row in report["growthCalls"]:
            print("   ", table(row))
    if report["growthCaps"]:
        print("  Sampling cap reached", report["growthCaps"], "time(s).")
    for boss in report["p2BossHits"]:
        print("  P2", table(boss))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path, help="log files or folders containing *coop_native_*.log")
    parser.add_argument("--json", action="store_true", help="include all stats samples and summaries in JSON")
    parser.add_argument("--samples", action="store_true", help="also print each stats sample in the text report")
    args = parser.parse_args(argv)
    reports = []
    seen = set()
    for path in args.logs:
        files = sorted(path.glob("*coop_native_*.log")) if path.is_dir() else [path]
        if not files:
            parser.error("no matching logs in a supplied directory")
        for file in files:
            if file.resolve() in seen:
                continue
            seen.add(file.resolve())
            if not file.is_file() or file.suffix.lower() != ".log":
                parser.error("expected a readable .log file")
            try:
                with file.open(encoding="utf-8-sig", errors="replace") as stream:
                    reports.append(analyze(stream))
            except OSError:
                parser.error(f"cannot read log {len(reports) + 1}")
    if args.json:
        print(json.dumps(reports, indent=2, allow_nan=False))
    else:
        for index, result in enumerate(reports, 1):
            display(index, result, args.samples)
        print("Per minute uses 3,600 active steps. XP is before bonuses.")
        print("Combat counts direct melee against enemies. Party rows show each active seat separately.")
        print("Revives count helpers. Meals cover private controls. Unattributed pickups stay in the team total.")
        print("Legacy rows use hits/damage and meals for P2, p1Hits/p1Damage for P1.")
        print("Raw events and stats overlap. Boss loss sums logged hit changes only. No kill or DPS estimates.")


if __name__ == "__main__":
    main()

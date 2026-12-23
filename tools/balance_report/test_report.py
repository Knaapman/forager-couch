"""Synthetic log checks. No Forager installation or save files required."""

import io
import json
import os
import subprocess
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path

import report


def sample(**changes):
    row = dict(mode="coop", steps=3600, xpBase="90.00", xpAward=50, hits=8,
               damage="43.25", meals=1, revives=2, falls=3)
    row.update(changes)
    return "[t=34.000s] couch: stats " + " ".join(f"{key}={value}" for key, value in row.items())


class ReportTest(unittest.TestCase):
    def test_recognize_build_without_including_arbitrary_text(self):
        for suffix in ("-dev", "-lab", "-study", ""):
            label = "couch-1.3.0" + suffix
            self.assertEqual(report.analyze(["[t=0.1s] couch: build " + label])["build"], label)
        self.assertIsNone(report.analyze(["couch: build couch-1.3.0-dev extra"])["build"])
        self.assertIsNone(report.analyze([])["build"])

    def test_alpha_build(self):
        for suffix in ("-dev", "-lab", "-study", ""):
            label = "couch-2.0.0-alpha.1" + suffix
            self.assertEqual(report.analyze(["couch: build " + label])["build"], label)
        self.assertIsNone(report.analyze(["couch: build couch-2.0.0-alpha.1-dev private"])["build"])

    @staticmethod
    def party(mask=13, **changes):
        row = dict(mode="solo" if mask == 1 else "coop", roster=mask, hits=0, damage=0,
                   meals=0, revives=0, falls=0, **dict.fromkeys(report.OPTIONAL, 0))
        for seat in range(1, 5):
            if mask & (1 << (seat-1)):
                for key in report.SEAT_COUNTERS:
                    row[report.column(seat, key)] = 0
        row.update(changes)
        return sample(**row)

    def test_rosters_do_not_mix_even_at_the_same_party_size(self):
        data = report.analyze([self.party(mask) for mask in range(1, 16, 2)] + [
            self.party(13, steps=1800, p4Hits=4, p4Damage=12.25,
                       p4BossHits=1, p4BossDamage=4, p4Scaled=1, pickups=2, p3Pickups=1),
            sample()])
        self.assertEqual(data["invalidWindowLines"], [])
        self.assertEqual(len(data["groups"]), 9)
        group = data["groups"][6]
        self.assertEqual(group["players"], 3)
        self.assertEqual(group["roster"], 13)
        self.assertEqual(group["windows"], 2)
        self.assertEqual(list(group["participants"]), ["P1", "P3", "P4"])
        self.assertEqual(group["participants"]["P4"]["perActiveMinute"]["damage"], 8.167)
        self.assertNotIn("participants", data["groups"][-1])
        out = io.StringIO()
        with redirect_stdout(out):
            report.display(1, data, False)
        self.assertIn("P4 totals", out.getvalue())
        self.assertIn("P3 per minute", out.getvalue())

    def test_incomplete_party_rows_rejected(self):
        malformed = [self.party(mask) for mask in (0, 2, 16, 17)] + [
            self.party(mode="solo"), self.party(1, mode="coop"),
            self.party(hits=1), self.party(p4BossHits=1), self.party(p4Scaled=1),
            self.party(p4Damage=3, p4Hits=1, p4BossHits=1, p4BossDamage=4),
            self.party(falls=1), self.party(p3Pickups=2, pickups=1),
            self.party().rsplit(" ", 1)[0], self.party().replace(" roster=13", ""),
        ]
        data = report.analyze(malformed)
        self.assertEqual(data["invalidWindowLines"], list(range(1, len(malformed)+1)))

    def test_native_roundtrip(self):
        here = Path(__file__).resolve().parent
        vswhere = Path(os.environ.get("ProgramFiles(x86)", "")) / "Microsoft Visual Studio/Installer/vswhere.exe"
        if os.name != "nt" or not vswhere.is_file():
            self.skipTest("MSVC unavailable")
        vs = subprocess.check_output([vswhere, "-latest", "-products", "*", "-requires",
            "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"],
            text=True).strip()
        if not vs:
            self.skipTest("MSVC x86 tools unavailable")
        with tempfile.TemporaryDirectory() as tmp:
            compile_result = subprocess.run([os.environ["COMSPEC"], "/d", "/c", "call",
                Path(vs) / "VC/Auxiliary/Build/vcvars32.bat", "&&", "cl", "/nologo", "/W4",
                "/EHsc", "/std:c++17", "/DWIN32_LEAN_AND_MEAN", "/DCOUCH_FOUR",
                "/I" + str(here.parents[1] / "native/src"), here / "test_sample.cpp"],
                cwd=tmp, capture_output=True, text=True)
            self.assertEqual(compile_result.returncode, 0, compile_result.stdout + compile_result.stderr)
            rows = subprocess.check_output([Path(tmp) / "test_sample.exe"], cwd=tmp, text=True).splitlines()
        data = report.analyze(rows)
        self.assertEqual(data["invalidWindowLines"], [])
        self.assertEqual([g.get("roster") for g in data["groups"]], [None, 1, 3, 15, 13, 7])
        legacy, solo, duo, four, sparse, trio = data["groups"]
        self.assertEqual(legacy["total"]["meals"], 1)
        self.assertEqual(solo["participants"]["P1"]["total"]["damage"], 6)
        self.assertEqual(duo["participants"]["P2"]["total"]["damage"], 10)
        self.assertEqual(four["total"]["meals"], 2)
        self.assertEqual(four["total"]["pickups"], 2)
        self.assertEqual(four["participants"]["P3"]["total"]["pickups"], 1)
        self.assertEqual(four["participants"]["P3"]["total"]["bossDamage"], 10.25)
        self.assertEqual(four["participants"]["P3"]["total"]["falls"], 1)
        self.assertEqual(four["participants"]["P4"]["total"]["bossDamage"], 6)
        self.assertEqual(four["participants"]["P4"]["total"]["revives"], 1)
        self.assertNotIn("P2", sparse["participants"])
        self.assertEqual(sparse["total"]["damage"], 0)
        self.assertEqual(sparse["total"]["meals"], 0)
        self.assertEqual(trio["participants"]["P3"]["total"]["meals"], 1)

    def test_boss_and_scaled_hits_by_player(self):
        full = sample(p1Scaled=1, p2Scaled=0, p1BossHits=2, p2BossHits=1,
                      p1BossDamage=29.5, p2BossDamage=1, p1Hits=2, p1Damage=29.5)
        new, old = report.analyze([full, sample()])["groups"]
        self.assertEqual(new["total"]["p1BossDamage"], 29.5)
        self.assertEqual(new["perActiveMinute"]["p2BossDamage"], 1.)
        self.assertEqual(new["total"]["p1Scaled"], 1)
        self.assertEqual(new["total"]["p2Scaled"], 0)
        self.assertNotIn("p2BossHits", old["total"])

    def test_native_custom_preset_row(self):
        line = ("[t=20.130s] couch: stats mode=coop pace=2 preset=custom-100-100-1-18 "
                "steps=3600 xpBase=123.0000 xpAward=68.0000 hits=4 damage=14.0000 "
                "meals=2 revives=1 falls=0 p1Hits=4 p1Damage=27.0000 pickups=2")
        group, = report.analyze([line])["groups"]
        self.assertEqual(group["preset"], "custom-100-100-1-18")
        self.assertEqual(group["pace"], "2")
        self.assertEqual(group["perActiveMinute"]["xpAward"], 68)
        self.assertEqual(group["perActiveMinute"]["pickups"], 2)

    def test_weighted_rates_and_raw_samples(self):
        data = report.analyze([sample(steps=5400, xpAward=100), sample(steps=1800, xpAward=10)])
        group, = data["groups"]
        self.assertEqual(group["windows"], 2)
        self.assertEqual(group["total"]["damage"], 86.5)
        self.assertEqual(group["perActiveMinute"]["xpAward"], 55)
        self.assertEqual([x["steps"] for x in data["samples"]], [5400, 1800])

    def test_matched_rods_and_other_xp_use_weighted_totals(self):
        data = report.analyze([
            sample(steps=3600, xpBase=90, xpAward=50, rodAwards=0, rodXp=0),
            sample(steps=900, xpBase=20.25, xpAward=20.25, rodAwards=3, rodXp=20.25),
            sample(),
        ])
        split, old = data["groups"]
        self.assertEqual(split["total"]["rodAwards"], 3)
        self.assertEqual(split["total"]["rodXp"], 20.25)
        self.assertEqual(split["total"]["otherBase"], 90)
        self.assertEqual(split["total"]["otherAward"], 50)
        self.assertEqual(split["perActiveMinute"]["otherAward"], 40)
        self.assertEqual(split["perActiveMinute"]["rodXp"], 16.2)
        self.assertEqual(split["rodSharePercent"], round(100 * 20.25 / 70.25, 2))
        self.assertEqual(data["samples"][1]["otherAward"], 0)
        self.assertNotIn("rodSharePercent", old)
        self.assertNotIn("rodXp", old["total"])
        self.assertNotIn("otherAward", old["perActiveMinute"])

    def test_solo_normal_and_zero_awards(self):
        data = report.analyze([
            sample(mode=mode, pace=0, xpBase=20, xpAward=20, rodAwards=1, rodXp=5)
            for mode in ("solo", "coop")
        ] + [sample(pace=2, xpBase=1, xpAward=0, rodAwards=0, rodXp=0)])
        solo, normal, empty = data["groups"]
        for group in (solo, normal):
            self.assertEqual(group["total"]["otherAward"], 15)
            self.assertEqual(group["rodSharePercent"], 25)
        self.assertIsNone(empty["rodSharePercent"])
        self.assertEqual(empty["total"]["otherBase"], 1)
        output = io.StringIO()
        with redirect_stdout(output):
            report.display(1, data, False)
        self.assertIn("25% of awarded XP", output.getvalue())
        self.assertIn("unmatched rods", output.getvalue())
        self.assertIn("No XP awarded", output.getvalue())

    def test_incomplete_or_impossible_rod_subtotals_are_not_estimates(self):
        data = report.analyze([
            sample(rodAwards=1), sample(rodXp=0), sample(rodAwards=0, rodXp=2),
            sample(rodAwards=1, rodXp=51), sample(rodAwards=1, rodXp=10, xpBase=9),
            sample(rodAwards=1, rodXp=-1), sample(rodAwards=1.5, rodXp=1),
            sample(rodAwards=1, rodXp=3, otherAward=999),
        ])
        self.assertEqual(data["invalidWindowLines"], list(range(1, 8)))
        self.assertEqual(data["samples"][0]["otherAward"], 47)

    def test_no_blending_modes_settings_or_partial_coverage(self):
        data = report.analyze([
            sample(mode="solo"), sample(), sample(pace=2), sample(pace=2, preset="classic"),
            sample(pace=2, preset="balanced"), sample(pace=1, preset="balanced"),
            sample(pace=1, preset="balanced", p1Hits=5, p1Damage=8.5, pickups=10),
        ])
        self.assertEqual(len(data["groups"]), 7)
        self.assertNotIn("pickups", data["groups"][-2]["total"])
        self.assertEqual(data["groups"][-1]["total"]["pickups"], 10)
        self.assertEqual(data["groups"][-1]["total"]["p1Damage"], 8.5)

    def test_zero_steps_cannot_create_a_rate(self):
        group, = report.analyze([sample(steps=0)])["groups"]
        self.assertIsNone(group["perActiveMinute"])

    def test_partial_or_malformed_rows_do_not_count(self):
        data = report.analyze([
            sample(mode="unknown"), sample(steps=-1), sample(damage="NaN"), sample(xpBase="inf"),
            sample() + " hits=100", "couch: stats mode=coop steps=1", sample(meals=0.9),
            sample(preset="invalid!"), sample(unknown="future"),
        ])
        self.assertEqual(data["invalidWindowLines"], list(range(1, 9)))
        self.assertEqual(len(data["samples"]), 1)
        self.assertNotIn("unknown", data["samples"][0])

    def test_legacy_loss_clips_overkill_ignores_gaps_and_nonboss_hits(self):
        hit = "[t=5.000s] couch: P2 hit id=9 tool=125 hp="
        data = report.analyze([
            hit + "300.0 -> 283.7 object=36", hit + "80.0 -> 80.0 object=36",
            hit + "5.0 -> 6.0 object=36", hit + "3.0 -> -13.3 destroyed object=36",
            hit + "19.0 -> 0.0 destroyed object=81", hit + "300.0 -> 299.0",
        ])
        boss, = data["p2BossHits"]
        self.assertEqual(boss["observedLoss"], 19.3)
        self.assertEqual(boss["damagingHits"], 2)
        self.assertEqual(boss["events"], 4)
        self.assertEqual(data["unclassifiedHitLines"], 1)
        self.assertFalse(data["groups"])

    def test_rejoin_can_reuse_a_target_identifier(self):
        join = "couch: P2 join slot=1"
        hit = "couch: P2 hit id=115052 tool=195 hp=1499.0 -> 1498.0 object=27"
        data = report.analyze([join, hit, "couch: P2 left", join, hit])
        self.assertEqual([entry["join"] for entry in data["p2BossHits"]], [1, 2])

    def test_rescues_from_previous_down_and_fairy_stay_distinct(self):
        data = report.analyze([
            "[t=1.200s] arena setup P1 1 2 P2 3 4",
            "couch: P1 revived P2", "couch: P2 revived by bottled fairy",
            "couch: P1 down id=11 hp=0.0", "couch: P2 revived P1",
            "couch: P1 rescue failed, native death check hp 0.0", sample(),
        ])
        self.assertTrue(data["diagnosticMarkers"])
        self.assertEqual(data["events"]["p2Down"], 0)
        for field in ("p1HelpedP2", "p2HelpedP1", "fairySaves", "p1Down", "p1RescueFailures"):
            self.assertEqual(data["events"][field], 1)
        self.assertEqual(data["groups"][0]["total"]["revives"], 2)

    def test_potions_are_candidates_only(self):
        data = report.analyze(["couch: potion P1 item=89 candidate=5",
                               "couch: potion P1 item=89 row=5 inactive by step=90",
                               "couch: potion P1 item=96 ambiguous",
                               "couch: potion P1 item=88 candidate=0"])
        self.assertEqual(data["potionObservations"], [
            dict(item=89, row=5, status="candidate"),
            dict(item=89, row=5, status="inactive", byStep=90),
            dict(item=96, status="ambiguous")])

    def test_growth_counts_script_calls_only(self):
        row = "couch: growth mode=coop script=spawn source=gml_Test result=live object=36"
        data = report.analyze([row, row, row.replace("gml_Test", "private"),
                               "couch: growth sample capped"])
        self.assertEqual(data["growthCaps"], 1)
        self.assertEqual(data["growthCalls"], [dict(mode="coop", script="spawn",
            source="gml_Test", result="live", object=36, calls=2)])
        self.assertEqual(data["p2BossHits"], [])

    def test_folder_and_file_once_no_private_paths_or_log_text(self):
        with tempfile.TemporaryDirectory(dir=Path(__file__).parent) as tmp:
            p = Path(tmp) / "copy-coop_native_5555.log"
            p.write_text("hidden player name\n" + sample() + "\n", encoding="utf-8-sig")
            (p.parent / "unrelated.log").write_text(sample(), encoding="utf-8")
            out = io.StringIO()
            with redirect_stdout(out):
                report.main(["--json", tmp, str(p)])
            result, = json.loads(out.getvalue())
            self.assertEqual(len(result["samples"]), 1)
            self.assertNotIn("hidden player name", out.getvalue())
            self.assertNotIn("5555", out.getvalue())
            out = io.StringIO()
            with redirect_stdout(out):
                report.main(["--samples", str(p)])
            self.assertIn("sample mode=coop", out.getvalue())
            self.assertIn("per minute", out.getvalue())


if __name__ == "__main__":
    unittest.main()

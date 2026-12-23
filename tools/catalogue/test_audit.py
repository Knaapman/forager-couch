"""Offline tests. No game installation, build, network or controllers needed."""
import struct
import unittest

import audit


def fixture():
    # One fictional object with one Other event. All offsets are absolute.
    pack = lambda *values: struct.pack("<" + "I" * len(values), *values)
    name = b"objExample"
    strings = pack(len(name)) + name + b"\0"
    pos = 24
    empty, other = pos + 144, pos + 148
    fields = [0] * 20
    fields[0], fields[6] = pos + 160 + 12, 0xffffff9c
    events = [empty] * 15
    events[7] = other
    objects = pack(1, pos, *fields, 15, *events, 0, 1, other + 8, 11)
    chunks = b"OBJT" + pack(len(objects)) + objects + b"STRG" + pack(len(strings)) + strings
    return b"FORM" + pack(len(chunks)) + chunks


class CatalogueTests(unittest.TestCase):
    def test_synthetic_catalogue(self):
        self.assertEqual(audit.read_objects(fixture()), {0: audit.Object("objExample", -100, {11})})

    def test_bad_layout(self):
        valid = fixture()
        for data in (valid[:-1], valid[:20] + b"\xff" * 4 + valid[24:],
                     valid[:104] + bytes(4) + valid[108:]):
            with self.assertRaises(ValueError):
                audit.read_objects(data)

    def test_unclassified_handler(self):
        with self.assertRaisesRegex(ValueError, "unclassified"):
            audit.validate(audit.read_objects(fixture()), {})

    def test_wrong_name_parent_or_event(self):
        rows = {0: audit.Rule("objExample", -100, "shared", "Native", "Example")}
        for bad in [audit.Object("objTypo", -100, {11}), audit.Object("objExample", 1, {11}),
                    audit.Object("objExample", -100, {10})]:
            with self.assertRaises(ValueError):
                audit.validate({0: bad}, rows)

    def test_inheritance(self):
        objects = {47: audit.Object("parNPC", -100, {11}), 56: audit.Object("objExample", 47, set())}
        rows = {47: audit.Rule("parNPC", -100, "shared", "NPC", "Test")}
        self.assertEqual(audit.validate(objects, rows)[56].status, "shared")

    def test_current_source(self):
        audit.source_checks(audit.rules(), audit.sources())

    def test_bad_source(self):
        for file, before, after in [
                ("couch_stations.h", "objSpiritCrystal", "objSpiritForge"),
                ("fixture", "objSpiritCrystal", "objSpiritForge"),
                ("couch_stations.h", "Route::Hold", "Route::Native"),
                ("couch_stations.h", "objShrine", "objShrineTypo"),
                ("couch_items.cpp", "kChicken=71", "kChicken=70"),
                ("couch_balance.h", "object==27", "object==28")]:
            with self.subTest(file=file, before=before):
                src = audit.sources()
                self.assertIn(before, src[file])
                src[file] = src[file].replace(before, after)
                with self.assertRaises(ValueError):
                    audit.source_checks(audit.rules(), src)


if __name__ == "__main__":
    unittest.main()

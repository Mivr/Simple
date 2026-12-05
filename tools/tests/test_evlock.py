"""Tests of tools/evlock.py: the vectors of runtime.md section 3.3 and every finding of section 7.3."""

import contextlib
import hashlib
import io
import os
import shutil
import subprocess
import unittest

from fixturetree import REPOSITORY, evlock, names, run_main, tree

COUNTS_C = "systems/demo_tally/counts/catalog/counts_catalog.c"
COUNTS_H = "systems/demo_tally/counts/catalog/counts_catalog.h"
COUNTS_LOCK = "systems/demo_tally/counts/catalog/counts.lock"
DESK_C = "systems/demo_kiosk/desk/catalog/desk_catalog.c"
DESK_LOCK = "systems/demo_kiosk/desk/catalog/desk.lock"
FOREIGN_LOCK = "systems/demo_kiosk/foreign/foreign.lock"
PROBE_C = "lib/mod/probe/catalog/probe_catalog.c"
RT_LOCK = "lib/rt/evdecl/runtime.lock"
ROLL_LOCK = "lib/mod/roll/catalog/roll.lock"
FOREIGN_C = "systems/demo_kiosk/foreign/kiosk_foreign.c"
DESK_LINK = [("copy", DESK_LOCK, "tools/desk.lock.copy"), ("link", DESK_LOCK, "../../../../tools/desk.lock.copy")]
ROLL_LINK = [("copy", ROLL_LOCK, "tools/roll.lock.copy"), ("link", ROLL_LOCK, "../../../../tools/roll.lock.copy")]
ASK_RESERVED = "offsetof(desk_ask, reserved), .count = 2}"
WAITING_RESERVED = ".role = EV_RESERVED, .offset = offsetof(desk_waiting, reserved)"
WAITING_REQUEST = "offsetof(desk_waiting, request), .count = 1,\n     .bounded = true, .low = 0, .high = DESK_REQUEST_MAX"
DESK_LIST = "&desk_ask_entry, &desk_waiting_entry, &desk_answer_entry, &roll_present_entry"
DESK_ROLL = "range field system 1 16\nrange field label_bytes 0 32\nhead 4"
AMOUNT_ROW = ('    {.name = "amount", .scalar = EV_I32, .offset = offsetof(counts_add, amount), .count = 1,\n'
              '     .bounded = true, .low = -COUNTS_AMOUNT_LIMIT, .high = COUNTS_AMOUNT_LIMIT},\n')
EXTRA_ENTRY = ('\nconst ev_entry desk_extra_entry = {.name = "roll.extra", .border = EV_EXTERNAL, .use = EV_CONSUMED, '
               '.fixed_bytes = 0};\n')
DESK_ROLL_LINES = ("3 roll.present 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83\n"
                   "range field system 1 16\nrange field label_bytes 0 32\n")

COUNTS_ADD_TEXT = """entry counts.add
field ticket u64 0 8 plain
field counter u32 8 4 plain
field amount i32 12 4 plain
field label_bytes u16 16 2 part
field reserved u8[6] 18 6 reserved
tail text 32
"""
PROBE_TEXT = """entry probe.nested
field call.scope u32 0 4 plain
field call.kind u16 4 2 plain
field call.reserved u16 6 2 reserved
field name char[16] 8 16 plain
field count u32 24 4 count
field reserved u32 28 4 reserved
tail records 64 8
record value i64 0 8 plain
"""
ENTRY_VECTORS = {
    "counts.add": "2cca27c1b8aa38ee28f27620054b4b0fbb27c54a9b70ae602ff518bf1bbe0e63",
    "counts.added": "4f24554a1848cdacdcfcf3ed3da2e693c142ae5d0ffad3a0a5a30ce851e256f2",
    "counts.refused": "4a8d03e211073fe79c8654829e5d1e141906da60edbd21375c797a50058659a3",
    "roll.present": "991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83",
    "desk.ask": "67bc7c7a9002a2b808dd1cdc718b8262295a456bfb4f49a5af99d441e93bdb1b",
    "desk.waiting": "c8917c5286ac9eecf22a0f97fcf0a4f1a737bd3032a938ee0e32ec7cbdf633e1",
    "desk.answer": "6979e5a72dee58bdcf11c3acba34a139e54abf45cc3efd7b75054677902d5f02",
    "rt.step_refused": "3b65ec69931ebb5f72ff3d928d4285f469b06ef02f06d8d762763ce83f290772",
    "rt.started": "2e489677a752d444c545ab05c14dea6a9fba765ec051720ee623cb688a0adc5e",
    "probe.nested": "78943704ef089d2a9926e231a2e5dd607d8f83e4e39706d6e96a394045bd7c8a",
}
HEAD_VECTORS = {
    "rt": "9ddab19f7daf5b225aecf11596feb1e3554f5110987be66c3ddcefc38aabaecf",
    "tally.counts": "ac585859fe1f175e5a3577948c386853d94f043dab16d9568d58e4a72db23156",
    "kiosk.desk": "097f85c15312ac62bf1266a0f66db726d2f3700c96ed8449c0605c907c65fd46",
    "kiosk.foreign": "d310f87e184606706fb9e48654806fecfea0ccf81fff91ad1dd1865ffb89e634",
    "roll": "ab4c676b8b295fb4d01d96cf03a2390f975944b4c6a7950389a44e20fc9b4b78",
}
TALLY_COUNTS_H0 = "40519ee37f65621cbe750abc45ec7a97a0109606d080bd8378e9b469967f128b"


def edit(path, old, new):
    return ("edit", path, old, new)


LINT_CASES = [
    ("row-name", [edit(COUNTS_C, '"counter", .scalar = EV_U32, .offset = offsetof(counts_add, counter)',
                       '"count", .scalar = EV_U32, .offset = offsetof(counts_add, counter)')]),
    ("row-name", [edit(PROBE_C, '.name = "call.kind"', '.name = "kind"')]),
    ("row-type", [edit(COUNTS_C, "EV_I32, .offset = offsetof(counts_add, amount)",
                       "EV_U32, .offset = offsetof(counts_add, amount)")]),
    ("row-count", [edit(COUNTS_C, "offsetof(counts_add, reserved), .count = 6", "offsetof(counts_add, reserved), .count = 5")]),
    ("row-missing", [edit(COUNTS_C, AMOUNT_ROW, "")]),
    ("library-entry-redefined", [edit(DESK_C, "static const ev_entry *const desk_entries", EXTRA_ENTRY +
                                      "static const ev_entry *const desk_entries")]),
    ("row-reserved-range", [edit(DESK_C, ASK_RESERVED, ASK_RESERVED[:-1] + ", .bounded = true, .low = 1, .high = 9}")]),
    ("row-reserved-range", [edit(DESK_C, ASK_RESERVED, ASK_RESERVED[:-1] + ", .bounded = true, .low = 0, .high = 0}")]),
]
PROBE_MOVED = [("move", "lib/mod/probe/catalog", "lib/mod/other/catalog"),
               edit("lib/mod/other/catalog/probe_catalog.c", '#include "lib/mod/probe/catalog/probe_catalog.h"',
                    '#include "lib/mod/other/catalog/probe_catalog.h"')]
PROBE_AS_CLOCK = [edit("{}/probe_catalog.c", '.name = "probe"', '.name = "clock"'),
                  edit("{}/probe_catalog.c", '.name = "probe.nested"', '.name = "clock.nested"')]
SCOPES = "tools/evscopes.toml"
KIOSK_MAPPED = '{ name = "kiosk", root = "systems/demo_kiosk" }'
TALLY_MAPPED = '{ name = "tally", root = "systems/demo_tally" }'
DESK_MOVED = [("move", "systems/demo_kiosk/desk/catalog", "systems/stray/desk/catalog"),
              edit("systems/stray/desk/catalog/desk_catalog.c", '#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"',
                   '#include "systems/stray/desk/catalog/desk_catalog.h"')]
NAME_CASES = [
    ("catalog-name-path", [edit(COUNTS_C, '.name = "tally.counts"', '.name = "kiosk.counts"')]),
    ("catalog-name-path", [edit(COUNTS_C, '.name = "tally.counts"', '.name = "demo_tally.counts"')]),
    ("catalog-name-path", [edit(FOREIGN_C, '.name = "kiosk.foreign"', '.name = "tally.foreign"')]),
    ("catalog-name-path", [edit(SCOPES, TALLY_MAPPED, '"systems/demo_tally"')]),
    ("catalog-name-path", PROBE_MOVED),
    ("catalog-outside-system", DESK_MOVED),
    ("clock-library-elsewhere", [("move", "lib/mod/probe/catalog", "apps/demo/probe"),
                                 edit("apps/demo/probe/probe_catalog.c", '#include "lib/mod/probe/catalog/probe_catalog.h"',
                                      '#include "apps/demo/probe/probe_catalog.h"')] +
     [(kind, path.format("apps/demo/probe"), old, new) for kind, path, old, new in PROBE_AS_CLOCK]),
]
SCOPE_ERRORS = [
    [edit(SCOPES, TALLY_MAPPED, '{ name = "kiosk", root = "systems/demo_tally" }')],
    [edit(SCOPES, "[libraries]", '[[application]]\nname = "other"\nroot = "apps/other"\n'
                                 'systems = [{ name = "counting", root = "systems/demo_tally" }]\n\n[libraries]')],
    [edit(SCOPES, TALLY_MAPPED, '{ name = "tally", root = "systems/demo_tally", extra = 1 }')],
    [edit(SCOPES, TALLY_MAPPED, '{ name = "Tally", root = "systems/demo_tally" }')],
    [edit(SCOPES, TALLY_MAPPED, '{ name = "tally", root = "lib/demo_tally" }')],
]
LINT_PASSING = [
    [edit(SCOPES, KIOSK_MAPPED, '"systems/demo_kiosk"'),
     edit(DESK_C, '.name = "kiosk.desk"', '.name = "demo_kiosk.desk"'),
     edit(FOREIGN_C, '.name = "kiosk.foreign"', '.name = "demo_kiosk.foreign"')],
    PROBE_MOVED + [edit("lib/mod/other/catalog/probe_catalog.c", '.name = "probe"', '.name = "other"'),
                   edit("lib/mod/other/catalog/probe_catalog.c", '.name = "probe.nested"', '.name = "other.nested"')],
    [("move", "lib/mod/probe/catalog", "lib/mod/clock/catalog"),
     edit("lib/mod/clock/catalog/probe_catalog.c", '#include "lib/mod/probe/catalog/probe_catalog.h"',
          '#include "lib/mod/clock/catalog/probe_catalog.h"')] +
    [(kind, path.format("lib/mod/clock/catalog"), old, new) for kind, path, old, new in PROBE_AS_CLOCK],
    [edit(DESK_C, ASK_RESERVED, ASK_RESERVED[:-1] + ", .bounded = false, .low = 1, .high = 9}")],
]
CHECK_CASES = [
    ("entry-changed", [edit(DESK_C, WAITING_RESERVED, ".offset = offsetof(desk_waiting, reserved)")]),
    ("entry-removed", [edit(DESK_C, DESK_LIST, "&desk_ask_entry, &desk_waiting_entry, &roll_present_entry")]),
    ("entry-reordered", [edit(DESK_C, DESK_LIST, "&desk_ask_entry, &desk_answer_entry, &desk_waiting_entry, "
                                                 "&roll_present_entry")]),
    ("range-changed", [edit(DESK_C, WAITING_REQUEST, WAITING_REQUEST.replace("DESK_REQUEST_MAX", "254"))]),
    ("range-changed", [edit(DESK_LOCK, "range field outcome 1 5\n", "")]),
    ("range-changed", [edit(DESK_LOCK, "range field outcome 1 5\n", "range field outcome 1 5\nrange field total 0 1\n")]),
    ("lock-stale", [edit(DESK_LOCK, DESK_ROLL_LINES, "")]),
    ("lock-stale", [edit(DESK_LOCK, "head 4 097f", "head 4 197f")]),
    ("library-hash-mismatch", [edit(DESK_LOCK, "3 roll.present 991f", "3 roll.present 001f")]),
    ("library-hash-mismatch", [edit(FOREIGN_LOCK, "0 counts.add 2cca", "0 counts.add 3cca")]),
    ("library-range-mismatch", [edit(DESK_LOCK, DESK_ROLL, DESK_ROLL.replace("1 16", "1 15"))]),
    ("lock-is-link", DESK_LINK),
    ("lock-is-link", ROLL_LINK),
]
GROWS_CASES = [
    ("lock-not-extending-base", [edit(DESK_LOCK, "1 desk.waiting c891", "1 desk.waiting d891")]),
    ("lock-not-extending-base", [("remove", DESK_LOCK)]),
    ("lock-not-extending-base", [edit(DESK_LOCK, "lock 1 kiosk.desk 1", "lock 1 kiosk.desk 2")]),
    ("lock-not-extending-base", [edit(DESK_LOCK, DESK_ROLL_LINES, "")]),
    ("lock-not-extending-base", [edit(RT_LOCK, "0 rt.step_refused", "0 rt.started"),
                                 edit(RT_LOCK, "1 rt.started", "1 rt.step_refused")]),
    ("range-tightened", [edit(DESK_LOCK, "range field request 0 255\n2 desk", "range field request 0 200\n2 desk")]),
    ("range-tightened", [edit(COUNTS_LOCK, "range field amount -1000 1000", "range field amount -999 1000")]),
    ("range-tightened", [edit(DESK_LOCK, "range field request 0 255\nrange field label_bytes",
                              "range field request 0 255\nrange field counter 0 9\nrange field label_bytes")]),
    ("lock-is-link", DESK_LINK),
    ("lock-not-extending-base", [("copy", DESK_LOCK, "systems/demo_kiosk/desk/catalog/tests/desk.lock"),
                                 ("remove", DESK_LOCK)]),
]
FIXTURE_LOCK = "lib/mod/probe/catalog/tests/fixtures/runtime.lock"
GROWS_FROM_BASE = [
    ("lock-is-link", DESK_LINK, [("copy", "tools/desk.lock.copy", DESK_LOCK)]),
]
GROWS_PASSING_FROM_BASE = [
    ([("link", FIXTURE_LOCK, "../../../../../rt/evdecl/runtime.lock")], []),
    ([("copy", RT_LOCK, FIXTURE_LOCK)], [edit(FIXTURE_LOCK, "0 rt.step_refused", "0 rt.other")]),
    ([("copy", RT_LOCK, FIXTURE_LOCK)], [("remove", FIXTURE_LOCK)]),
]
GROWS_PASSING = [
    [edit(DESK_LOCK, "range field request 0 255\n2 desk", "range field request 0 300\n2 desk")],
    [edit(COUNTS_LOCK, "range field amount -1000 1000", "range field amount -2000 1000")],
    [edit(DESK_LOCK, "range field outcome 1 5\n", "")],
    [edit(RT_LOCK, "head 2", "2 rt.extra " + "0" * 64 + "\nrange field value 0 1\nhead 3")],
]
LOCK_SYNTAX_EDITS = [
    edit(DESK_LOCK, "head 4", "heed 4"),
    edit(DESK_LOCK, "1 desk.waiting", "5 desk.waiting"),
    edit(DESK_LOCK, "head 4 097f85c15312ac62bf1266a0f66db726d2f3700c96ed8449c0605c907c65fd46\n",
         "head 4 097f85c15312ac62bf1266a0f66db726d2f3700c96ed8449c0605c907c65fd46"),
    edit(DESK_LOCK, "range field outcome", "range field outcome\xe9"),
    edit(DESK_LOCK, "range field outcome 1 5\n", "range field outcome 1 5\nrange field outcome 1 5\n"),
    edit(DESK_LOCK, "range field outcome 1 5\n", "range field outcome 01 5\n"),
    edit(DESK_LOCK, "head 4 097f85c15312ac62bf1266a0f66db726d2f3700c96ed8449c0605c907c65fd46\n",
         "head 4 097f85c15312ac62bf1266a0f66db726d2f3700c96ed8449c0605c907c65fd46\n\n"),
]
SOURCE_ERROR_EDITS = [
    [edit(COUNTS_H, "int32_t amount;", "int amount;")],
    [edit(COUNTS_H, "uint64_t ticket;\n    uint32_t counter;\n    int32_t amount;",
          "uint64_t ticket;\n    uint32_t *counter;\n    int32_t amount;")],
    [edit(COUNTS_C, "offsetof(counts_add, amount)", "offsetof(counts_add, amout)")],
    [edit(COUNTS_C, ".high = COUNTS_AMOUNT_LIMIT}", ".high = NO_SUCH_LIMIT}")],
    [edit(COUNTS_C, '{.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_add, ticket), .count = 1}',
          '{.name = "ticket", EV_U64, .offset = offsetof(counts_add, ticket), .count = 1}')],
    [edit(COUNTS_C, ".scalar = EV_U64, .offset = offsetof(counts_add, ticket)",
          ".scalar = EV_U128, .offset = offsetof(counts_add, ticket)")],
    [edit(COUNTS_C, "static const ev_field counts_added_fields[] = {", "static const ev_field counts_added_fields[] = {{")],
]
CHECK_ERROR_EDITS = [
    [edit(COUNTS_H, "uint16_t label_bytes;\n    uint8_t reserved[6];\n} counts_add;",
          "uint16_t label_bytes;\n    uint8_t reserved[2];\n    uint32_t pad;\n} counts_add;")],
    [("remove", COUNTS_LOCK)],
    [("write", "systems/demo_tally/counts/other/other.lock", "lock 1 tally.other 2\nhead 0 " + "0" * 64 + "\n")],
    [edit(COUNTS_C, "const ev_catalog counts_catalog = {", "const ev_catalog counts_catalog[1] = {")],
]


def model_lock(catalog, models):
    """The lock file text section 3.3 defines, built from computed models."""
    lines = [f"lock 1 {catalog.name} {evlock.scope_word(catalog.scope)}"]
    for index, model in enumerate(models):
        lines += [evlock.entry_line(index, model)] + [evlock.range_line(item) for item in model.ranges]
    lines.append(f"head {len(models)} {evlock.chain_head(catalog.name, [model.digest for model in models])}")
    return "\n".join(lines) + "\n"


class Vectors(unittest.TestCase):

    def entries(self, root):
        index = evlock.build_index(root)
        return {entry.name: entry for entry in index.entries.values()}, index

    def test_canonical_text_of_counts_add_and_the_nested_probe_match_section_3_3(self):
        with tree() as built:
            entries, _ = self.entries(built.root)
            self.assertEqual(evlock.entry_model(entries["counts.add"])[0], COUNTS_ADD_TEXT)
            self.assertEqual(evlock.entry_model(entries["probe.nested"])[0], PROBE_TEXT)

    def test_every_entry_hash_of_the_design_is_reproduced_from_struct_text(self):
        with tree() as built:
            entries, _ = self.entries(built.root)
            for name, digest in ENTRY_VECTORS.items():
                with self.subTest(entry=name):
                    self.assertEqual(evlock.entry_digest(evlock.entry_model(entries[name])[0]), digest)

    def test_chain_start_of_tally_counts_is_the_design_vector(self):
        self.assertEqual(hashlib.sha256(b"tally.counts").hexdigest(), TALLY_COUNTS_H0)
        self.assertEqual(evlock.chain_head("tally.counts", []), TALLY_COUNTS_H0)

    def test_every_lock_of_the_design_is_rebuilt_byte_for_byte_with_its_range_lines(self):
        with tree() as built:
            _, index = self.entries(built.root)
            locks = evlock.Locks(built.root)
            for catalog in index.catalogs:
                with self.subTest(catalog=catalog.name):
                    path = locks.path_in(catalog.directory)
                    self.assertEqual(model_lock(catalog, evlock.catalog_models(catalog, index)), built.read(path))
                    if catalog.name in HEAD_VECTORS:
                        self.assertEqual(locks.of(catalog.directory).head_digest, HEAD_VECTORS[catalog.name])

    def test_ranges_are_not_hashed(self):
        with tree([edit(DESK_C, WAITING_REQUEST, WAITING_REQUEST.replace("DESK_REQUEST_MAX", "300"))]) as built:
            entries, _ = self.entries(built.root)
            text, ranges = evlock.entry_model(entries["desk.waiting"])
            self.assertEqual(evlock.entry_digest(text), ENTRY_VECTORS["desk.waiting"])
            self.assertEqual(ranges, [("field", "request", 0, 300)])


class Findings(unittest.TestCase):

    def expect(self, cases, command, extra=()):
        for position, (finding, edits) in enumerate(cases):
            with self.subTest(case=position, finding=finding), tree(edits, committed=bool(extra)) as built:
                findings, _ = command(built.root, *extra)
                self.assertEqual(names(findings), {finding}, findings)
                code, _ = run_main(evlock.main, ["--root", built.root, command.__name__[4:]] + list(extra))
                self.assertEqual(code, evlock.EXIT_FINDINGS)

    def test_lint_reports_each_row_finding_and_library_entry_redefined(self):
        self.expect(LINT_CASES, evlock.run_lint)

    def test_lint_ties_a_catalog_name_to_its_directory(self):
        self.expect(NAME_CASES, evlock.run_lint)
        names = {"systems/demo_tally": "tally", "systems/demo_kiosk": "kiosk"}
        self.assertEqual(evlock.path_name("systems/demo_tally/counts/catalog", names), "tally.counts")
        self.assertEqual(evlock.path_name("systems/demo_kiosk/foreign", names), "kiosk.foreign")
        self.assertEqual(evlock.path_name("lib/mod/roll/catalog", names), "roll")
        self.assertIsNone(evlock.path_name("lib/rt/evdecl", names))
        with tree() as built:
            self.assertEqual(evlock.load_system_names(built.root), names)
            self.assertEqual(evlock.name_findings(evlock.build_index(built.root), built.root), [])

    def test_check_reports_each_lock_finding_and_the_library_mismatches(self):
        self.expect(CHECK_CASES, evlock.run_check)

    def test_grows_refuses_a_lock_that_does_not_extend_the_base_and_any_tightened_range(self):
        self.expect(GROWS_CASES, evlock.run_grows, ("base",))

    def test_the_sample_tree_passes_lint_check_and_grows(self):
        with tree(committed=True) as built:
            for command in (["lint"], ["check"], ["grows", "base"]):
                with self.subTest(command=command[0]):
                    code, output = run_main(evlock.main, ["--root", built.root] + command)
                    self.assertEqual(code, evlock.EXIT_CLEAN, output)
                    self.assertIn("0 findings", output)

    def test_widened_dropped_and_appended_ranges_and_entries_grow(self):
        for position, edits in enumerate(GROWS_PASSING):
            with self.subTest(case=position), tree(edits, committed=True) as built:
                self.assertEqual(evlock.run_grows(built.root, "base")[0], [])

    def test_grows_refuses_a_lock_that_was_a_link_on_the_base(self):
        for position, (finding, base, edits) in enumerate(GROWS_FROM_BASE):
            with self.subTest(case=position), tree(edits, committed=True, base=base) as built:
                findings, _ = evlock.run_grows(built.root, "base")
                self.assertEqual(names(findings), {finding}, findings)
                self.assertTrue(findings[0].where.endswith(f":{DESK_LOCK}"), findings)

    def test_a_lock_under_tests_is_a_fixture_and_never_compared(self):
        for position, (base, edits) in enumerate(GROWS_PASSING_FROM_BASE):
            with self.subTest(case=position), tree(edits, committed=True, base=base) as built:
                findings, summary = evlock.run_grows(built.root, "base")
                self.assertEqual(findings, [])
                self.assertIn("6 catalog lock files of base base", summary)
        self.assertTrue(evlock.catalog_lock("lib/rt/evdecl/runtime.lock"))
        self.assertFalse(evlock.catalog_lock("lib/rt/evcat/tests/fixtures/runtime.lock"))
        self.assertFalse(evlock.catalog_lock("tools/tests/fixtures/demo/lib/rt/evdecl/runtime.lock"))
        self.assertFalse(evlock.catalog_lock("lib/rt/evdecl/runtime.lock.orig"))

    def test_a_link_is_reported_without_being_followed(self):
        with tree([("link", DESK_LOCK, "../../../../no-such-file.lock")]) as built:
            findings, _ = evlock.run_check(built.root)
            self.assertEqual([(finding.name, finding.where) for finding in findings], [("lock-is-link", DESK_LOCK)])

    def test_a_range_on_a_reserved_field_is_refused_and_says_why(self):
        details = {}
        for low, high in ((1, 9), (0, 0)):
            bounded = ASK_RESERVED[:-1] + f", .bounded = true, .low = {low}, .high = {high}}}"
            with tree([edit(DESK_C, ASK_RESERVED, bounded)]) as built:
                details[low] = [finding.detail for finding in evlock.run_lint(built.root)[0]]
        self.assertEqual(details[1], ["reserved field 'reserved' has the range 1..9; every event of the entry fails "
                                      "the value check"])
        self.assertEqual(details[0], ["reserved field 'reserved' has the range 0..0; a reserved field is always "
                                      "zero, so the range only misleads"])
        for position, edits in enumerate(LINT_PASSING):
            with self.subTest(case=position), tree(edits) as built:
                self.assertEqual(evlock.run_lint(built.root)[0], [])

    def test_a_widening_made_in_rows_and_lock_together_passes_check(self):
        widened = [edit(DESK_C, WAITING_REQUEST, WAITING_REQUEST.replace("DESK_REQUEST_MAX", "300")),
                   edit(DESK_LOCK, "range field request 0 255\n2 desk", "range field request 0 300\n2 desk")]
        with tree(widened) as built:
            self.assertEqual(evlock.run_check(built.root)[0], [])


ROLL_PRESENT = "0 roll.present 991f"
WRITE_UNRESOLVED = [
    (DESK_C, [edit(ROLL_LOCK, ROLL_PRESENT, "0 roll.absent 991f")]),
    (DESK_C, [edit(ROLL_LOCK, ROLL_PRESENT, "0 roll.present 001f")]),
    (DESK_C, [edit(ROLL_LOCK, "range field system 1 16", "range field system 1 15")]),
    (DESK_C, [edit(ROLL_LOCK, "range field label_bytes 0 32\n", "")]),
    (DESK_C, ROLL_LINK),
    (DESK_C, [("remove", ROLL_LOCK)]),
    (FOREIGN_C, [edit(COUNTS_LOCK, "0 counts.add 2cca", "0 counts.add 3cca")]),
    (FOREIGN_C, [edit(COUNTS_LOCK, "range field amount -1000 1000", "range field amount -999 1000")]),
]
WRITE_NO_CATALOG = ["lib/mod/no_such/catalog", "lib/mod/roll/src/roll_on.c", "lib/mod/roll", "lib/mod/roll/catalog/roll.lock",
                    ".", "..", "../tree/lib/mod/roll/catalog", os.sep]
DESK_EXTRA = [edit(DESK_C, "static const ev_entry *const desk_entries", EXTRA_ENTRY.replace("roll.extra", "desk.extra") +
                   "static const ev_entry *const desk_entries"),
              edit(DESK_C, DESK_LIST, DESK_LIST + ", &desk_extra_entry")]
WRITE_PADDED = [edit(COUNTS_H, "uint8_t reserved[6];\n} counts_add;", "uint8_t reserved[2];\n} counts_add;"),
                edit(COUNTS_C, "offsetof(counts_add, reserved), .count = 6", "offsetof(counts_add, reserved), .count = 2")]
REAL_LOCKS = [("lib/rt/evdecl", "lib/rt/evdecl/runtime.lock"), ("lib/rt/evdecl/src/evdecl_runtime.c", "lib/rt/evdecl/runtime.lock"),
              ("lib/mod/http/catalog", "lib/mod/http/catalog/http.lock"),
              ("lib/mod/http/catalog/http_catalog.c", "lib/mod/http/catalog/http.lock")]


def write_main(root, target):
    """Runs `evlock.py --root <root> write <target>`; returns the exit code, standard output and standard error."""
    output, errors = io.StringIO(), io.StringIO()
    with contextlib.redirect_stdout(output), contextlib.redirect_stderr(errors):
        code = evlock.main(["--root", root, "write", target])
    return code, output.getvalue(), errors.getvalue()


def lint_target(edits):
    """The catalog directory a lint case's edits are about."""
    path = edits[-1][1]
    return os.path.dirname(COUNTS_C) if path == SCOPES else os.path.dirname(path)


def tree_state(root):
    """Every path under the root with its type, size, mode and times, and git's view of the work tree."""
    state = []
    for directory, subdirectories, files in os.walk(root):
        subdirectories[:] = sorted(name for name in subdirectories if name != ".git")
        for name in sorted(subdirectories + files):
            info = os.lstat(os.path.join(directory, name))
            state.append((os.path.relpath(os.path.join(directory, name), root), info.st_mode, info.st_size,
                          info.st_mtime_ns, info.st_ctime_ns))
    status = subprocess.run(["git", "-C", root, "status", "--porcelain", "--ignored", "--untracked-files=all"],
                            capture_output=True, check=True)
    return state, status.stdout


class Write(unittest.TestCase):

    def assert_written(self, root, target, lock):
        code, output, errors = write_main(root, target)
        self.assertEqual(code, evlock.EXIT_CLEAN, errors)
        with open(os.path.join(root, lock), "rb") as handle:
            self.assertEqual(output.encode("ascii"), handle.read())
        self.assertIn("wrote no file", errors)
        return output

    def written(self, built):
        """The text `write` prints for each catalog of a tree, by directory, source and absolute path alike."""
        index, locks, texts = evlock.build_index(built.root), evlock.Locks(built.root), {}
        for catalog in index.catalogs:
            lock = locks.path_in(catalog.directory)
            for target in (catalog.directory, catalog.unit.path, built.path(catalog.unit.path)):
                with self.subTest(catalog=catalog.name, target=target):
                    texts[catalog.name] = self.assert_written(built.root, target, lock)
        return texts

    def test_write_reproduces_every_fixture_lock_that_check_passes_byte_for_byte(self):
        with tree() as built:
            self.assertEqual(evlock.run_check(built.root)[0], [])
            texts = self.written(built)
        self.assertEqual(set(texts), {"rt", "tally.counts", "kiosk.desk", "kiosk.foreign", "roll", "probe"})
        self.assertIn("range record value -9223372036854775808 -1\n", texts["probe"])
        self.assertIn(DESK_ROLL_LINES, texts["kiosk.desk"])
        self.assertIn("0 counts.add " + ENTRY_VECTORS["counts.add"] + "\n", texts["kiosk.foreign"])

    def test_written_locks_carry_every_entry_and_head_vector_of_the_design(self):
        with tree() as built:
            texts = self.written(built)
        found = {}
        for name, text in texts.items():
            lock = evlock.parse_lock(text.encode("ascii"), name)
            found.update({entry.name: entry.digest for entry in lock.entries})
            if name in HEAD_VECTORS:
                self.assertEqual(lock.head_digest, HEAD_VECTORS[name])
        self.assertEqual({name: found[name] for name in ENTRY_VECTORS}, ENTRY_VECTORS)

    def test_write_reproduces_the_real_catalogs_of_the_tree_byte_for_byte(self):
        for target, lock in REAL_LOCKS:
            with self.subTest(target=target):
                self.assert_written(REPOSITORY, target, lock)
        command = ["python3", "-I", "-B", "tools/evlock.py", "write", "lib/mod/http/catalog"]
        result = subprocess.run(command, cwd=REPOSITORY, capture_output=True, check=False)
        self.assertEqual(result.returncode, evlock.EXIT_CLEAN, result.stderr)
        with open(os.path.join(REPOSITORY, "lib/mod/http/catalog/http.lock"), "rb") as handle:
            self.assertEqual(result.stdout, handle.read())

    def test_a_written_lock_passes_check_and_an_appended_entry_grows(self):
        with tree(DESK_EXTRA + [("remove", COUNTS_LOCK)], committed=True) as built:
            original = built.read(DESK_LOCK)
            built.write(DESK_LOCK, write_main(built.root, os.path.dirname(DESK_C))[1])
            self.assertTrue(built.read(DESK_LOCK).startswith(original[:original.index("head 4")]))
            self.assertIn("4 desk.extra ", built.read(DESK_LOCK))
            code, output, _ = write_main(built.root, os.path.dirname(COUNTS_C))
            self.assertEqual(code, evlock.EXIT_CLEAN)
            built.write(COUNTS_LOCK, output)
            self.assertEqual(evlock.run_check(built.root)[0], [])
            self.assertEqual(evlock.run_grows(built.root, "base")[0], [])

    def test_a_rewritten_lock_passes_check_but_grows_still_refuses_what_it_refused(self):
        cases = [("range-tightened", [edit(DESK_C, WAITING_REQUEST, WAITING_REQUEST.replace("DESK_REQUEST_MAX", "200"))]),
                 ("lock-not-extending-base", [edit(DESK_C, DESK_LIST, DESK_LIST.replace("&desk_ask_entry, ", "") +
                                                   ", &desk_ask_entry")]),
                 ("lock-not-extending-base", [edit(DESK_C, WAITING_RESERVED, ".offset = offsetof(desk_waiting, reserved)")])]
        for finding, edits in cases:
            with self.subTest(finding=finding), tree(edits, committed=True) as built:
                built.write(DESK_LOCK, write_main(built.root, DESK_C)[1])
                self.assertEqual(evlock.run_check(built.root)[0], [])
                self.assertEqual(names(evlock.run_grows(built.root, "base")[0]), {finding})

    def test_a_catalog_with_lint_findings_prints_nothing_and_exits_with_them(self):
        for finding, edits in LINT_CASES + NAME_CASES:
            with self.subTest(finding=finding, edits=edits), tree(edits) as built:
                code, output, errors = write_main(built.root, lint_target(edits))
                self.assertEqual((code, output), (evlock.EXIT_FINDINGS, ""))
                self.assertTrue(errors.startswith(finding + " "), errors)
                self.assertIn("nothing printed", errors)

    def test_a_lint_finding_of_another_catalog_does_not_stop_write(self):
        with tree(LINT_CASES[0][1]) as built:
            self.assertEqual(write_main(built.root, DESK_C)[0], evlock.EXIT_CLEAN)
            self.assertEqual(write_main(built.root, COUNTS_C)[0], evlock.EXIT_FINDINGS)

    def test_a_source_it_cannot_parse_prints_nothing_and_exits_2(self):
        for position, edits in enumerate(SOURCE_ERROR_EDITS + CHECK_ERROR_EDITS[3:] + [WRITE_PADDED]):
            with self.subTest(case=position), tree(edits) as built:
                code, output, errors = write_main(built.root, os.path.dirname(COUNTS_C))
                self.assertEqual((code, output), (evlock.EXIT_ERROR, ""))
                self.assertIn("evlock write: error:", errors)

    def test_a_library_or_foreign_entry_its_owner_lock_does_not_resolve_is_an_error(self):
        for position, (source, edits) in enumerate(WRITE_UNRESOLVED):
            with self.subTest(case=position), tree(edits) as built:
                code, output, errors = write_main(built.root, source)
                self.assertEqual((code, output), (evlock.EXIT_ERROR, ""), errors)
                self.assertIn("evlock write: error:", errors)

    def test_a_target_that_names_no_catalog_is_an_error(self):
        with tree() as built:
            for target in WRITE_NO_CATALOG:
                with self.subTest(target=target):
                    code, output, _ = write_main(built.root, target)
                    self.assertEqual((code, output), (evlock.EXIT_ERROR, ""))
        with self.assertRaises(SystemExit) as stopped, contextlib.redirect_stderr(io.StringIO()):
            evlock.main(["write"])
        self.assertEqual(stopped.exception.code, evlock.EXIT_ERROR)

    def test_write_changes_no_file_of_the_tree(self):
        with tree(committed=True) as built:
            before = tree_state(built.root)
            self.written(built)
            write_main(built.root, os.path.dirname(COUNTS_C) + "/missing")
            after = tree_state(built.root)
        self.assertEqual(before[1], b"")
        self.assertEqual(after, before)

    def test_help_says_that_write_writes_no_file(self):
        with self.assertRaises(SystemExit) as stopped, contextlib.redirect_stdout(io.StringIO()) as output:
            evlock.main(["write", "--help"])
        self.assertEqual(stopped.exception.code, 0)
        self.assertIn("never writes or changes a file", " ".join(output.getvalue().split()))
        self.assertIn("write <catalog>", evlock.__doc__)


class FailsClosed(unittest.TestCase):

    def assert_error(self, arguments, edits=(), committed=False):
        with tree(edits, committed) as built:
            code, output = run_main(evlock.main, ["--root", built.root] + arguments)
            self.assertEqual(code, evlock.EXIT_ERROR, output)
            self.assertIn("error:", output)

    def test_malformed_lock_files_stop_check_and_grows(self):
        for position, change in enumerate(LOCK_SYNTAX_EDITS):
            with self.subTest(case=position):
                self.assert_error(["check"], [change])
                self.assert_error(["grows", "base"], [change], committed=True)

    def test_sources_it_cannot_understand_stop_lint_and_check(self):
        for position, edits in enumerate(SOURCE_ERROR_EDITS):
            with self.subTest(case=position):
                self.assert_error(["lint"], edits)
                self.assert_error(["check"], edits)

    def test_implicit_padding_and_a_missing_lock_stop_check(self):
        for position, edits in enumerate(CHECK_ERROR_EDITS):
            with self.subTest(case=position):
                self.assert_error(["check"], edits)

    def test_an_unreadable_lock_file_is_an_error(self):
        with tree([("remove", DESK_LOCK)]) as built:
            os.mkdir(built.path(DESK_LOCK))
            self.assertEqual(run_main(evlock.main, ["--root", built.root, "check"])[0], evlock.EXIT_ERROR)

    def test_a_scope_file_with_a_name_twice_or_a_root_twice_stops_lint(self):
        for position, edits in enumerate(SCOPE_ERRORS):
            with self.subTest(case=position):
                self.assert_error(["lint"], edits)

    def test_a_first_line_naming_another_catalog_is_an_error(self):
        self.assert_error(["check"], [edit(DESK_LOCK, "lock 1 kiosk.desk 1", "lock 1 kiosk.other 1")])

    def test_an_unknown_base_revision_or_a_tree_without_git_is_an_error(self):
        self.assert_error(["grows", "no-such-revision"], committed=True)
        self.assert_error(["grows", "base"])

    def test_a_missing_root_is_an_error(self):
        code, _ = run_main(evlock.main, ["--root", os.path.join(os.sep, "nonexistent-t522-root"), "check"])
        self.assertEqual(code, evlock.EXIT_ERROR)

    def test_no_catalogs_is_reported_as_nothing_checked(self):
        with tree() as built:
            for directory in ("lib", "systems", "apps"):
                shutil.rmtree(built.path(directory))
            code, output = run_main(evlock.main, ["--root", built.root, "check"])
            self.assertEqual(code, evlock.EXIT_CLEAN)
            self.assertIn("found no catalogs; nothing checked", output)


if __name__ == "__main__":
    unittest.main()

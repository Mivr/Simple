"""Tests of tools/evborders.py: every finding of runtime.md section 7.4 fails one fixture, and twins pass."""

import unittest

from fixturetree import evborders, evlock, names, run_main, tree

COUNTER = "systems/demo_tally/counts/counter"
COUNTER_BUCK = f"{COUNTER}/BUCK"
COUNTER_GLUE = f"{COUNTER}/src/counter_glue.c"
COUNTS_BUCK = "systems/demo_tally/counts/catalog/BUCK"
ROLL_BUCK = "lib/mod/roll/BUCK"
ROLL_GLUE = "lib/mod/roll/src/roll_glue.c"
LOOP_BUCK = "lib/drv/loop/BUCK"
ACCESS_BUCK = "lib/edge/access/BUCK"
CALLER_BUCK = "lib/view/caller/BUCK"
APP_BUCK = "apps/demo/app/BUCK"
SCOPES = "tools/evscopes.toml"
COUNTER_DEPS = 'deps = ["//lib/rt/evcontract:evcontract"],'
COUNTER_TEST_DEPS = 'deps = [":counter", "//lib/rt/evtest:evtest"],\n)\n\nc_fuzz'
ROLL_DEPS = 'deps = ["//lib/rt/evcontract:evcontract"],'
COUNTS_DEPS = 'deps = ["//lib/mod/roll/catalog:catalog"],'
LOOP_DEPS = '"//lib/drv/socket:socket"]'
ACCESS_DEPS = '"//lib/edge/tokencheck:tokencheck"]'
CALLER_DEPS = '"//lib/mod/people/catalog:catalog"]'
STRAY_BUCK = 'load("@gate//rules:c.bzl", "c_library")\n\nc_library(name = "stray", srcs = ["stray.c"], deps = [])\n'
ROLL_EMIT_ROW = "{.kind = ROLL_SLOT_PRESENT, .most = 1"
ROLL_RESERVE = "ev_reserve(out, ROLL_SLOT_PRESENT,"
EXTRA_FUNCTION = "\nint counter_extra(void) {\n    return 1;\n}\n"


def edit(path, old, new):
    return ("edit", path, old, new)


def add_dep(path, anchor, label):
    return edit(path, anchor, anchor.replace("[", f'["{label}", ', 1))


def counter_dep(label):
    return add_dep(COUNTER_BUCK, COUNTER_DEPS, label)


def counter_test_dep(label):
    return add_dep(COUNTER_BUCK, COUNTER_TEST_DEPS, label)


def library_dep(path, anchor, label):
    return edit(path, anchor, anchor[:-1] + f', "{label}"]')


CASES = [
    ("target-without-scope", [("write", "systems/stray/part/BUCK", STRAY_BUCK)]),
    ("target-without-scope", [("write", "systems/demo_tally/counts/BUCK", STRAY_BUCK)]),
    ("target-without-scope", [("write", "apps/other/app/BUCK", STRAY_BUCK)]),
    ("target-without-scope", [("write", "lib/mod/roll/extra/BUCK", STRAY_BUCK)]),
    ("module-reaches-host", [counter_dep("//lib/rt/evhost:evhost")]),
    ("module-reaches-host", [counter_dep("//lib/sim/simfs:simfs")]),
    ("module-reaches-host", [counter_test_dep("//lib/io/posix_fs:posix_fs")]),
    ("module-reaches-host", [add_dep(ROLL_BUCK, ROLL_DEPS, "//lib/drv/loop:loop")]),
    ("module-reaches-host", [add_dep(COUNTS_BUCK, COUNTS_DEPS, "//lib/edge/access:access")]),
    ("module-reaches-host", [counter_dep("//lib/mod/people/extra/catalog:catalog")]),
    ("crosses-subsystem", [counter_dep("//systems/demo_tally/other/helper:helper")]),
    ("crosses-system", [counter_dep("//systems/demo_kiosk/desk/desk:desk")]),
    ("crosses-system", [add_dep(COUNTS_BUCK, COUNTS_DEPS, "//systems/demo_kiosk/system:system")]),
    ("generic-reaches-system", [add_dep(ROLL_BUCK, ROLL_DEPS, "//systems/demo_tally/counts/catalog:catalog")]),
    ("test-reaches-component", [counter_test_dep("//systems/demo_tally/system:system")]),
    ("test-reaches-component", [counter_test_dep("//systems/demo_tally/other/helper:helper")]),
    ("test-reaches-component", [counter_test_dep("//systems/demo_kiosk/desk/desk:desk")]),
    ("catalog-without-lock", [("remove", "systems/demo_tally/counts/catalog/counts.lock")]),
    ("catalog-without-lock", [edit(COUNTS_BUCK, 'src = "counts.lock"', 'src = "other.lock"')]),
    ("catalog-without-lock", [edit(COUNTS_BUCK, 'name = "counts_lock_test"', 'name = "counts_layout_test"')]),
    ("catalog-without-lock", [("remove", "lib/mod/probe/catalog/BUCK")]),
    ("application-without-wiring-test", [("remove", "apps/demo/app/tests/demo_wiring_test.c")]),
    ("application-without-wiring-test", [edit(APP_BUCK, "c_test(\n    name", "c_library(\n    name")]),
    ("raw-contract-call", [edit(f"{COUNTER}/src/counter_fold.c", "    state->changes++;",
                                "    state->changes++;\n    (void)ev_view_state(NULL, 0, 0);")]),
    ("raw-contract-call", [edit(f"{COUNTER}/src/counter_on.c", "    (void)head;", "    (void)head;\n    out->commit(out);")]),
    ("glue-emit-undeclared", [edit(COUNTER_GLUE, "ev_reserve(out, COUNTS_REFUSED,", "ev_reserve(out, COUNTS_ADD,")]),
    ("glue-read-mismatch", [edit(COUNTER_GLUE, '.bytes = sizeof(counter_totals)},\n};\n\nconst ev_module',
                                 '.bytes = sizeof(counter_state)},\n};\n\nconst ev_module')]),
    ("glue-read-mismatch", [edit(COUNTER_GLUE, "ev_view_state(view, 0,", "ev_view_state(view, 1,")]),
    ("thunk-entry-mismatch", [edit(COUNTER_GLUE, ".least = sizeof(counts_add)", ".least = sizeof(counts_added)")]),
    ("thunk-entry-mismatch", [edit(COUNTER_GLUE, "    counts_add event;", "    counts_added event;")]),
    ("glue-shape", [edit(COUNTER_GLUE, "\nconst counter_totals", EXTRA_FUNCTION + "\nconst counter_totals")]),
    ("glue-shape", [edit(COUNTER_GLUE, "memcpy(&event, payload, sizeof event);\n    counter_on_add",
                         "memcpy(&event, payload, sizeof(counts_add));\n    counter_on_add")]),
    ("glue-shape", [("remove", COUNTER_GLUE)]),
    ("glue-shape", [("write", f"{COUNTER}/src/extra_glue.c", "#include <stddef.h>\n")]),
    ("glue-shape", [edit(ROLL_GLUE, "ROLL_LABEL_MAX = 32", "LABEL_MAX = 32")]),
    ("glue-shape", [edit(COUNTER_GLUE, "#include <string.h>", "#include <string.h>\n#define COUNTER_ONE 1")]),
    ("generic-absolute-kind", [edit(ROLL_GLUE, ROLL_EMIT_ROW, "{.kind = 4099, .most = 1"),
                               edit(ROLL_GLUE, ROLL_RESERVE, "ev_reserve(out, 4099,")]),
    ("generic-absolute-kind", [edit(ROLL_GLUE, ROLL_EMIT_ROW, "{.kind = COUNTS_ROLL_PRESENT, .most = 1"),
                               edit(ROLL_GLUE, ROLL_RESERVE, "ev_reserve(out, COUNTS_ROLL_PRESENT,")]),
    ("library-reaches-outside", [library_dep(LOOP_BUCK, LOOP_DEPS, "//lib/sim/simfs:simfs")]),
    ("library-reaches-outside", [library_dep(LOOP_BUCK, LOOP_DEPS, "//systems/demo_tally/counts/catalog:catalog")]),
    ("library-reaches-outside", [library_dep(ACCESS_BUCK, ACCESS_DEPS, "//lib/io/posix_fs:posix_fs")]),
    ("library-reaches-outside", [library_dep(ACCESS_BUCK, ACCESS_DEPS, "//lib/drv/loop:loop")]),
    ("library-reaches-outside", [library_dep(CALLER_BUCK, CALLER_DEPS, "//lib/rt/evhost:evhost")]),
    ("library-reaches-outside", [library_dep(CALLER_BUCK, CALLER_DEPS, "//lib/mod/people/extra/catalog:catalog")]),
]
PASSING = [
    [counter_dep("//systems/demo_tally/other/catalog:catalog")],
    [counter_dep("//systems/demo_kiosk/foreign:foreign")],
    [counter_dep("//lib/view/rows:rows")],
    [counter_test_dep("//systems/demo_tally/counts/other:other")],
    [counter_test_dep("//lib/sim/simfs:simfs")],
    [library_dep(LOOP_BUCK, LOOP_DEPS, "//lib/drv/https:https")],
    [library_dep(ACCESS_BUCK, ACCESS_DEPS, "//lib/io/rs256:rs256")],
    [library_dep(CALLER_BUCK, CALLER_DEPS, "//lib/view/args:args")],
    [library_dep(CALLER_BUCK, CALLER_DEPS, "//lib/mod/clock/catalog:catalog")],
    [("write", "systems/oldclub/base/kit/BUCK", "_X = 1\nnot starlark at all (\n")],
]
INPUT_ERRORS = [
    [("remove", SCOPES)],
    [edit(SCOPES, "[legacy]", "[legacy")],
    [edit(SCOPES, "[legacy]", "[extra]\nkey = 1\n\n[legacy]")],
    [edit(SCOPES, 'roots = ["systems/oldclub"]', 'roots = ["systems/demo_tally"]')],
    [edit(SCOPES, 'root = "apps/demo"', 'root = "apps/other"')],
    [edit(SCOPES, '"lib/mod/*/catalog"]\ntest', '"lib/mod/*/catalog", "../x"]\ntest')],
    [edit(SCOPES, "view_may_use", "views_may_use")],
    [edit(COUNTER_BUCK, COUNTER_DEPS, "deps = _DEPS,")],
    [edit(COUNTER_BUCK, COUNTER_DEPS, 'deps = ["@foo//lib/x:x"],')],
    [edit(COUNTER_BUCK, COUNTER_DEPS, 'deps = ["//lib/rt/evcontract:evcontract"] + [],')],
    [edit(COUNTER_BUCK, "c_library(", "cxx_library(")],
    [edit(COUNTER_BUCK, "c_library(", "c_library(\n    *ARGS,")],
    [edit(COUNTER_BUCK, "c_library(", "_X = [1]\n\nc_library(")],
    [edit(COUNTER_BUCK, COUNTER_DEPS, 'deps = ["gate//ctest:ctest"],')],
    [edit(COUNTER_BUCK, "c_library(", "c_library((")],
    [edit(COUNTER_GLUE, "static const ev_handler counter_handlers[] = {",
          "static const ev_handler counter_handlers[] = {{")],
    [edit(COUNTER_GLUE, ".entry = &counts_add_entry, .handle", ".entry = &counts_nothing_entry, .handle")],
]


class Findings(unittest.TestCase):

    def test_each_failing_fixture_fails_with_exactly_its_finding(self):
        for position, (finding, edits) in enumerate(CASES):
            with self.subTest(case=position, finding=finding), tree(edits) as built:
                findings, _ = evborders.run(built.root)
                self.assertEqual(names(findings), {finding}, findings)
                self.assertEqual(run_main(evborders.main, ["--root", built.root])[0], evlock.EXIT_FINDINGS)

    def test_the_sample_tree_passes_and_says_what_it_checked(self):
        with tree() as built:
            code, output = run_main(evborders.main, ["--root", built.root])
            self.assertEqual(code, evlock.EXIT_CLEAN, output)
            self.assertIn("15 packages with 33 targets, 3 glue files, 5 catalog directories checked", output)
            self.assertIn("1 legacy packages under systems/oldclub not checked; 0 findings", output)

    def test_passing_twins_pass(self):
        for position, edits in enumerate(PASSING):
            with self.subTest(case=position), tree(edits) as built:
                self.assertEqual(evborders.run(built.root)[0], [])

    def test_a_star_matches_exactly_one_path_part(self):
        self.assertTrue(evborders.allowed_by("lib/mod/people/catalog", ["lib/mod/*/catalog"]))
        self.assertTrue(evborders.allowed_by("lib/mod/people/catalog/sub", ["lib/mod/*/catalog"]))
        self.assertFalse(evborders.allowed_by("lib/mod/people/extra/catalog", ["lib/mod/*/catalog"]))
        self.assertFalse(evborders.allowed_by("lib/mod/catalog", ["lib/mod/*/catalog"]))
        self.assertFalse(evborders.allowed_by("lib/formats", ["lib/fmt"]))

    def test_an_application_not_yet_present_is_named_as_not_checked(self):
        with tree([("rmtree", "apps")]) as built:
            code, output = run_main(evborders.main, ["--root", built.root])
            self.assertEqual(code, evlock.EXIT_CLEAN, output)
            self.assertIn("application 'demo': apps/demo not present, not checked", output)


class FailsClosed(unittest.TestCase):

    def test_inputs_it_cannot_read_or_understand_are_errors(self):
        for position, edits in enumerate(INPUT_ERRORS):
            with self.subTest(case=position), tree(edits) as built:
                code, output = run_main(evborders.main, ["--root", built.root])
                self.assertEqual(code, evlock.EXIT_ERROR, output)
                self.assertIn("evborders: error:", output)


if __name__ == "__main__":
    unittest.main()

"""Tests of tools/wave5-check.sh: seven checks, clean on the sample, non-zero on every failing fixture, and on this
repository exactly the findings of repository_findings.txt."""

import collections
import os
import re
import subprocess
import unittest

import test_evborders
import test_evlock
from fixturetree import REPOSITORY, TESTS, TOOLS, tree

SCRIPT = os.path.join(TOOLS, "wave5-check.sh")
KNOWN = os.path.join(TESTS, "repository_findings.txt")
COUNTER_ON = "systems/demo_tally/counts/counter/src/counter_on.c"
COUNTER_H = "systems/demo_tally/counts/counter/counter.h"
NO_GATE = {"RIGOR_GATE_DIR": "/nonexistent-gate"}
LIMITS_CASES = [
    ("comment", [("edit", COUNTER_ON, "    (void)head;", "    (void)head; // a comment")]),
    ("short-name", [("edit", COUNTER_ON, "    (void)head;", "    int ab = 0;\n    (void)ab;\n    (void)head;")]),
    ("file-without-limits-scope", [("write", "tools/thing/thing.c", "int thing_one(void);\n")]),
]
TAG_CASES = [
    ("untagged", [("edit", COUNTER_H, "typedef struct counter_totals {", "typedef struct {")]),
    ("untagged", [("edit", COUNTER_H, "typedef struct counter_state {", "typedef union {")]),
]
FAILING = (test_evlock.LINT_CASES + test_evlock.NAME_CASES + test_evlock.CHECK_CASES + test_evlock.GROWS_CASES +
           test_evborders.CASES + LIMITS_CASES + TAG_CASES + [("error", [edit]) for edit in test_evlock.LOCK_SYNTAX_EDITS] +
           [("error", edits) for edits in test_evlock.SOURCE_ERROR_EDITS + test_evlock.CHECK_ERROR_EDITS] +
           [("error", edits) for edits in test_evborders.INPUT_ERRORS + test_evlock.SCOPE_ERRORS])
NOTES = ("evlock ", "evborders: ", "evlimits: ", "wave5-check: ", "debtcheck: ", "tagtypedefs: ", "application '")
LOCK_SUMMARIES = (r"evlock lint: .*, 0 findings", r"evlock check: .*, 0 findings", r"evlock grows: .*, 0 findings")


def run_script(directory, *arguments, environment=None):
    result = subprocess.run([SCRIPT] + list(arguments), cwd=directory, capture_output=True, text=True, check=False,
                            env=dict(os.environ, **(environment or {})))
    return result.returncode, result.stdout + result.stderr


def without_line(finding):
    """`<finding> <where>: <detail>` with the line number dropped from <where>, so that an edit above a finding
    does not change it."""
    name, _, rest = finding.partition(" ")
    where, _, detail = rest.partition(": ")
    return f"{name} {re.sub(r':[0-9]+$', '', where)}: {detail}"


def findings_of(output):
    """Every line that is not a tool's summary or note: the findings, and anything else a tool printed."""
    return collections.Counter(without_line(line) for line in output.split("\n") if line and not line.startswith(NOTES))


def known_findings():
    with open(KNOWN, encoding="utf-8") as handle:
        return collections.Counter(line for line in handle.read().split("\n") if line)


class Wave5Check(unittest.TestCase):

    def test_the_sample_tree_passes_all_seven_checks(self):
        with tree(committed=True) as built:
            code, output = run_script(built.root, "base")
            self.assertEqual(code, 0, output)
            self.assertIn("wave5-check: 7 of 7 checks passed against base", output)
            self.assertIn("tagtypedefs: 38 files, 0 untagged, 0 refused", output)
            self.assertIn("0 of 0 allow entries in use; 0 findings", output)

    def test_every_failing_fixture_makes_the_script_exit_non_zero(self):
        for position, (finding, edits) in enumerate(FAILING):
            with self.subTest(case=position, finding=finding), tree(edits, committed=True) as built:
                code, output = run_script(built.root, "base", environment=NO_GATE)
                self.assertNotEqual(code, 0, output)
                self.assertIn("checks failed against base", output)
                if finding != "error":
                    self.assertIn(f"{finding} ", output)

    def test_a_touched_package_without_the_debt_tool_fails_only_the_sixth_check(self):
        with tree([("edit", COUNTER_ON, "    (void)head;", "    (void)head;\n")], committed=True) as built:
            code, output = run_script(built.root, "base", environment=NO_GATE)
            self.assertEqual(code, 1, output)
            self.assertIn("1 of 7 checks failed against base", output)
            self.assertIn("no gate directory", output)

    def test_an_untagged_typedef_fails_only_the_seventh_check(self):
        with tree(committed=True, base=TAG_CASES[0][1]) as built:
            code, output = run_script(built.root, "base")
            self.assertEqual(code, 1, output)
            self.assertIn("1 of 7 checks failed against base", output)
            self.assertIn(f"untagged {COUNTER_H}:9: struct counter_totals", output)
            self.assertIn("tagtypedefs: 38 files, 1 untagged, 0 refused", output)

    def test_a_missing_base_revision_is_a_usage_error(self):
        with tree(committed=True) as built:
            self.assertEqual(run_script(built.root)[0], 2)
            self.assertNotEqual(run_script(built.root, "no-such-revision")[0], 0)

    def test_this_repository_has_exactly_its_known_findings_and_no_error(self):
        """The merge check fails on this repository until the code of repository_findings.txt is fixed or allowed.
        This test does not hide that: the lock checks must pass, no tool may end in an error, the script exits 1
        exactly when the list is not empty, and the findings must equal the list in both directions. A new finding,
        a fixed one and any tool error all fail it; the list changes only with the change that explains it."""
        code, output = run_script(REPOSITORY, "HEAD")
        actual, known = findings_of(output), known_findings()
        self.assertEqual(code, 1 if known else 0, output)
        for summary in LOCK_SUMMARIES:
            self.assertRegex(output, summary)
        self.assertNotIn("error:", output)
        self.assertNotIn("Traceback", output)
        self.assertNotRegex(output, r"exited [^1]")
        self.assertIn("lib/rt/ev, lib/rt/elog, lib/rt/dlog, lib/rt/mbox, lib/rt/rx, lib/rt/rxindex, lib/rt/rxwire, "
                      "lib/rt/sel not checked", output)
        message = ("the findings on this repository differ from tools/tests/repository_findings.txt.\nMissing: "
                   f"{sorted((known - actual).elements())}\nNew: {sorted((actual - known).elements())}\nThe whole "
                   "current list:\n" + "\n".join(sorted(actual.elements())))
        self.assertEqual(actual, known, message)


if __name__ == "__main__":
    unittest.main()

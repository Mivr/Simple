"""Tests of tools/wave5-check.sh: five checks, clean on the sample, non-zero on every failing fixture, and on this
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
LIMITS_CASES = [
    ("comment", [("edit", COUNTER_ON, "    (void)head;", "    (void)head; // a comment")]),
    ("short-name", [("edit", COUNTER_ON, "    (void)head;", "    int ab = 0;\n    (void)ab;\n    (void)head;")]),
    ("file-without-limits-scope", [("write", "tools/thing/thing.c", "int thing_one(void);\n")]),
]
FAILING = (test_evlock.LINT_CASES + test_evlock.CHECK_CASES + test_evlock.GROWS_CASES + test_evborders.CASES +
           LIMITS_CASES + [("error", [edit]) for edit in test_evlock.LOCK_SYNTAX_EDITS] +
           [("error", edits) for edits in test_evlock.SOURCE_ERROR_EDITS + test_evlock.CHECK_ERROR_EDITS] +
           [("error", edits) for edits in test_evborders.INPUT_ERRORS])
NOTES = ("evlock ", "evborders: ", "evlimits: ", "wave5-check: ", "application '")
LOCK_SUMMARIES = (r"evlock lint: .*, 0 findings", r"evlock check: .*, 0 findings", r"evlock grows: .*, 0 findings")


def run_script(directory, *arguments):
    result = subprocess.run([SCRIPT] + list(arguments), cwd=directory, capture_output=True, text=True, check=False)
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

    def test_the_sample_tree_passes_all_five_checks(self):
        with tree(committed=True) as built:
            code, output = run_script(built.root, "base")
            self.assertEqual(code, 0, output)
            self.assertIn("wave5-check: 5 of 5 checks passed against base", output)
            self.assertIn("0 of 0 allow entries in use; 0 findings", output)

    def test_every_failing_fixture_makes_the_script_exit_non_zero(self):
        for position, (finding, edits) in enumerate(FAILING):
            with self.subTest(case=position, finding=finding), tree(edits, committed=True) as built:
                code, output = run_script(built.root, "base")
                self.assertNotEqual(code, 0, output)
                self.assertIn("checks failed against base", output)
                if finding != "error":
                    self.assertIn(f"{finding} ", output)

    def test_a_missing_base_revision_is_a_usage_error(self):
        with tree(committed=True) as built:
            self.assertEqual(run_script(built.root)[0], 2)
            self.assertNotEqual(run_script(built.root, "no-such-revision")[0], 0)

    def test_this_repository_has_exactly_its_known_findings_and_no_error(self):
        """The merge check fails on this repository until the code of repository_findings.txt is fixed or allowed.
        This test does not hide that: the lock checks must pass, the border and limits checks must end with exit 1
        (findings, never 2), and their findings must equal the list, in both directions. A new finding, a fixed one
        and any tool error all fail it; the list is updated only together with the change that explains it."""
        code, output = run_script(REPOSITORY, "HEAD")
        self.assertEqual(code, 1, output)
        for summary in LOCK_SUMMARIES:
            self.assertRegex(output, summary)
        self.assertNotIn("error:", output)
        self.assertNotIn("Traceback", output)
        self.assertRegex(output, r"wave5-check: '\S+/evborders\.py --root \S+' exited 1\n")
        self.assertRegex(output, r"wave5-check: '\S+/evlimits\.py --root \S+ HEAD' exited 1\n")
        self.assertIn("wave5-check: 2 of 5 checks failed against HEAD", output)
        self.assertIn("lib/rt/ev, lib/rt/elog, lib/rt/dlog, lib/rt/mbox, lib/rt/rx, lib/rt/rxindex, lib/rt/rxwire, "
                      "lib/rt/sel not checked", output)
        actual, known = findings_of(output), known_findings()
        message = ("the findings on this repository differ from tools/tests/repository_findings.txt.\nMissing: "
                   f"{sorted((known - actual).elements())}\nNew: {sorted((actual - known).elements())}\nThe whole "
                   "current list:\n" + "\n".join(sorted(actual.elements())))
        self.assertEqual(actual, known, message)


if __name__ == "__main__":
    unittest.main()

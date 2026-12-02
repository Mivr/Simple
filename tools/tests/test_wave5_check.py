"""Tests of tools/wave5-check.sh: clean on the sample and on this repository, non-zero on every failing fixture."""

import os
import subprocess
import unittest

import test_evborders
import test_evlock
from fixturetree import REPOSITORY, TOOLS, tree

SCRIPT = os.path.join(TOOLS, "wave5-check.sh")
FAILING = (test_evlock.LINT_CASES + test_evlock.CHECK_CASES + test_evlock.GROWS_CASES + test_evborders.CASES +
           [("error", [edit]) for edit in test_evlock.LOCK_SYNTAX_EDITS] +
           [("error", edits) for edits in test_evlock.SOURCE_ERROR_EDITS + test_evlock.CHECK_ERROR_EDITS] +
           [("error", edits) for edits in test_evborders.INPUT_ERRORS])


def run_script(directory, *arguments):
    result = subprocess.run([SCRIPT] + list(arguments), cwd=directory, capture_output=True, text=True, check=False)
    return result.returncode, result.stdout + result.stderr


class Wave5Check(unittest.TestCase):

    def test_the_sample_tree_passes_all_four_checks(self):
        with tree(committed=True) as built:
            code, output = run_script(built.root, "base")
            self.assertEqual(code, 0, output)
            self.assertIn("wave5-check: 4 of 4 checks passed against base", output)

    def test_every_failing_fixture_makes_the_script_exit_non_zero(self):
        for position, (finding, edits) in enumerate(FAILING):
            with self.subTest(case=position, finding=finding), tree(edits, committed=True) as built:
                code, output = run_script(built.root, "base")
                self.assertNotEqual(code, 0, output)
                self.assertIn("checks failed against base", output)

    def test_a_missing_base_revision_is_a_usage_error(self):
        with tree(committed=True) as built:
            self.assertEqual(run_script(built.root)[0], 2)
            self.assertNotEqual(run_script(built.root, "no-such-revision")[0], 0)

    def test_this_repository_passes_against_its_own_head(self):
        code, output = run_script(REPOSITORY, "HEAD")
        self.assertEqual(code, 0, output)
        self.assertIn("legacy packages under systems/club not checked", output)


if __name__ == "__main__":
    unittest.main()

"""Tests of bench.py: the old and the new side are two processes, each pinned to the one core, run back to back."""
import os
import sys
import tempfile
import unittest

from benchpath import PACKAGE

import bench

RECORDER = ("import os, sys, time\n"
            "start = time.monotonic()\n"
            "time.sleep(0.05)\n"
            "with open(sys.argv[2], 'a') as handle:\n"
            "    handle.write('%s %d %s %f %f\\n' % (sys.argv[1], os.getpid(), sorted(os.sched_getaffinity(0)), start,"
            " time.monotonic()))\n")


def recorder(name, out):
    return [sys.executable, "-I", "-c", RECORDER, name, out]


def entries(path):
    with open(path) as handle:
        return [line.split(" ", 2) for line in handle.read().splitlines()]


class ProcessesTest(unittest.TestCase):
    def test_old_and_new_run_as_two_processes(self):
        core = sorted(os.sched_getaffinity(0))[0]
        with tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR")) as work:
            out = os.path.join(work, "seen")
            old_seconds, new_seconds = bench.run_two(str(core), recorder("old", out), recorder("new", out))
            seen = entries(out)
        self.assertEqual([entry[0] for entry in seen], ["old", "new"])
        self.assertNotEqual(seen[0][1], seen[1][1])
        self.assertNotEqual(seen[0][1], str(os.getpid()))
        for entry in seen:
            self.assertTrue(entry[2].startswith("[%d] " % core), entry)
        old_end = float(seen[0][2].split()[-1])
        new_start = float(seen[1][2].split()[-2])
        self.assertLessEqual(old_end, new_start)
        self.assertGreater(old_seconds, 0.04)
        self.assertGreater(new_seconds, 0.04)

    def test_the_old_and_the_new_code_are_never_linked_into_one_program(self):
        with open(os.path.join(PACKAGE, "BUCK")) as handle:
            blocks = handle.read().split("\nc_")
        for block in blocks:
            old = "//tools/dump/old" in block or "//systems/club" in block or '":old' in block
            new = "//apps/club" in block or '":new' in block or "//tools/parity/new" in block
            self.assertFalse(old and new, block)
        self.assertFalse(any("//tools/parity/" in block for block in blocks))

    def test_a_failing_program_stops_the_measurement(self):
        failing = [sys.executable, "-I", "-c", "import sys; sys.exit(3)"]
        with self.assertRaises(RuntimeError):
            bench.timed("0", failing)

    def test_a_refused_call_stops_the_measurement(self):
        with tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR")) as work:
            old = os.path.join(work, "old.txt")
            new = os.path.join(work, "new.txt")
            for path in (old, new):
                with open(path, "w") as handle:
                    handle.write("case x\n1 0 \n2 1 Refused.\\n\n")
            with self.assertRaises(RuntimeError):
                bench.same_transcripts(old, new, 1)
            bench.same_transcripts(old, new, 0)
            with open(new, "w") as handle:
                handle.write("case x\n1 0 \n2 0 Done.\\n\n")
            with self.assertRaises(RuntimeError):
                bench.same_transcripts(old, new, 0)


if __name__ == "__main__":
    unittest.main()

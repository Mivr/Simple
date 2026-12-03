"""Tests of the report plan/wave5/phase3-measure.md and of report.check (port.md 4.9)."""
import unittest

from benchpath import REPORT

import report


def read_report():
    with open(REPORT, encoding="utf-8") as handle:
        return handle.read()


class ReportTest(unittest.TestCase):
    def test_the_report_has_every_row_and_every_figure(self):
        self.assertEqual(report.check(read_report()), [])

    def test_every_table_of_4_9_is_in_the_report(self):
        text = read_report()
        for title, _, rows, _ in report.TABLES:
            self.assertIn("## " + title + "\n", text)
            for row in rows:
                self.assertIn("| " + row + " |", text)

    def test_a_missing_row_is_found(self):
        text = read_report().replace("| W2 calls per second, simulated file system |", "| W2 |")
        self.assertTrue(any("rows" in problem for problem in report.check(text)))

    def test_an_empty_figure_is_found(self):
        rows = report.sections(read_report())["M2. Speed"]["rows"]
        line = "| " + " | ".join(rows[0]) + " |"
        emptied = "| " + " | ".join([rows[0][0], "", rows[0][2], rows[0][3]]) + " |"
        problems = report.check(read_report().replace(line, emptied))
        self.assertTrue(any("no figure" in problem for problem in problems))

    def test_a_cell_not_measured_needs_a_line_that_says_why(self):
        text = read_report()
        notes = [line for line in text.splitlines() if ": not measured" in line]
        self.assertTrue(notes)
        problems = report.check(text.replace(notes[0] + "\n", ""))
        self.assertTrue(any("no line says why" in problem for problem in problems))

    def test_a_ratio_is_left_out_only_where_the_old_figure_is_0(self):
        rows = report.sections(read_report())["M3. Stored bytes"]["rows"]
        row = next(cells for cells in rows if cells[1] != "0" and cells[4] != report.NOT_MEASURED)
        line = "| " + " | ".join(row) + " |"
        changed = "| " + " | ".join(row[:4] + [report.NONE]) + " |"
        problems = report.check(read_report().replace(line, changed))
        self.assertTrue(any("ratio" in problem for problem in problems))


if __name__ == "__main__":
    unittest.main()

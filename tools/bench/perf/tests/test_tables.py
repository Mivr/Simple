"""Tests of tools/bench/perf/tables.py."""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

import tables  # noqa: E402


def measure():
    kinds = {"front http.received": 300.0, "venue received call.request_1": 140.0, "venue people.update": 120.0,
             "venue call.reply": 180.0, "front http.send": 360.0, "venue people.answered": 100.0,
             "venue people.named": 40.0, "front http.closed": 104.0}
    return {"calls": 10, "bytes": sum(kinds.values()), "records": 8.0, "groups": 4.0,
            "parts": {"frame": 128, "head": 256}, "systems": {"front": 764.0, "venue": 580.0}, "kinds": kinds}


class TablesTest(unittest.TestCase):
    def test_every_record_has_one_role(self):
        self.assertEqual(tables.role_of("venue received call.request_1"), "request")
        self.assertEqual(tables.role_of("venue people.update"), "request")
        self.assertEqual(tables.role_of("front received call.reply"), "reply")
        self.assertEqual(tables.role_of("venue reservations.answered"), "answer")
        self.assertEqual(tables.role_of("front mcpserve.pending"), "connection")
        self.assertEqual(tables.role_of("venue people.named"), "facts")

    def test_the_roles_sum_to_the_bytes_of_a_call(self):
        line = tables.roles_table({"people.update": measure()})[2]
        cells = [cell.strip() for cell in line.strip("|").split("|")]
        self.assertEqual(cells[1], "1,344")
        self.assertEqual(sum(int(cell.replace(",", "")) for cell in cells[2:7]), 1344)

    def test_render_writes_the_sections_it_has(self):
        text = tables.render({"bytes": {"people.update": measure(), "reservations.book": measure(),
                                        "people.list": measure()}})
        self.assertIn("## Bytes by part", text)
        self.assertIn("## Records of people.list", text)
        self.assertNotIn("## Drive", text)

    def test_a_bad_command_line_is_refused(self):
        self.assertEqual(tables.main([]), 2)


if __name__ == "__main__":
    unittest.main()

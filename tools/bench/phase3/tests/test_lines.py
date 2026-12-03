"""Tests of lines.py: the rule of plan/wave5/inventory.md section 1 (port.md 4.9 M1)."""
import os
import tempfile
import unittest

from benchpath import ROOT

import lines


def scratch():
    return tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR"))


def put(root, relative, text):
    path = os.path.join(root, relative)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as handle:
        handle.write(text)


class LinesTest(unittest.TestCase):
    def test_reproduces_the_inventory(self):
        inventory = [("systems/club/people/people", 555, 1480), ("systems/club/people/peopletool", 541, 1179),
                     ("systems/club/reservations/resv", 1788, 2797),
                     ("systems/club/reservations/resvtool", 1444, 1949)]
        for package, code, tests in inventory:
            self.assertEqual(lines.count(ROOT, [package]), {"code": code, "glue": 0, "tests": tests}, package)
        measured = lines.measure(ROOT)
        self.assertEqual(measured["people"]["old"]["code"], 1181)
        self.assertEqual(measured["reservations"]["old"]["code"], 3232)
        self.assertEqual(measured["both"]["old"]["code"], 4413)

    def test_comments_blank_lines_and_tests_are_not_code(self):
        with scratch() as root:
            put(root, "pkg/a.c", "int one;\n\n// gone\n/* gone\n   too */\nchar *text = \"// kept\";\n")
            put(root, "pkg/tests/a_test.c", "int two;\nint three;\n")
            put(root, "pkg/README.md", "not code\n")
            self.assertEqual(lines.count(root, ["pkg"]), {"code": 2, "glue": 0, "tests": 2})

    def test_glue_is_counted_in_the_code_and_apart(self):
        with scratch() as root:
            put(root, "pkg/src/pkg_glue.c", "int glue;\n")
            put(root, "pkg/src/pkg_glue.h", "int glued(void);\n")
            put(root, "pkg/src/pkg.c", "int body;\n")
            self.assertEqual(lines.count(root, ["pkg"]), {"code": 3, "glue": 2, "tests": 0})

    def test_a_nested_tests_directory_is_tests(self):
        with scratch() as root:
            put(root, "tree/inner/tests/x.c", "int test_line;\n")
            put(root, "tree/inner/x.c", "int code_line;\n")
            self.assertEqual(lines.count(root, ["tree"]), {"code": 1, "glue": 0, "tests": 1})


if __name__ == "__main__":
    unittest.main()

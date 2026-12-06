"""Tests of tools/tagtypedefs.py: what it tags, what it leaves alone, what it refuses or only reports, --check,
and that a second run changes nothing."""

import os
import tempfile
import unittest

from fixturetree import run_main
import tagtypedefs

HEAD = "lib/rt/sample/sample.h"
SOURCE = "lib/rt/sample/src/sample.c"
OTHER = "systems/demo/other/other.h"

PLAIN = """typedef struct {
    uint32_t len;
    uint16_t kind;
} ev_head;

typedef union {
    uint32_t word;
    uint8_t bytes[4];
} ev_word;

typedef enum { EV_ONE, EV_TWO } ev_count;
"""
PLAIN_TAGGED = """typedef struct ev_head {
    uint32_t len;
    uint16_t kind;
} ev_head;

typedef union ev_word {
    uint32_t word;
    uint8_t bytes[4];
} ev_word;

typedef enum ev_count { EV_ONE, EV_TWO } ev_count;
"""
NESTED = """typedef struct {
    struct {
        uint32_t first;
    } inner;
    union {
        uint32_t whole;
        uint16_t halves[2];
    };
    struct named_part {
        uint32_t second;
    } part;
} outer_box;
"""
NESTED_TAGGED = NESTED.replace("typedef struct {", "typedef struct outer_box {", 1)
ALREADY = """typedef struct ev_view ev_view;
typedef struct kept_name {
    uint32_t len;
} kept_name;
typedef struct other_tag {
    uint32_t len;
} renamed_type;
struct ev_view {
    const ev_view *next;
};
"""
SHAPED = """typedef struct {
    uint32_t len;
} *handle_ref;

typedef struct {
    uint32_t len;
} pair_rows[2];

typedef uint8_t digest_bytes[16];

typedef struct {
    uint32_t len;
} plain_box, *plain_box_ref;
"""
QUIET = """#include <stdint.h>
// typedef struct { int hidden; } in_comment;
/* typedef struct { int hidden; } in_block; */
static const char *const words[] = {"typedef struct { int hidden; } in_string;"};
typedef struct __attribute__((packed)){
    uint32_t len;
} packed_box;
"""
QUIET_TAGGED = QUIET.replace("__attribute__((packed)){", "__attribute__((packed)) packed_box {")


class Scratch:
    """A scratch tree under $TMPDIR with files at paths relative to its root."""

    def __init__(self, directory):
        self.root = directory

    def write(self, relative, text):
        path = os.path.join(self.root, relative)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8", newline="") as handle:
            handle.write(text)

    def read(self, relative):
        with open(os.path.join(self.root, relative), encoding="utf-8", newline="") as handle:
            return handle.read()

    def run(self, *arguments):
        return run_main(tagtypedefs.main, ["--root", self.root] + list(arguments))


class TagTypedefs(unittest.TestCase):

    def setUp(self):
        self.directory = tempfile.TemporaryDirectory(prefix="t704a-")
        self.tree = Scratch(self.directory.name)

    def tearDown(self):
        self.directory.cleanup()

    def test_untagged_struct_union_and_enum_typedefs_take_their_typedef_names(self):
        self.tree.write(HEAD, PLAIN)
        code, output = self.tree.run("lib")
        self.assertEqual(code, 0, output)
        self.assertEqual(self.tree.read(HEAD), PLAIN_TAGGED)
        self.assertIn(f"tagged {HEAD}:1: struct ev_head", output)
        self.assertIn(f"tagged {HEAD}:11: enum ev_count", output)
        self.assertIn("1 files, 3 tagged, 0 refused", output)

    def test_nested_anonymous_aggregates_inside_a_typedef_are_not_tagged(self):
        self.tree.write(HEAD, NESTED)
        code, output = self.tree.run(HEAD)
        self.assertEqual(code, 0, output)
        self.assertEqual(self.tree.read(HEAD), NESTED_TAGGED)
        self.assertIn("1 tagged", output)

    def test_tagged_typedefs_and_forward_typedefs_are_left_alone(self):
        self.tree.write(HEAD, ALREADY)
        code, output = self.tree.run("lib", "--check")
        self.assertEqual(code, 0, output)
        self.assertEqual(self.tree.run("lib")[0], 0)
        self.assertEqual(self.tree.read(HEAD), ALREADY)

    def test_a_second_run_changes_nothing(self):
        self.tree.write(HEAD, PLAIN + NESTED)
        self.tree.write(SOURCE, QUIET)
        self.assertEqual(self.tree.run("lib")[0], 0)
        first = (self.tree.read(HEAD), self.tree.read(SOURCE))
        code, output = self.tree.run("lib")
        self.assertEqual(code, 0, output)
        self.assertEqual((self.tree.read(HEAD), self.tree.read(SOURCE)), first)
        self.assertIn("2 files, 0 tagged", output)

    def test_check_lists_the_untagged_typedefs_exits_one_and_changes_nothing(self):
        self.tree.write(HEAD, PLAIN)
        code, output = self.tree.run("--check", "lib")
        self.assertEqual(code, 1, output)
        self.assertEqual(self.tree.read(HEAD), PLAIN)
        self.assertIn(f"untagged {HEAD}:6: union ev_word", output)
        self.assertIn("3 untagged", output)

    def test_check_passes_once_everything_is_tagged(self):
        self.tree.write(HEAD, PLAIN)
        self.tree.run("lib")
        code, output = self.tree.run("--check", "lib")
        self.assertEqual(code, 0, output)
        self.assertIn("0 untagged", output)

    def test_a_typedef_of_only_a_pointer_or_an_array_is_reported_and_not_tagged(self):
        self.tree.write(HEAD, SHAPED)
        code, output = self.tree.run("lib")
        self.assertEqual(code, 0, output)
        self.assertIn(f"pointer-or-array {HEAD}:1: struct typedef of handle_ref only", output)
        self.assertIn(f"pointer-or-array {HEAD}:5: struct typedef of pair_rows only", output)
        self.assertIn(f"array-typedef {HEAD}:9: digest_bytes", output)
        expected = SHAPED.replace("typedef struct {\n    uint32_t len;\n} plain_box",
                                  "typedef struct plain_box {\n    uint32_t len;\n} plain_box")
        self.assertEqual(self.tree.read(HEAD), expected)
        self.assertEqual(self.tree.run("--check", "lib")[0], 1)

    def test_comments_strings_and_directives_are_not_read_and_attributes_are_kept(self):
        self.tree.write(SOURCE, QUIET)
        code, output = self.tree.run("lib")
        self.assertEqual(code, 0, output)
        self.assertEqual(self.tree.read(SOURCE), QUIET_TAGGED)
        self.assertIn("1 tagged", output)

    def test_a_name_another_type_uses_as_its_tag_is_refused_and_untouched(self):
        self.tree.write(HEAD, PLAIN)
        self.tree.write(OTHER, "struct ev_head {\n    uint64_t wide;\n};\nenum ev_word { EV_WORD };\n")
        code, output = self.tree.run("lib", "systems")
        self.assertEqual(code, 1, output)
        self.assertIn(f"refused {HEAD}:1: struct ev_head: the tag is used for another type at {OTHER}:1", output)
        self.assertIn(f"refused {HEAD}:6: union ev_word: the tag is used for another type at {OTHER}:4", output)
        self.assertIn("typedef struct {\n    uint32_t len;", self.tree.read(HEAD))
        self.assertIn("typedef enum ev_count {", self.tree.read(HEAD))

    def test_a_tag_typedefd_under_another_name_is_a_conflict(self):
        self.tree.write(HEAD, "typedef struct {\n    int32_t value;\n} kept_name;\n")
        self.tree.write(OTHER, "typedef struct kept_name {\n    int32_t value;\n} other_name;\n")
        code, output = self.tree.run("lib", "systems")
        self.assertEqual(code, 1, output)
        self.assertIn(f"refused {HEAD}:1: struct kept_name", output)

    def test_the_same_name_typedefd_in_two_files_is_tagged_in_both(self):
        self.tree.write(HEAD, "typedef struct {\n    int32_t value;\n} scene_box;\n")
        self.tree.write(OTHER, "typedef struct scene_box {\n    int64_t value;\n} scene_box;\n")
        code, output = self.tree.run("lib", "systems")
        self.assertEqual(code, 0, output)
        self.assertIn("typedef struct scene_box {", self.tree.read(HEAD))

    def test_old_code_and_tool_fixtures_are_never_read(self):
        for relative in ("gate/rt/old.h", "systems/club/root/old.h", "tools/tests/fixtures/demo/old.h"):
            self.tree.write(relative, PLAIN)
        code, output = self.tree.run("gate", "systems", "tools")
        self.assertEqual(code, 0, output)
        self.assertIn("0 files, 0 tagged", output)
        self.assertEqual(self.tree.read("systems/club/root/old.h"), PLAIN)

    def test_a_space_is_added_when_the_brace_follows_the_keyword(self):
        self.tree.write(HEAD, "typedef struct{\n    int32_t value;\n} tight_box;\n")
        self.tree.run("lib")
        self.assertEqual(self.tree.read(HEAD), "typedef struct tight_box {\n    int32_t value;\n} tight_box;\n")

    def test_an_unclosed_comment_or_a_missing_path_is_exit_two(self):
        self.tree.write(HEAD, "/* never closed\ntypedef struct { int32_t value; } lost_box;\n")
        code, output = self.tree.run("lib")
        self.assertEqual(code, 2, output)
        self.assertIn("a comment is not closed", output)
        self.assertEqual(self.tree.run("apps")[0], 2)

    def test_a_typedef_without_its_semicolon_is_exit_two(self):
        self.tree.write(HEAD, "typedef struct {\n    int32_t value;\n} lost_box\n")
        code, output = self.tree.run("lib")
        self.assertEqual(code, 2, output)
        self.assertIn("has no ';'", output)


if __name__ == "__main__":
    unittest.main()

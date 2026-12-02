"""Tests of tools/evlimits.py: every finding of plan/wave5.md section 2 fails one fixture and its twin at the limit
passes; the measures agree with gate/docs/structure.md on tricky code; whatever it cannot parse is exit 2."""

import contextlib
import json
import os
import tempfile
import unittest

from fixturetree import FIXTURES, Tree, evlock, names, run_main
import evlimits

CASES = os.path.join(FIXTURES, "limits", "cases")
SOURCE = "lib/mod/sample/src/sample_case.c"
HEADER = "lib/mod/sample/sample_case.h"
TEST = "lib/mod/sample/tests/sample_case_test.c"
SCOPES = "tools/evscopes.toml"
CHECKED = 'checked = ["lib/rt/evcat", "lib/mod", "apps"]'
EXEMPT = 'exempt = ["lib/rt/ev", "gate"]'


def case(name):
    with open(os.path.join(CASES, name), encoding="utf-8") as handle:
        return handle.read()


def allow(reason="its signature is fixed by an interface it implements", **keys):
    """An edit that appends one [[limits.allow]] entry to the scope file."""
    keys["reason"] = reason
    lines = "".join(f"{key} = {json.dumps(value)}\n" for key, value in keys.items())
    return edit(SCOPES, EXEMPT, EXEMPT + "\n\n[[limits.allow]]\n" + lines)


def place(relative, name):
    return ("write", relative, case(name))


def edit(relative, old, new):
    return ("edit", relative, old, new)


@contextlib.contextmanager
def limits_tree(edits=()):
    """The fixture tree committed as the revision `base`, then `edits` applied to its work tree."""
    with tempfile.TemporaryDirectory(prefix="t522b-") as scratch:
        built = Tree(scratch, os.path.join("limits", "tree"))
        built.commit()
        built.apply(edits)
        yield built


def check(built):
    return evlimits.run(built.root, "base")


def suite_text(lines):
    rows = [f'    {{"case_{index}", t_one_is_one}},' for index in range(lines - 2)]
    return (case("ctest_used_in_test.c").split("CTEST_SUITE")[0] + 'CTEST_SUITE("sample_case",\n' + "\n".join(rows) +
            '\n    {"last", t_one_is_one})\n')


FAILING = [
    ("function-length", [place(SOURCE, "body_21_lines.c")]),
    ("function-length", [place(TEST, "test_body_31_lines.c")]),
    ("function-length", [("write", TEST, suite_text(31))]),
    ("statement-count", [place(SOURCE, "statements_21.c")]),
    ("statement-count", [place(TEST, "test_statements_31.c")]),
    ("parameter-count", [place(SOURCE, "parameters_5.c")]),
    ("nesting-depth", [place(SOURCE, "nesting_4.c")]),
    ("cyclomatic-complexity", [place(SOURCE, "cyclomatic_11.c")]),
    ("file-length", [place(SOURCE, "file_501_lines.c")]),
    ("line-length", [place(SOURCE, "line_161.c")]),
    ("comment", [place(SOURCE, "comment_line.c")]),
    ("comment", [place(SOURCE, "comment_block.c")]),
    ("comment", [place("lib/rt/evcat/src/evcat_case.c", "comment_line.c")]),
    ("macro", [place(HEADER, "second_define.h")]),
    ("macro", [place(HEADER, "pragma_once.h")]),
    ("macro", [place(SOURCE, "function_like_macro.c")]),
    ("macro", [place(SOURCE, "conditional.c")]),
    ("macro", [place(SOURCE, "guard_in_source.c")]),
    ("macro", [place(TEST, "ctest_defined_in_test.c")]),
    ("macro", [place(SOURCE, "ctest_used_in_product.c")]),
    ("short-name", [place(SOURCE, "short_parameter.c")]),
    ("short-name", [place(SOURCE, "short_local.c")]),
    ("short-name", [place(SOURCE, "short_loop_index.c")]),
    ("short-name", [place(SOURCE, "short_field.c")]),
    ("short-name", [place(SOURCE, "short_function.c")]),
    ("short-name", [place(SOURCE, "short_type.c")]),
    ("short-name", [place(SOURCE, "short_tag.c")]),
    ("short-name", [place(SOURCE, "short_enum_constant.c")]),
    ("short-name", [place(SOURCE, "short_label.c")]),
    ("short-name", [place(SOURCE, "fixed_parameter_moved.c")]),
    ("file-without-limits-scope", [place("lib/newtier/thing/thing.c", "clean_source.c")]),
    ("file-without-limits-scope", [place("lib/rt/evx/evx.c", "clean_source.c")]),
    ("file-without-limits-scope", [place("tools/sample_case.h", "guard_header.h")]),
]
PASSING = [
    [place(SOURCE, "body_20_lines.c")],
    [place(TEST, "test_body_30_lines.c")],
    [place(TEST, "body_21_lines.c")],
    [("write", TEST, suite_text(30))],
    [place(SOURCE, "statements_20.c")],
    [place(TEST, "test_statements_30.c")],
    [place(TEST, "statements_21.c")],
    [place(SOURCE, "parameters_4.c")],
    [place(SOURCE, "nesting_3.c")],
    [place(SOURCE, "cyclomatic_10.c")],
    [place(SOURCE, "file_500_lines.c")],
    [place(SOURCE, "line_160.c")],
    [place(SOURCE, "comment_lookalikes.c")],
    [place(HEADER, "guard_header.h")],
    [place(TEST, "ctest_used_in_test.c")],
    [place(SOURCE, "three_letter_names.c")],
    [place(SOURCE, "fixed_parameter.c")],
    [place(SOURCE, "tricky_lexing.c")],
    [place(SOURCE, "else_if_chain.c")],
    [place(SOURCE, "decisions.c")],
    [place(SOURCE, "nested_switch.c")],
    [place("lib/rt/ev/src/ev_more.c", "comment_line.c")],
    [place("lib/old/legacy/legacy.c", "comment_block.c")],
    [place("apps/demo/app/demo_app.c", "clean_source.c")],
]
UNPARSABLE = [
    ("unterminated_comment.c", 4),
    ("unbalanced_brace.c", 4),
    ("old_style_definition.c", 2),
    ("statement_expression.c", 2),
    ("splice_outside_directive.c", 1),
    ("stray_character.c", 2),
]
INPUT_ERRORS = [
    [("remove", SCOPES)],
    [("write", SCOPES, "[legacy]\nroots = []\n")],
    [edit(SCOPES, "[limits]", "[limits")],
    [edit(SCOPES, EXEMPT, EXEMPT + '\nextra = ["lib"]')],
    [edit(SCOPES, EXEMPT, 'exempt = "lib/rt/ev"')],
    [edit(SCOPES, CHECKED, 'checked = []')],
    [edit(SCOPES, CHECKED, 'checked = ["lib/rt/evcat", "lib/mod", "../apps"]')],
    [edit(SCOPES, CHECKED, 'checked = ["lib/rt/evcat", "lib/mod", "apps/"]')],
    [edit(SCOPES, CHECKED, 'checked = ["lib/rt/evcat", "lib/mod", "lib/mod"]')],
    [edit(SCOPES, CHECKED, 'checked = ["lib/rt/evcat", "lib/mod", "lib/rt/ev"]')],
    [edit(SCOPES, EXEMPT, 'exempt = ["lib/rt/ev", "gate", "lib/mod"]')],
    [allow(file=SOURCE, function="sample_scale", measure="parameter-count", allowed=4)],
    [allow(file=SOURCE, function="sample_scale", measure="short-name", allowed=5)],
    [allow(file=SOURCE, function="sample_scale", measure=["parameter-count"], allowed=5)],
    [allow(file=SOURCE, function="sample_scale", measure="parameter-count", allowed=True)],
    [allow(file=SOURCE, function="sample_scale", measure="parameter-count", allowed="5")],
    [allow(file=SOURCE, function="sample_scale", measure="parameter-count", allowed=5, reason="")],
    [allow(file="../sample.c", function="sample_scale", measure="parameter-count", allowed=5)],
    [allow(file=SOURCE, function="sample scale", measure="parameter-count", allowed=5)],
    [allow(file=SOURCE, function="sample_scale", measure="parameter-count", allowed=5, extra="x")],
    [allow(file=TEST, function="t_sum", measure="statement-count", allowed=30)],
    [allow(file=SOURCE, function="sample_scale", measure="parameter-count", allowed=5),
     allow(file=SOURCE, function="sample_scale", measure="parameter-count", allowed=6)],
    [edit(SCOPES, EXEMPT, EXEMPT + '\nallow = 1')],
    [("remove", "gate/ctest/ctest.h")],
    [("write", "gate/ctest/ctest.h", "#ifndef CTEST_H\n#define CTEST_H\n#endif\n")],
    [("write", SOURCE, "int sample_\u00e9t\u00e9(void);\n")],
]


def measured(name, macros=None):
    lexed = evlimits.Lexer(case(name), name).run()
    return {function.name: function for function in evlimits.Parser(lexed.tokens, name, macros or {}).unit().functions}


class Findings(unittest.TestCase):

    def test_each_failing_fixture_fails_with_exactly_its_finding(self):
        for position, (finding, edits) in enumerate(FAILING):
            with self.subTest(case=position, finding=finding), limits_tree(edits) as built:
                findings, _ = check(built)
                self.assertEqual(names(findings), {finding}, findings)
                self.assertEqual(run_main(evlimits.main, ["--root", built.root, "base"])[0], evlock.EXIT_FINDINGS)

    def test_each_twin_at_the_limit_passes(self):
        for position, edits in enumerate(PASSING):
            with self.subTest(case=position), limits_tree(edits) as built:
                self.assertEqual(check(built)[0], [])

    def test_the_sample_tree_passes_and_says_what_it_checked(self):
        with limits_tree() as built:
            code, output = run_main(evlimits.main, ["--root", built.root, "base"])
            self.assertEqual(code, evlock.EXIT_CLEAN, output)
            self.assertIn("evlimits: 5 files under checked paths (1 in tests/) with 4 function definitions checked; "
                          "3 files under exempt paths and 1 unscoped files of base base not checked; 0 of 0 allow entries in "
                          "use; 0 findings",
                          output)

    def test_a_finding_names_the_function_its_measure_value_and_limit(self):
        with limits_tree([place(SOURCE, "body_21_lines.c")]) as built:
            code, output = run_main(evlimits.main, ["--root", built.root, "base"])
            self.assertEqual(code, evlock.EXIT_FINDINGS, output)
            self.assertIn(f"function-length {SOURCE}:1: sample_sum: body lines 21, limit 20", output)

    def test_a_test_file_has_its_own_limits_and_only_those(self):
        with limits_tree([place(TEST, "test_statements_31.c")]) as built:
            self.assertEqual([finding.detail for finding in check(built)[0]],
                             ["t_sum_counts_up: statements 31, limit 30"])

    def test_a_long_suite_is_a_long_main(self):
        with limits_tree([("write", TEST, suite_text(31))]) as built:
            self.assertEqual([finding.detail for finding in check(built)[0]], ["main: body lines 31, limit 30"])

    def test_a_parameter_name_is_fixed_only_in_its_place_in_another_modules_header(self):
        with limits_tree([place(SOURCE, "fixed_parameter_moved.c")]) as built:
            self.assertEqual(sorted(finding.detail for finding in check(built)[0]),
                             ["parameter 'id' of ev_apply", "parameter 'ok' of ev_apply"])

    def test_every_short_name_role_is_named(self):
        roles = {"short_parameter.c": "parameter 'by' of sample_scale", "short_local.c": "local 'ab'",
                 "short_field.c": "field 'xy'", "short_function.c": "function 'fn'", "short_type.c": "type 'st'",
                 "short_tag.c": "tag 'pt'", "short_enum_constant.c": "enum constant 'ON'", "short_label.c": "label 'ok'"}
        for name, detail in roles.items():
            with self.subTest(case=name), limits_tree([place(SOURCE, name)]) as built:
                self.assertEqual([finding.detail for finding in check(built)[0]], [detail])

    def test_every_preprocessor_line_but_include_and_the_guard_is_a_macro(self):
        with limits_tree([place(SOURCE, "guard_in_source.c")]) as built:
            self.assertEqual([finding.where for finding in check(built)[0]],
                             [f"{SOURCE}:1", f"{SOURCE}:2", f"{SOURCE}:8"])
        with limits_tree([place(HEADER, "second_define.h")]) as built:
            self.assertEqual([(finding.where, finding.detail) for finding in check(built)[0]],
                             [(f"{HEADER}:6", "#define of the macro SAMPLE_CASE_WIDTH, which is not the include guard")])

    def test_a_prefix_matches_whole_path_parts(self):
        self.assertTrue(evlimits.under("lib/rt/ev/src/ev.c", "lib/rt/ev"))
        self.assertTrue(evlimits.under("lib/rt/ev", "lib/rt/ev"))
        self.assertFalse(evlimits.under("lib/rt/evcat/src/evcat.c", "lib/rt/ev"))
        self.assertFalse(evlimits.under("lib/rt/evx.c", "lib/rt/ev"))
        scope = evlimits.Scope(["lib/rt/evcat"], ["lib/rt/ev"], [])
        self.assertEqual(evlimits.place_of("lib/rt/evcat/evcat.h", scope), "checked")
        self.assertEqual(evlimits.place_of("lib/rt/ev/ev.h", scope), "exempt")
        self.assertIsNone(evlimits.place_of("lib/rt/evx/evx.h", scope))

    def test_the_longer_of_a_checked_and_an_exempt_prefix_decides(self):
        scope = evlimits.Scope(["lib/fmt/keyset", "lib/rt", "lib/old/x/y"], ["lib/fmt", "lib/rt/ev", "lib/old"], [])
        self.assertEqual(evlimits.place_of("lib/fmt/keyset/src/keyset.c", scope), "checked")
        self.assertEqual(evlimits.place_of("lib/fmt/jw/jw.h", scope), "exempt")
        self.assertEqual(evlimits.place_of("lib/rt/evcat/evcat.h", scope), "checked")
        self.assertEqual(evlimits.place_of("lib/rt/ev/src/ev.c", scope), "exempt")
        self.assertEqual(evlimits.place_of("lib/old/x/y/z.c", scope), "checked")
        self.assertEqual(evlimits.place_of("lib/old/x/z.c", scope), "exempt")
        inner_checked = edit(SCOPES, CHECKED, 'checked = ["lib/rt/evcat", "lib/mod", "apps", "lib/rt/ev/src"]')
        with limits_tree([inner_checked]) as built:
            self.assertEqual([(finding.name, finding.where) for finding in check(built)[0]],
                             [("comment", "lib/rt/ev/src/ev.c:3"), ("short-name", "lib/rt/ev/src/ev.c:4"),
                              ("short-name", "lib/rt/ev/src/ev.c:4")])
        inner_exempt = edit(SCOPES, EXEMPT, 'exempt = ["lib/rt/ev", "gate", "lib/mod/sample/src"]')
        with limits_tree([inner_exempt, place("lib/mod/sample/src/sample_more.c", "comment_line.c")]) as built:
            self.assertEqual(check(built)[0], [])


class Allowed(unittest.TestCase):

    def run_case(self, edits):
        with limits_tree(edits) as built:
            code, output = run_main(evlimits.main, ["--root", built.root, "base"])
            return code, output, check(built)[0]

    def test_an_allowed_value_holds_and_the_count_in_use_is_printed(self):
        code, output, findings = self.run_case([place(SOURCE, "parameters_5.c"),
                                                allow(file=SOURCE, function="sample_mix", measure="parameter-count",
                                                      allowed=5)])
        self.assertEqual((code, findings), (evlock.EXIT_CLEAN, []), output)
        self.assertIn("1 of 1 allow entries in use; 0 findings", output)

    def test_a_value_above_the_allowed_one_is_a_finding_naming_it(self):
        code, output, findings = self.run_case([place(SOURCE, "parameters_5.c"),
                                                allow(file=SOURCE, function="sample_mix", measure="statement-count",
                                                      allowed=25)])
        self.assertEqual([finding.name for finding in findings], ["parameter-count", "allow-stale"], output)
        code, output, findings = self.run_case([place(TEST, "test_statements_31.c"),
                                                allow(file=TEST, function="t_sum_counts_up",
                                                      measure="statement-count", allowed=31)])
        self.assertEqual(findings, [], output)
        longer = case("test_statements_31.c").replace("total += 1;", "total += 1; total += 0;", 1)
        with limits_tree([("write", TEST, longer),
                          allow(file=TEST, function="t_sum_counts_up", measure="statement-count", allowed=31)]) as built:
            self.assertEqual([finding.detail for finding in check(built)[0]],
                             ["t_sum_counts_up: statements 32, limit 31"])

    def test_an_entry_nothing_needs_is_stale(self):
        stale = [[allow(file=SOURCE, function="sample_mix", measure="parameter-count", allowed=5)],
                 [place(SOURCE, "parameters_4.c"),
                  allow(file=SOURCE, function="sample_mix", measure="parameter-count", allowed=5)],
                 [place(SOURCE, "parameters_5.c"),
                  allow(file=SOURCE, function="sample_other", measure="parameter-count", allowed=5)],
                 [place("lib/rt/ev/src/ev_more.c", "parameters_5.c"),
                  allow(file="lib/rt/ev/src/ev_more.c", function="sample_mix", measure="parameter-count", allowed=5)]]
        for position, edits in enumerate(stale):
            with self.subTest(case=position):
                code, output, findings = self.run_case(edits)
                self.assertEqual(code, evlock.EXIT_FINDINGS, output)
                self.assertIn("allow-stale", {finding.name for finding in findings})
                self.assertIn("0 of 1 allow entries in use", output)


class Measures(unittest.TestCase):

    def test_braces_and_slashes_inside_literals_and_a_continued_include_do_not_fool_the_lexer(self):
        lexed = evlimits.Lexer(case("tricky_lexing.c"), "tricky_lexing.c").run()
        self.assertEqual(lexed.comments, [])
        self.assertEqual([(directive.line, directive.name) for directive in lexed.directives], [(1, "include")])
        functions = measured("tricky_lexing.c")
        self.assertEqual(functions["sample_brace"], evlimits.Function("sample_brace", 6, 1, 6, 3, 1, 3))
        self.assertEqual(functions["sample_after"], evlimits.Function("sample_after", 13, 0, 3, 1, 0, 1))

    def test_an_else_if_chain_stays_flat(self):
        self.assertEqual(measured("else_if_chain.c")["sample_bucket"],
                         evlimits.Function("sample_bucket", 1, 1, 11, 7, 1, 4))

    def test_and_or_and_conditional_operators_are_decisions(self):
        self.assertEqual(measured("decisions.c")["sample_decide"],
                         evlimits.Function("sample_decide", 1, 2, 5, 3, 0, 5))

    def test_a_case_in_a_nested_switch_counts_once_at_its_own_depth(self):
        self.assertEqual(measured("nested_switch.c")["sample_route"],
                         evlimits.Function("sample_route", 1, 2, 15, 11, 2, 4))

    def test_a_bare_block_is_one_level_deeper(self):
        self.assertEqual(measured("nesting_4.c")["sample_depth"].nesting, 4)
        self.assertEqual(measured("nesting_3.c")["sample_depth"].nesting, 3)

    def test_a_ctest_macro_adds_what_its_expansion_adds(self):
        with limits_tree() as built:
            macros = evlimits.ctest_macros(built.root)
        self.assertEqual(sorted(macros), ["CHECK", "CHECK_EQ_U64", "CTEST_SUITE"])
        functions = measured("ctest_used_in_test.c", macros)
        self.assertEqual(functions["t_one_is_one"].cyclomatic, 2)
        self.assertEqual(functions["main"], evlimits.Function("main", 8, 2, 5, 2, 0, 1))

    def test_a_variadic_function_counts_its_dots_as_a_parameter(self):
        lexed = evlimits.Lexer("int sample_print(const char *format, ...) {\n    return 0;\n}\n", "x.c").run()
        self.assertEqual(evlimits.Parser(lexed.tokens, "x.c", {}).unit().functions[0].params, 2)


class FailsClosed(unittest.TestCase):

    def test_a_file_it_cannot_parse_is_an_error_naming_file_and_line(self):
        for name, line in UNPARSABLE:
            with self.subTest(case=name), limits_tree([place(SOURCE, name)]) as built:
                code, output = run_main(evlimits.main, ["--root", built.root, "base"])
                self.assertEqual(code, evlock.EXIT_ERROR, output)
                self.assertIn(f"evlimits: error: {SOURCE}:{line}: cannot parse", output)

    def test_inputs_it_cannot_read_or_understand_are_errors(self):
        for position, edits in enumerate(INPUT_ERRORS):
            with self.subTest(case=position), limits_tree(edits) as built:
                code, output = run_main(evlimits.main, ["--root", built.root, "base"])
                self.assertEqual(code, evlock.EXIT_ERROR, output)
                self.assertIn("evlimits: error:", output)

    def test_a_bad_base_revision_or_a_tree_outside_git_is_an_error(self):
        with limits_tree() as built:
            self.assertEqual(run_main(evlimits.main, ["--root", built.root, "no-such-revision"])[0], evlock.EXIT_ERROR)
        with tempfile.TemporaryDirectory(prefix="t522b-") as scratch:
            built = Tree(scratch, os.path.join("limits", "tree"))
            self.assertEqual(run_main(evlimits.main, ["--root", built.root, "base"])[0], evlock.EXIT_ERROR)

    def test_a_missing_base_revision_is_a_usage_error(self):
        with open(os.devnull, "w", encoding="utf-8") as sink, contextlib.redirect_stderr(sink):
            with self.assertRaises(SystemExit) as raised:
                evlimits.main(["--root", "."])
        self.assertEqual(raised.exception.code, 2)


if __name__ == "__main__":
    unittest.main()

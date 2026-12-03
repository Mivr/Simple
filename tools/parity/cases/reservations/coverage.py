#!/usr/bin/env python3
"""Coverage of the old resvtool tests by the new tests, by name and by string (plan/wave5/port.md 6.2, D24).

usage: coverage.py <repository root>

Every case of the CTEST_SUITEs of systems/club/reservations/resvtool/tests must have a case of the same name in the tests of
systems/venue/reservations/{reservations_ask,reservations_view,resv_change,resv}, and every expected string of the old case must
occur in the new case of that name. An expected string is a C string literal of a statement of the old case that checks or expects (CHECK, has, rvtfx_expect, strstr),
or of a file-scope constant such a statement names, outside negated calls and setup calls (rvtfx_call, rvtfx_args_*, rvtfx_named_draft), that is at least 8 bytes long and is not a tool or argument name or a JSON argument. A string is found when it occurs, after C unescaping, in the literals of the new case and of the file-scope
constants its statements name, joined in order (so a text the new test builds from pieces is found), or in another new case of the same name. The case the port left without a
counterpart (decisions.md notes of T604d) is in EXEMPT with its reason; the four table cases of the old tool became the golden-row tests
of the catalog (T601c) and are in MAPPED with the new name, which must exist. Exit 0 when nothing is missing."""
import glob
import os
import re
import sys

OLD_TESTS = "systems/club/reservations/resvtool/tests"
NEW_TESTS = [
    "systems/venue/reservations/reservations_ask/tests",
    "systems/venue/reservations/reservations_view/tests",
    "systems/venue/reservations/resv_change/tests",
    "systems/venue/reservations/resv/tests",
    "systems/venue/reservations/catalog/tests",
]
MINIMUM = 8
EXEMPT = {
    "a_lost_text_part_stops_the_change_and_the_tick_fails_it": "texts arrive whole in the request (D10, decisions.md notes of T604d)",
}
MAPPED = {
    "the_toolset_names_six_tools_in_a_fixed_order": "the_table_holds_six_tools_in_the_old_order",
    "descriptions_and_schemas_are_clean_text_and_valid_json": "tool_rows_equal_golden",
    "limits_in_the_texts_come_from_the_constants": "tool_rows_equal_golden",
    "the_mcp_layer_lists_the_tools_with_their_annotations": "annotations_keep_the_read_only_and_destructive_marks",
}

LITERAL = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
SUITE_ENTRY = re.compile(r'\{\s*"([a-z0-9_]+)"\s*,\s*(t_[a-z0-9_]+)\s*\}')
FUNCTION = re.compile(r"static\s+void\s+(t_[a-z0-9_]+)\s*\(ctest_t\s*\*\s*test\)\s*\{")
CONSTANT = re.compile(r"static\s+const\s+char\s+(\w+)\s*\[\]\s*=\s*((?:\s*\"(?:[^\"\\\n]|\\.)*\")+)\s*;")
ESCAPES = {"n": "\n", "t": "\t", "r": "\r", "\\": "\\", '"': '"', "'": "'", "0": "\0", "a": "\a", "b": "\b", "f": "\f", "v": "\v"}


def unescape(raw):
    out = bytearray()
    index = 0
    data = raw.encode("utf-8")
    text = data.decode("utf-8")
    while index < len(text):
        char = text[index]
        if char != "\\":
            out += char.encode("utf-8")
            index += 1
        elif text[index + 1] == "x":
            end = index + 2
            while end < len(text) and text[end] in "0123456789abcdefABCDEF":
                end += 1
            out.append(int(text[index + 2:end], 16) & 255)
            index = end
        elif text[index + 1] in "01234567":
            end = index + 1
            while end < len(text) and end < index + 4 and text[end] in "01234567":
                end += 1
            out.append(int(text[index + 1:end], 8) & 255)
            index = end
        else:
            out += ESCAPES.get(text[index + 1], text[index + 1]).encode("utf-8")
            index += 2
    return bytes(out)


def strings_of(text):
    return [unescape(raw) for raw in LITERAL.findall(text)]


def body_of(text, start):
    depth = 0
    index = start
    while index < len(text):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[start:index + 1]
        elif text[index] == '"':
            index = LITERAL.match(text, index).end() - 1
        index += 1
    return text[start:]


def constants_of(text):
    return {name: [unescape(raw) for raw in LITERAL.findall(value)] for name, value in CONSTANT.findall(text)}


EXPECTING = re.compile(r"CHECK|\bhas\(|rvtfx_expect|strstr|starts\(")
IGNORED = re.compile(r"(?:!\s*\w+|\brvtfx_named_draft|\brvtfx_call|\brvtfx_args_\w+|\brvtfx_repeat)\s*\(")


def call_arguments(body, start):
    depth = 0
    index = start
    while index < len(body):
        if body[index] == "(":
            depth += 1
        elif body[index] == ")":
            depth -= 1
            if depth == 0:
                return body[start:index + 1]
        elif body[index] == '"':
            index = LITERAL.match(body, index).end() - 1
        index += 1
    return body[start:]


def without_ignored(text):
    while True:
        match = IGNORED.search(text)
        if match is None:
            return text
        end = match.end() - 1 + len(call_arguments(text, match.end() - 1))
        text = text[:match.start()] + text[end:]


def statements_of(body):
    parts, current, index = [], 0, 0
    while index < len(body):
        if body[index] == '"':
            index = LITERAL.match(body, index).end() - 1
        elif body[index] == ";":
            parts.append(body[current:index])
            current = index + 1
        index += 1
    return parts


def expected_of(body, constants):
    literals = []
    for statement in statements_of(body):
        if not EXPECTING.search(statement) or re.search(r"==\s*NULL", statement):
            continue
        statement = without_ignored(statement)
        literals += strings_of(statement)
        for constant, values in constants.items():
            if re.search(r"\b%s\b" % re.escape(constant), statement):
                literals += values
    return literals


def cases_of(path):
    with open(path, encoding="utf-8") as stream:
        text = stream.read()
    constants = constants_of(text)
    functions = {}
    for match in FUNCTION.finditer(text):
        functions[match.group(1)] = body_of(text, match.end() - 1)
    found = {}
    for name, function in SUITE_ENTRY.findall(text):
        body = functions.get(function, "")
        found.setdefault(name, []).append(expected_of(body, constants))
    return found


def collect(directories, root):
    found = {}
    for directory in directories:
        for path in sorted(glob.glob(os.path.join(root, directory, "*_test.c"))):
            for name, bodies in cases_of(path).items():
                found.setdefault(name, []).extend(bodies)
    return found


def is_text(value):
    return re.fullmatch(rb"[a-z0-9_]+", value) is None and value[:1] not in (b"{", b'"')


def module_settled(name, old, new, everywhere):
    if name in EXEMPT:
        return True
    if name in MAPPED:
        return MAPPED[name] in new
    if name not in new:
        return False
    haystack = b"".join(value for body in new[name] for value in body)
    return all(value in haystack for body in old[name] for value in body if len(value) >= MINIMUM and is_text(value))


def claims_of(path):
    claims = {}
    with open(path, encoding="utf-8") as stream:
        for line in stream.read().split("\n"):
            if line.strip():
                word, kind = line.split()
                claims[word.split("/")[1]] = kind
    return claims


def markers_of(directory):
    found = {}
    for path in sorted(glob.glob(os.path.join(directory, "cases", "*", "*.case"))):
        with open(path, encoding="utf-8") as stream:
            for line in stream.read().split("\n"):
                match = re.match(r"# resvtool_\w+/(\w+)(?: (.*))?$", line)
                if match:
                    found[match.group(1)] = match.group(2) or ""
    return found


def main():
    root = sys.argv[1]
    here = os.path.dirname(os.path.abspath(__file__))
    old = collect([OLD_TESTS], root)
    new = collect(NEW_TESTS, root)
    claims = claims_of(os.path.join(here, "data", "resvtool_names.txt"))
    markers = markers_of(here)
    everywhere = None
    problems, counts = [], {"module": 0, "case": 0, "unreachable": 0}
    for name in sorted(old):
        settled_by_module = module_settled(name, old, new, everywhere)
        claim = claims.get(name)
        if claim is None:
            problems.append("%s: not in data/resvtool_names.txt" % name)
        elif claim == "module" and not settled_by_module:
            problems.append("%s: claimed by a module test, which does not hold all its strings" % name)
        elif claim == "case" and name not in markers:
            problems.append("%s: claimed by a case block, which does not exist" % name)
        elif claim == "unreachable" and not markers.get(name, "").startswith("unreachable"):
            problems.append("%s: claimed unreachable, with no note" % name)
        elif claim in counts:
            counts[claim] += 1
        print("%-12s %s" % (claim, name))
    for problem in problems:
        print("problem: " + problem)
    print("coverage: %d old cases: %d settled by a module test, %d by a case block, %d unreachable; %d problems"
          % (len(old), counts["module"], counts["case"], counts["unreachable"], len(problems)))
    return 1 if problems else 0


sys.exit(main())

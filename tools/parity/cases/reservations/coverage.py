#!/usr/bin/env python3
"""Coverage of the old resvtool tests by the new tests, by name and by string (plan/wave5/port.md 6.2, D24).

usage: coverage.py <repository root>

Every case of the CTEST_SUITEs of systems/club/reservations/resvtool/tests must have a case of the same name in the tests of
systems/venue/reservations/{reservations_ask,reservations_view,resv_change,resv}, and every expected string of the old case must
occur in the new case of that name. An expected string is a C string literal of a statement of the old case that checks or expects (CHECK, has, rvtfx_expect, strstr),
or of a file-scope constant such a statement names, that is at least 8 bytes long and is not a tool or argument name or a JSON argument. A string is found when it occurs, after C unescaping, in the literals of the new case and of the file-scope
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


def expected_of(body, constants):
    literals = []
    for statement in body.split(";"):
        if not EXPECTING.search(statement):
            continue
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


def main():
    root = sys.argv[1]
    old = collect([OLD_TESTS], root)
    new = collect(NEW_TESTS, root)
    missing, short, checked, strings = [], [], 0, 0
    for name, bodies in sorted(old.items()):
        checked += 1
        if name in EXEMPT:
            continue
        if name in MAPPED:
            if MAPPED[name] not in new:
                missing.append(name)
            continue
        if name not in new:
            missing.append(name)
            continue
        haystack = b"".join(value for body in new[name] for value in body)
        for body in bodies:
            for value in body:
                if len(value) < MINIMUM or not is_text(value):
                    continue
                strings += 1
                if value not in haystack:
                    short.append((name, value))
    for name in missing:
        print("missing name: %s" % name)
    everywhere = b"".join(value for bodies in new.values() for body in bodies for value in body)
    for name, value in short:
        where = "in another new case" if value in everywhere else "in no new case"
        print("missing string in %s (%s): %r" % (name, where, value.decode("utf-8", "replace")[:100]))
    print("coverage: %d old cases, %d strings, %d names missing, %d strings missing" % (checked, strings, len(missing), len(short)))
    return 1 if missing or short else 0


sys.exit(main())

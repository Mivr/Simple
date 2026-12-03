#!/usr/bin/env python3
"""Code lines of plan/wave5/port.md 4.9 M1, by the rule of plan/wave5/inventory.md section 1.

A code line is a non-blank line of a .c or .h file outside tests/ after comments are removed (string and character
literals are kept as their quotes); test lines are the same count over the files under tests/. Glue files
(src/*_glue.c, src/*_glue.h) are counted in the code lines and again apart.

usage: lines.py <repository root>    prints the M1 sets as JSON
"""
import json
import os
import re
import sys

OLD_PEOPLE = ["systems/club/people/people", "systems/club/people/peopletool", "systems/club/root/app/src/caller.c"]
OLD_PEOPLE_TESTS = ["systems/club/root/app/tests/app_caller_test.c"]
OLD_RESERVATIONS = ["systems/club/reservations/resv", "systems/club/reservations/resvtool"]
NEW_PEOPLE = ["systems/venue/people/catalog", "systems/venue/people/people", "systems/venue/people/people_ask",
              "systems/venue/people/people_view", "systems/venue/shared/venue_people"]
NEW_RESERVATIONS = ["systems/venue/reservations/catalog", "systems/venue/reservations/resv",
                    "systems/venue/reservations/resv_change", "systems/venue/reservations/reservations_ask",
                    "systems/venue/reservations/reservations_view"]
ALSO = ["systems/venue/calendar/catalog", "systems/venue/shared/venue_calendar", "systems/venue/foreign",
        "systems/venue/system", "systems/front", "apps/club"]
GLUE = re.compile(r"(^|/)src/[^/]*_glue\.[ch]$")


def blank(text):
    """Comments and the insides of string and character literals become spaces; newlines and length are kept."""
    out = []
    index = 0
    size = len(text)
    while index < size:
        char = text[index]
        if char == "/" and index + 1 < size and text[index + 1] == "/":
            end = text.find("\n", index)
            end = size if end < 0 else end
            out.append(" " * (end - index))
            index = end
        elif char == "/" and index + 1 < size and text[index + 1] == "*":
            end = text.find("*/", index + 2)
            end = size if end < 0 else end + 2
            out.append(re.sub(r"[^\n]", " ", text[index:end]))
            index = end
        elif char in "\"'":
            end = literal_end(text, index)
            out.append(char + " " * max(end - index - 2, 0) + (char if end - index >= 2 else ""))
            index = end
        else:
            out.append(char)
            index += 1
    return "".join(out)


def literal_end(text, start):
    quote = text[start]
    index = start + 1
    while index < len(text) and text[index] != quote:
        if text[index] == "\\":
            index += 1
        if index < len(text) and text[index] == "\n":
            break
        index += 1
    return min(index + 1, len(text))


def code_lines(path):
    with open(path, encoding="utf-8", errors="replace") as handle:
        text = blank(handle.read())
    return sum(1 for line in text.split("\n") if line.strip())


def files_of(root, relative, tests):
    """The .c and .h files of a package (tests=False: outside tests/, True: under tests/), or the file itself."""
    whole = os.path.join(root, relative)
    if os.path.isfile(whole):
        return [] if tests else [relative]
    found = []
    for directory, _, names in os.walk(whole):
        inside = os.path.relpath(directory, whole)
        if ("tests" in inside.split(os.sep)) != tests:
            continue
        for name in names:
            if name.endswith(".c") or name.endswith(".h"):
                found.append(os.path.relpath(os.path.join(directory, name), root))
    return sorted(found)


def count(root, packages, extra_tests=()):
    code = sum(code_lines(os.path.join(root, path)) for package in packages for path in files_of(root, package, False))
    glue = sum(code_lines(os.path.join(root, path)) for package in packages for path in files_of(root, package, False)
               if GLUE.search(path))
    tests = sum(code_lines(os.path.join(root, path)) for package in packages for path in files_of(root, package, True))
    tests += sum(code_lines(os.path.join(root, path)) for path in extra_tests)
    return {"code": code, "glue": glue, "tests": tests}


def measure(root):
    old_people = count(root, OLD_PEOPLE, OLD_PEOPLE_TESTS)
    old_reservations = count(root, OLD_RESERVATIONS)
    people = count(root, NEW_PEOPLE)
    reservations = count(root, NEW_RESERVATIONS)
    both = {key: people[key] + reservations[key] for key in people}
    old_both = {key: old_people[key] + old_reservations[key] for key in old_people}
    return {"people": {"old": old_people, "new": people}, "reservations": {"old": old_reservations, "new": reservations},
            "both": {"old": old_both, "new": both}, "also": {"new": count(root, ALSO)}}


def main(arguments):
    if len(arguments) != 2 or not os.path.isdir(arguments[1]):
        sys.stderr.write("usage: lines.py <repository root>\n")
        return 2
    json.dump(measure(arguments[1]), sys.stdout, indent=1, sort_keys=True)
    sys.stdout.write("\n")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

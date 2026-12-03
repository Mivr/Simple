#!/usr/bin/env python3
"""Phase 3 comparison of tools/list and initialize (plan/wave5/port.md 6.1, last bullet; 6.4).

usage: listcheck.py <old transcript> <new transcript>

Every step of the two transcripts must be a reply of the same kind. An initialize reply must be equal byte for byte. In a
tools/list reply, the tools that the new side lists (the entries of the subsystems present) must equal the old side's
entries of the same names: in the same order, and each entry equal after sorting its keys. Exit 0 when all hold."""
import json
import re
import sys

ESCAPES = {"\\": "\\", "n": "\n", "r": "\r", "t": "\t"}


def unescape(text):
    out = []
    index = 0
    while index < len(text):
        char = text[index]
        if char != "\\":
            out.append(char)
            index += 1
        elif text[index + 1] == "x":
            out.append(chr(int(text[index + 2:index + 4], 16)))
            index += 4
        else:
            out.append(ESCAPES[text[index + 1]])
            index += 2
    return "".join(out)


def steps(path):
    with open(path, encoding="utf-8", errors="surrogateescape") as stream:
        lines = stream.read().split("\n")[1:]
    found = {}
    for line in lines:
        match = re.match(r"^(\d+) ([01]) (.*)$", line)
        if match:
            found[int(match.group(1))] = (match.group(2), unescape(match.group(3)))
    return found


def tools_of(text):
    return json.loads(text)["result"]["tools"]


def compare_lists(number, old_text, new_text):
    problems = []
    old_tools = {tool["name"]: tool for tool in tools_of(old_text)}
    new_tools = tools_of(new_text)
    old_order = [tool["name"] for tool in tools_of(old_text) if tool["name"] in {new["name"] for new in new_tools}]
    if old_order != [tool["name"] for tool in new_tools]:
        problems.append("step %d: the present tools are in another order" % number)
    for tool in new_tools:
        old = old_tools.get(tool["name"])
        if old is None or json.dumps(old, sort_keys=True) != json.dumps(tool, sort_keys=True):
            problems.append("step %d: the entry of %s differs" % (number, tool["name"]))
    return problems


def main():
    old, new = steps(sys.argv[1]), steps(sys.argv[2])
    problems = []
    if sorted(old) != sorted(new):
        problems.append("the steps differ")
    for number in sorted(set(old) & set(new)):
        old_flag, old_text = old[number]
        new_flag, new_text = new[number]
        if old_flag != new_flag:
            problems.append("step %d: another flag" % number)
        elif old_text == new_text:
            continue
        elif '"tools":[' in old_text and '"tools":[' in new_text:
            problems += compare_lists(number, old_text, new_text)
        else:
            problems.append("step %d: the replies differ" % number)
    for problem in problems:
        print(problem)
    print("listcheck: %d steps, %d problems" % (len(old), len(problems)))
    return 1 if problems else 0


sys.exit(main())

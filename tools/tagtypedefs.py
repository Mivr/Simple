#!/usr/bin/env python3
"""Tags every untagged struct and union typedef with its own typedef name (T704a).

`typedef struct {...} ev_head;` becomes `typedef struct ev_head {...} ev_head;`. The gate types a call through a
function pointer by the canonical type of the pointer, and an untagged aggregate in a signature makes that type
unknown, which matches every function (plan/wave5/gate-debt.md). A tag changes no layout and no name a program uses.
Enum typedefs are left alone: an enum tag changed none of the gate's indirect-call findings, but it changes how the
gate spells the enum in other findings (`x` becomes `enum x`), which re-keys their debt (T704a, measured at f297bcbb).

The tool is mechanical and idempotent: a typedef that already has a tag is left alone, so it can be re-run after
every merge. Only the typedef'd aggregate gets a tag; an anonymous struct or union nested inside it does not. It
refuses, and does not touch, a typedef whose name the tree already uses as a tag of another type (a tag that no
typedef of the same name carries, or a tag of another kind). It reports without changing them the aggregate
typedefs that declare only a pointer or an array, and every array typedef (`typedef uint8_t digest[32];`), which no
tag can make readable.

Paths are files or directories relative to --root; directories are walked for `.c` and `.h` files. The tags of
every file walked decide a refusal. `gate/`, `systems/club/` and `tools/tests/fixtures/` are never read.

Exit 0: nothing refused (with --check: no untagged aggregate typedef left).
Exit 1: refusals (with --check: the untagged aggregate typedefs, one line each).
Exit 2: a file the tool cannot read or lex, or bad usage. It never passes.
"""

import argparse
import collections
import os
import re
import sys

EXIT_CLEAN, EXIT_FINDINGS, EXIT_ERROR = 0, 1, 2
EXCLUDED = ("gate", "systems/club", "tools/tests/fixtures")
SKIPPED_DIRECTORIES = frozenset(("buck-out", ".git"))
SUFFIXES = (".c", ".h")
AGGREGATES = frozenset(("struct", "union", "enum"))
TAGGED = frozenset(("struct", "union"))
QUALIFIERS = frozenset(("const", "volatile", "_Atomic", "extern", "static"))
GROUPS = frozenset(("__attribute__", "_Alignas", "alignas"))
LINE_LIMIT = 160

TOKENS = re.compile(r"""
    (?P<directive>^[ \t]*\#(?:\\\n|[^\n])*)
  | (?P<space>[ \t\r\f\v]+|\n)
  | (?P<comment>//(?:\\\n|[^\n])*|/\*.*?\*/)
  | (?P<open_comment>/\*)
  | (?P<string>"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*')
  | (?P<word>[A-Za-z_][A-Za-z0-9_]*)
  | (?P<number>\.?[0-9](?:[eEpP][+-]|[A-Za-z0-9_.])*)
  | (?P<mark>.)
""", re.VERBOSE | re.DOTALL | re.MULTILINE)
SILENT = frozenset(("directive", "space", "comment"))

Token = collections.namedtuple("Token", "kind text start line")
Typedef = collections.namedtuple("Typedef", "path line kind tag names shaped brace")
Tag = collections.namedtuple("Tag", "name kind path line")
Source = collections.namedtuple("Source", "path text typedefs arrays tags")
Plan = collections.namedtuple("Plan", "tagged refused shaped arrays long_lines")


class InputError(Exception):
    """A file the tool cannot read or lex; the tool fails closed with exit 2."""


def lex(path, text):
    tokens, position, line = [], 0, 1
    while position < len(text):
        match = TOKENS.match(text, position)
        kind = match.lastgroup
        if kind == "open_comment":
            raise InputError(f"{path}:{line}: a comment is not closed")
        if kind not in SILENT:
            tokens.append(Token(kind, match.group(), position, line))
        line += match.group().count("\n")
        position = match.end()
    return tokens


def skip_groups(tokens, index):
    """The index of the first token at or after `index` that is not an attribute or alignment group."""
    while index < len(tokens) and tokens[index].text in GROUPS:
        index = closing(tokens, index + 1, "(", ")") + 1
    return index


def closing(tokens, index, opener, closer):
    """The index of the token that closes the `opener` at `index`."""
    if index >= len(tokens) or tokens[index].text != opener:
        raise InputError(f"expected '{opener}' at token {index}")
    depth = 0
    for position in range(index, len(tokens)):
        depth += {opener: 1, closer: -1}.get(tokens[position].text, 0)
        if depth == 0:
            return position
    raise InputError(f"'{opener}' at line {tokens[index].line} is not closed")


def declarators(tokens, index):
    """The declarators from `index` to the `;` of the declaration, split at the top-level commas."""
    parts, current, depth = [], [], 0
    while index < len(tokens):
        text = tokens[index].text
        if depth == 0 and text in (",", ";"):
            parts.append(current)
            if text == ";":
                return parts
            current = []
        else:
            depth += {"(": 1, "[": 1, "{": 1, ")": -1, "]": -1, "}": -1}.get(text, 0)
            current.append(tokens[index])
        index += 1
    raise InputError(f"a typedef at line {tokens[index - 1].line} has no ';'")


def declared_name(declarator):
    """The plain name a declarator declares, or None when it declares a pointer, an array or a function."""
    plain = []
    index = 0
    while index < len(declarator):
        if declarator[index].text in GROUPS:
            index = closing(declarator, index + 1, "(", ")") + 1
            continue
        plain.append(declarator[index])
        index += 1
    if len(plain) == 1 and plain[0].kind == "word":
        return plain[0].text
    return None


def shaped_name(declarator):
    words = [token.text for token in declarator if token.kind == "word" and token.text not in QUALIFIERS]
    return words[0] if words else "?"


def aggregate_typedef(path, tokens, index):
    """The typedef whose aggregate keyword is at `index`, or None when it names an aggregate it does not define."""
    kind, position = tokens[index].text, skip_groups(tokens, index + 1)
    tag = None
    if position < len(tokens) and tokens[position].kind == "word":
        tag, position = tokens[position].text, skip_groups(tokens, position + 1)
    if position >= len(tokens) or tokens[position].text != "{":
        return None
    brace = tokens[position]
    parts = declarators(tokens, closing(tokens, position, "{", "}") + 1)
    names = [declared_name(part) for part in parts]
    plain = [name for name in names if name is not None]
    shaped = [shaped_name(part) for part, name in zip(parts, names) if name is None]
    return Typedef(path, tokens[index].line, kind, tag, plain, shaped, brace.start)


def array_typedef(tokens, index):
    """The name of an array typedef (`typedef T name[N];`) that starts at `index`, or None."""
    for part in declarators(tokens, index):
        texts = [token.text for token in part]
        for position, token in enumerate(part[:-1]):
            if token.kind == "word" and texts[position + 1] == "[" and "(" not in texts[:position]:
                return token.text
    return None


def read_typedef(path, tokens, index, source):
    position = index + 1
    while position < len(tokens) and tokens[position].text in QUALIFIERS:
        position += 1
    if position < len(tokens) and tokens[position].text in AGGREGATES:
        found = aggregate_typedef(path, tokens, position)
        if found is not None:
            source.typedefs.append(found)
            return
    name = array_typedef(tokens, position)
    if name is not None:
        source.arrays.append((path, tokens[index].line, name))


def read_tags(path, tokens, source):
    for index, token in enumerate(tokens[:-1]):
        if token.text in AGGREGATES:
            position = skip_groups(tokens, index + 1)
            if position < len(tokens) and tokens[position].kind == "word":
                source.tags.append(Tag(tokens[position].text, token.text, path, token.line))


def read_source(root, path):
    try:
        with open(os.path.join(root, path), encoding="utf-8", newline="") as handle:
            text = handle.read()
    except (OSError, UnicodeDecodeError) as error:
        raise InputError(f"{path}: {error}") from error
    tokens = lex(path, text)
    source = Source(path, text, [], [], [])
    try:
        for index, token in enumerate(tokens):
            if token.text == "typedef":
                read_typedef(path, tokens, index, source)
        read_tags(path, tokens, source)
    except InputError as error:
        raise InputError(f"{path}: {error}") from error
    return source


def excluded(path):
    return any(path == prefix or path.startswith(prefix + "/") for prefix in EXCLUDED)


def walk(root, target):
    """The C files under one path, relative to root, sorted."""
    relative = os.path.normpath(target).replace(os.sep, "/")
    full = os.path.join(root, relative)
    if excluded(relative):
        return []
    if os.path.isfile(full):
        return [relative] if relative.endswith(SUFFIXES) else []
    if not os.path.isdir(full):
        raise InputError(f"{relative}: no such file or directory")
    found = []
    for directory, subdirectories, files in os.walk(full):
        subdirectories[:] = sorted(name for name in subdirectories if name not in SKIPPED_DIRECTORIES)
        base = os.path.relpath(directory, root).replace(os.sep, "/")
        found += [f"{base}/{name}" for name in sorted(files) if name.endswith(SUFFIXES)]
    return [path for path in found if not excluded(path)]


def tag_owners(sources):
    """For each tag name, the kinds that carry it as their own typedef name (`typedef struct x {...} x;`)."""
    owners = collections.defaultdict(set)
    for source in sources:
        for typedef in source.typedefs:
            if typedef.tag is not None and typedef.tag in typedef.names:
                owners[typedef.tag].add(typedef.kind)
        for tag in source.tags:
            if is_forward_typedef(source, tag):
                owners[tag.name].add(tag.kind)
    return owners


FORWARD = "typedef\\s+(?:const\\s+)?(struct|union|enum)\\s+([A-Za-z_][A-Za-z0-9_]*)\\s+([A-Za-z_][A-Za-z0-9_]*)\\s*;"


def is_forward_typedef(source, tag):
    return any(match.group(1) == tag.kind and match.group(2) == tag.name == match.group(3)
               for match in re.finditer(FORWARD, source.text))


def conflict(typedef, name, sources, owners):
    """Where the tree uses `name` as a tag of another type, or None."""
    for source in sources:
        for tag in source.tags:
            if tag.name == name and (tag.kind != typedef.kind or owners.get(name) != {typedef.kind}):
                return f"{tag.path}:{tag.line}"
    return None


def plan(sources):
    owners, result = tag_owners(sources), Plan([], [], [], [], [])
    for source in sources:
        result.arrays.extend(source.arrays)
        for typedef in source.typedefs:
            if typedef.tag is not None or typedef.kind not in TAGGED:
                continue
            if not typedef.names:
                result.shaped.append(typedef)
                continue
            where = conflict(typedef, typedef.names[0], sources, owners)
            (result.refused if where else result.tagged).append((typedef, where))
    return result


def tagged_text(source, typedefs):
    text = source.text
    for typedef in sorted(typedefs, key=lambda item: item.brace, reverse=True):
        before = text[:typedef.brace]
        spacer = "" if before.endswith((" ", "\t", "\n")) else " "
        text = before + spacer + typedef.names[0] + " " + text[typedef.brace:]
    return text


def long_lines(path, text, old_text):
    old = set(old_text.split("\n"))
    return [(path, number) for number, line in enumerate(text.split("\n"), 1)
            if len(line) > LINE_LIMIT and line not in old]


def write_tags(root, sources, result):
    by_path = collections.defaultdict(list)
    for typedef, _ in result.tagged:
        by_path[typedef.path].append(typedef)
    for source in sources:
        if source.path in by_path:
            text = tagged_text(source, by_path[source.path])
            result.long_lines.extend(long_lines(source.path, text, source.text))
            with open(os.path.join(root, source.path), "w", encoding="utf-8", newline="") as handle:
                handle.write(text)


def describe(result, checking):
    verb = "untagged" if checking else "tagged"
    lines = [f"{verb} {typedef.path}:{typedef.line}: {typedef.kind} {typedef.names[0]}" for typedef, _ in result.tagged]
    lines += [f"refused {typedef.path}:{typedef.line}: {typedef.kind} {typedef.names[0]}: the tag is used for "
              f"another type at {where}" for typedef, where in result.refused]
    lines += [f"pointer-or-array {typedef.path}:{typedef.line}: {typedef.kind} typedef of {', '.join(typedef.shaped)} "
              "only: no plain name to tag" for typedef in result.shaped]
    lines += [f"array-typedef {path}:{line}: {name}" for path, line, name in result.arrays]
    lines += [f"long-line {path}:{line}: over {LINE_LIMIT} characters after tagging" for path, line in result.long_lines]
    return lines


def summary(result, files, checking):
    counted = (f"{len(result.tagged)} untagged" if checking else f"{len(result.tagged)} tagged")
    return (f"tagtypedefs: {files} files, {counted}, {len(result.refused)} refused, {len(result.shaped)} "
            f"pointer-or-array, {len(result.arrays)} array typedefs")


def arguments(argv):
    parser = argparse.ArgumentParser(prog="tagtypedefs.py", description="Tag every untagged struct and union typedef "
                                     "with its typedef name.")
    parser.add_argument("--root", default=".", help="the repository tree (default: .)")
    parser.add_argument("--check", action="store_true", help="change nothing; exit 1 when an untagged one is left")
    parser.add_argument("paths", nargs="+", help="files or directories relative to --root")
    return parser.parse_args(argv)


def main(argv=None):
    options = arguments(argv)
    try:
        paths = sorted({path for target in options.paths for path in walk(options.root, target)})
        sources = [read_source(options.root, path) for path in paths]
        result = plan(sources)
        if not options.check:
            write_tags(options.root, sources, result)
    except (InputError, OSError) as error:
        print(f"tagtypedefs: error: {error}", file=sys.stderr)
        return EXIT_ERROR
    for line in describe(result, options.check):
        print(line)
    print(summary(result, len(sources), options.check))
    left = result.tagged + result.refused + [(typedef, None) for typedef in result.shaped]
    return EXIT_FINDINGS if (left if options.check else result.refused) else EXIT_CLEAN


if __name__ == "__main__":
    sys.exit(main())

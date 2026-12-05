#!/usr/bin/env python3
"""Catalog lock tool of plan/wave5/runtime.md section 7.3: `lint`, `check`, `grows <base-rev>` and `write <catalog>`.

`write` prints to standard output the lock file (section 3.3) that `check` accepts for one catalog, named by its
catalog source or its directory, relative to --root. It is built by the parser, the hashing and the library
resolution `check` uses, and read back by `check`'s own line checks before anything is printed. It writes no
file: a lock changes only when a contributor redirects the output into it and commits it, so `grows` still
compares the result with the base. Its findings and summary go to standard error.

Exit 0: everything named in the summary line was checked and nothing was found.
Exit 1: findings, one line each: `<finding> <file>:<line>: <detail>`; `write` prints no lock then.
Exit 2: an input the tool cannot read or understand, a bad base revision or bad usage. It never passes.
"""

import argparse
import ast
import collections
import hashlib
import os
import re
import subprocess
import sys
import tomllib

EXIT_CLEAN, EXIT_FINDINGS, EXIT_ERROR = 0, 1, 2
SCOPE_FILE = "tools/evscopes.toml"
SYSTEM_ROOT = re.compile(r"systems/[a-z][a-z0-9_]*")
SYSTEM_NAME = re.compile(r"[a-z][a-z0-9_]*")
SCAN_ROOTS = ("lib", "systems", "apps")
CLOCK_LIBRARY = "clock"
CLOCK_DIRECTORY = "lib/mod/clock/catalog"
LIBRARY_SCOPE = 16
MAX_NAME_BYTES = 47
MAX_LOCK_LINE = 159

Finding = collections.namedtuple("Finding", "name where detail")
Token = collections.namedtuple("Token", "text line")
Leaf = collections.namedtuple("Leaf", "path scalar count offset")
Layout = collections.namedtuple("Layout", "size align leaves padded")
Row = collections.namedtuple("Row", "name scalar role struct member count bounded low high line")
EntryDef = collections.namedtuple("EntryDef", "symbol name values unit line")
CatalogDef = collections.namedtuple("CatalogDef", "symbol name scope entries unit directory line")
Model = collections.namedtuple("Model", "name digest ranges owner")
LockEntry = collections.namedtuple("LockEntry", "index name digest ranges line")
Lock = collections.namedtuple("Lock", "path name scope entries head_count head_digest head_line")


class InputError(Exception):
    """An input the tool cannot read or understand; the tool fails closed with exit 2."""


SCALAR_TYPES = {
    "uint8_t": ("u8", 1), "uint16_t": ("u16", 2), "uint32_t": ("u32", 4), "uint64_t": ("u64", 8),
    "int8_t": ("i8", 1), "int16_t": ("i16", 2), "int32_t": ("i32", 4), "int64_t": ("i64", 8), "char": ("char", 1),
}
SCALAR_SIZES = dict(SCALAR_TYPES.values())
SCALAR_WORDS = {"EV_U8": "u8", "EV_U16": "u16", "EV_U32": "u32", "EV_U64": "u64", "EV_I8": "i8", "EV_I16": "i16",
                "EV_I32": "i32", "EV_I64": "i64", "EV_CHAR": "char"}
ROLE_WORDS = {"EV_PLAIN": "plain", "EV_RESERVED": "reserved", "EV_TAIL_PART": "part", "EV_TAIL_COUNT": "count"}
TAIL_WORDS = {"EV_TAIL_NONE": "none", "EV_TAIL_TEXT": "text", "EV_TAIL_RECORDS": "records"}
BUILTINS = {"true": 1, "false": 0, "INT8_MIN": -2**7, "INT8_MAX": 2**7 - 1, "INT16_MIN": -2**15,
            "INT16_MAX": 2**15 - 1, "INT32_MIN": -2**31, "INT32_MAX": 2**31 - 1, "INT64_MIN": -2**63,
            "INT64_MAX": 2**63 - 1, "UINT8_MAX": 2**8 - 1, "UINT16_MAX": 2**16 - 1, "UINT32_MAX": 2**32 - 1,
            "UINT64_MAX": 2**64 - 1}

COMMENT = re.compile(r'"(?:\\.|[^"\\\n])*"|/\*.*?\*/|//[^\n]*', re.S)
TOKEN = re.compile(r'"(?:\\.|[^"\\\n])*"|[A-Za-z_]\w*|0[xX][0-9A-Fa-f]+[uUlL]*|\d+[uUlL]*|->|<<|>>|\S')
INCLUDE = re.compile(r'\s*#\s*include\s+"([^"]+)"')
DEFINES = re.compile(rb"\bev_(?:entry|catalog)\s+\w+\s*=|\bev_field\s+\w+\s*\[\s*\]\s*=")
NAME = r"[a-z][a-z0-9_]*(?:\.[a-z][a-z0-9_]*)*"
NUMBER = r"0|-?[1-9][0-9]*"
COUNT = r"0|[1-9][0-9]*"
FIRST_LINE = re.compile(rf"lock 1 ({NAME}) ({COUNT}|library)")
ENTRY_LINE = re.compile(rf"({COUNT}) ({NAME}) ([0-9a-f]{{64}})")
RANGE_LINE = re.compile(rf"range (field|record) ({NAME}) ({NUMBER}) ({NUMBER})")
HEAD_LINE = re.compile(rf"head ({COUNT}) ([0-9a-f]{{64}})")
OPENERS, CLOSERS = "({[", ")}]"


def read_bytes(path):
    try:
        with open(path, "rb") as handle:
            return handle.read()
    except OSError as error:
        raise InputError(f"{path}: cannot read: {error.strerror}") from error


def ascii_text(data, where):
    try:
        return data.decode("ascii")
    except UnicodeDecodeError as error:
        raise InputError(f"{where}: not ASCII text") from error


def blank_comments(text):
    def blank(match):
        found = match.group(0)
        return found if found.startswith('"') else re.sub(r"[^\n]", " ", found)
    return COMMENT.sub(blank, text)


def split_directives(text, where):
    """The text with every preprocessor line blanked, and the quoted includes in order."""
    lines, includes = [], []
    for line in text.split("\n"):
        if not line.lstrip().startswith("#"):
            lines.append(line)
            continue
        if line.rstrip().endswith("\\"):
            raise InputError(f"{where}: a preprocessor line continues on the next line")
        match = INCLUDE.match(line)
        if match:
            includes.append(match.group(1))
        lines.append("")
    return "\n".join(lines), includes


def tokenize(text):
    tokens, line, last = [], 1, 0
    for match in TOKEN.finditer(text):
        line += text.count("\n", last, match.start())
        last = match.start()
        tokens.append(Token(match.group(0), line))
    return tokens


def words(tokens):
    return [token.text for token in tokens]


def close_bracket(stack, token, where):
    if not stack or OPENERS.index(stack[-1][0]) != CLOSERS.index(token.text):
        raise InputError(f"{where}:{token.line}: unbalanced '{token.text}'")
    return stack.pop()[1]


def split_statements(tokens, where):
    """Top-level statements without their ';'; a function definition ends at its closing brace."""
    statements, current, stack = [], [], []
    for token in tokens:
        if token.text == ";" and not stack:
            statements.append(current)
            current = []
            continue
        current.append(token)
        if token.text in OPENERS:
            stack.append((token.text, token.text == "{" and not stack and len(current) > 1 and current[-2].text == ")"))
        elif token.text in CLOSERS and close_bracket(stack, token, where) and not stack:
            statements.append(current)
            current = []
    if stack or current:
        raise InputError(f"{where}: unterminated declaration at the end of the file")
    return [statement for statement in statements if statement]


def split_top(tokens, separator):
    parts, current, depth = [], [], 0
    for token in tokens:
        depth += (token.text in OPENERS) - (token.text in CLOSERS)
        if token.text == separator and depth == 0:
            parts.append(current)
            current = []
        else:
            current.append(token)
    if current:
        parts.append(current)
    return parts


def braced(tokens, where):
    """The tokens between the first '{' and its matching '}', which must end the statement."""
    texts = words(tokens)
    if "{" not in texts or texts[-1] != "}":
        raise InputError(f"{where}:{tokens[0].line}: expected a braced initializer")
    return tokens[texts.index("{") + 1:-1]


FIELD_MEMBERS = ("name", "scalar", "role", "offset", "count", "bounded", "low", "high")
ENTRY_MEMBERS = ("name", "border", "use", "fixed_bytes", "fields", "field_count", "tail", "tail_max_bytes",
                 "tail_record_bytes", "tail_fields", "tail_field_count")
CATALOG_MEMBERS = ("name", "scope", "entries", "entry_count", "libraries", "library_count")


def positional(parts, members, where):
    """A positional initializer, read in the member order of the frozen evdecl.h (section 3.2)."""
    if not members or len(parts) > len(members) or any(words(part)[:1] == ["."] for part in parts):
        raise InputError(f"{where}:{parts[0][0].line}: expected '.member = value' items or only positional ones")
    return dict(zip(members, parts))


def designators(tokens, where, members=None):
    parts, values = split_top(tokens, ","), {}
    if not parts or words(parts[0])[:1] != ["."]:
        return positional(parts, members, where) if parts else {}
    for part in parts:
        texts = words(part)
        if len(texts) < 4 or texts[0] != "." or texts[2] != "=" or texts[1] in values:
            raise InputError(f"{where}:{part[0].line}: expected one '.member = value' per member")
        values[texts[1]] = part[3:]
    return values


class Unit:
    """What one catalog source sees: its constants and struct types, and its own statements."""

    def __init__(self, root, path):
        self.root, self.path = root, path
        self.constants, self.types, self.arrays, self.lists = dict(BUILTINS), {}, {}, {}
        self.statements = []


def parse_file(root, path):
    text = ascii_text(read_bytes(os.path.join(root, path)), path)
    text, includes = split_directives(blank_comments(text), path)
    return split_statements(tokenize(text), path), includes


def absorb(unit, path, seen):
    """Reads `path` and, first, every repository header it includes, as the preprocessor would."""
    seen.add(path)
    statements, includes = parse_file(unit.root, path)
    for include in includes:
        if include not in seen and os.path.isfile(os.path.join(unit.root, include)):
            absorb(unit, include, seen)
    for statement in statements:
        declare(unit, statement)
    return statements


def load_unit(root, path):
    unit = Unit(root, path)
    unit.statements = absorb(unit, path, set())
    return unit


def declare(unit, statement):
    texts = words(statement)
    if "enum" in texts[:2] and "{" in texts:
        declare_enum(unit, statement)
    elif texts[:2] == ["typedef", "struct"] and len(texts) > 3 and texts[-2] == "}":
        unit.types[texts[-1]] = braced(statement[:-1], unit.path)
        if texts[2] != "{":
            unit.types["struct " + texts[2]] = unit.types[texts[-1]]
    elif texts[0] == "struct" and len(texts) > 3 and texts[2] == "{" and texts[-1] == "}":
        unit.types["struct " + texts[1]] = braced(statement, unit.path)


def declare_enum(unit, statement):
    texts = words(statement)
    close = len(texts) - 1 - texts[::-1].index("}")
    value = -1
    for member in split_top(statement[texts.index("{") + 1:close], ","):
        if len(member) == 1:
            value = None if value is None else value + 1
        elif len(member) > 2 and member[1].text == "=":
            value = try_evaluate(member[2:], unit)
        else:
            raise InputError(f"{unit.path}:{member[0].line}: enum member not understood")
        unit.constants[member[0].text] = value


def try_evaluate(tokens, unit):
    try:
        return evaluate(tokens, unit)
    except InputError:
        return None


def integer_literal(text):
    digits = text.rstrip("uUlL")
    if digits[:2] in ("0x", "0X"):
        return int(digits, 16)
    return int(digits, 8) if len(digits) > 1 and digits[0] == "0" else int(digits)


def constant(name, unit):
    if name not in unit.constants:
        raise InputError(f"{unit.path}: '{name}' is not a constant this file can see")
    if unit.constants[name] is None:
        raise InputError(f"{unit.path}: constant '{name}' cannot be evaluated")
    return unit.constants[name]


def expression_piece(tokens, index, unit):
    texts = words(tokens)
    if texts[index] == "sizeof":
        if texts[index + 1:index + 2] == ["("] and texts[index + 3:index + 4] == [")"]:
            return str(layout_of(texts[index + 2], unit).size), index + 4
        return str(layout_of(texts[index + 1], unit).size), index + 2
    if texts[index][0].isdigit():
        return str(integer_literal(texts[index])), index + 1
    if texts[index][0].isalpha() or texts[index][0] == "_":
        return str(constant(texts[index], unit)), index + 1
    if texts[index] in ("+", "-", "*", "(", ")", "<<", ">>", "|", "/"):
        return {"/": "//"}.get(texts[index], texts[index]), index + 1
    raise InputError(f"{unit.path}:{tokens[index].line}: '{texts[index]}' in a constant expression")


def evaluate(tokens, unit):
    if not tokens:
        raise InputError(f"{unit.path}: empty constant expression")
    pieces, index = [], 0
    while index < len(tokens):
        piece, index = expression_piece(tokens, index, unit)
        pieces.append(piece)
    try:
        return reduce_node(ast.parse(" ".join(pieces), mode="eval").body)
    except (SyntaxError, InputError) as error:
        raise InputError(f"{unit.path}:{tokens[0].line}: constant expression not understood") from error


BINARY = {ast.Add: lambda a, b: a + b, ast.Sub: lambda a, b: a - b, ast.Mult: lambda a, b: a * b,
          ast.FloorDiv: lambda a, b: a // b, ast.LShift: lambda a, b: a << b, ast.RShift: lambda a, b: a >> b,
          ast.BitOr: lambda a, b: a | b}


def reduce_node(node):
    if isinstance(node, ast.Constant) and type(node.value) is int:
        return node.value
    if isinstance(node, ast.UnaryOp) and isinstance(node.op, (ast.USub, ast.UAdd)):
        value = reduce_node(node.operand)
        return -value if isinstance(node.op, ast.USub) else value
    if isinstance(node, ast.BinOp) and type(node.op) in BINARY:
        return BINARY[type(node.op)](reduce_node(node.left), reduce_node(node.right))
    raise InputError("operator outside + - * / << >> |")


def round_up(value, align):
    return (value + align - 1) // align * align


def layout_of(type_name, unit, depth=0):
    if type_name in SCALAR_TYPES:
        scalar, size = SCALAR_TYPES[type_name]
        return Layout(size, size, [Leaf("", scalar, 1, 0)], False)
    if type_name not in unit.types:
        raise InputError(f"{unit.path}: struct type '{type_name}' is not defined in a file it includes")
    return layout_body(unit.types[type_name], unit, depth + 1)


def layout_body(body, unit, depth):
    if depth > 8:
        raise InputError(f"{unit.path}: structs nested more than 8 deep")
    offset, align, leaves, padded = 0, 1, [], False
    for member in split_top(body, ";"):
        name, inner, count = parse_member(member, unit, depth)
        start = round_up(offset, inner.align)
        padded = padded or start != offset or inner.padded
        leaves.extend(prefixed((name, count), inner, start, unit))
        offset, align = start + inner.size * count, max(align, inner.align)
    return Layout(round_up(offset, align), align, leaves, padded or round_up(offset, align) != offset)


def prefixed(declarator, inner, start, unit):
    name, count = declarator
    if len(inner.leaves) == 1 and inner.leaves[0].path == "":
        return [Leaf(name, inner.leaves[0].scalar, count, start)]
    if count != 1:
        raise InputError(f"{unit.path}: member '{name}' is an array of structs")
    return [Leaf(f"{name}.{leaf.path}", leaf.scalar, leaf.count, start + leaf.offset) for leaf in inner.leaves]


def parse_member(member, unit, depth):
    texts = words(member)
    if texts[:2] == ["struct", "{"]:
        close = len(texts) - 1 - texts[::-1].index("}")
        inner, declarator = layout_body(member[2:close], unit, depth + 1), member[close + 1:]
    elif texts[0] == "struct" and len(texts) > 2:
        inner, declarator = layout_of("struct " + texts[1], unit, depth), member[2:]
    else:
        inner, declarator = layout_of(texts[0], unit, depth), member[1:]
    name, count = declarator_of(declarator, unit)
    return name, inner, count


def declarator_of(tokens, unit):
    texts = words(tokens)
    if len(texts) == 1 and re.fullmatch(r"[A-Za-z_]\w*", texts[0]):
        return texts[0], 1
    if len(texts) > 3 and texts[1] == "[" and texts[-1] == "]" and "[" not in texts[2:]:
        return texts[0], evaluate(tokens[2:-1], unit)
    line = tokens[0].line if tokens else 0
    raise InputError(f"{unit.path}:{line}: struct member not understood (one plain declarator per member)")


def string_value(tokens, where):
    texts = words(tokens)
    if len(texts) != 1 or not texts[0].startswith('"') or "\\" in texts[0]:
        raise InputError(f"{where}:{tokens[0].line if tokens else 0}: expected a plain string literal")
    return texts[0][1:-1]


SCALAR_SPEC, ROLE_SPEC, TAIL_SPEC = (SCALAR_WORDS, None), (ROLE_WORDS, "plain"), (TAIL_WORDS, "none")
BOUNDED_SPEC = ({"true": True, "false": False, "1": True, "0": False}, False)


def word_value(values, key, spec, where):
    table, default = spec
    if key not in values:
        if default is None:
            raise InputError(f"{where}: '.{key}' is missing")
        return default
    texts = words(values[key])
    if len(texts) != 1 or texts[0] not in table:
        raise InputError(f"{where}:{values[key][0].line}: '.{key}' must be one of {', '.join(sorted(table))}")
    return table[texts[0]]


def number_value(values, key, unit):
    return evaluate(values[key], unit) if key in values else 0


def offsetof_value(tokens, where):
    texts = words(tokens or [Token("", 0)])
    member = "".join(texts[4:-1])
    if texts[:2] != ["offsetof", "("] or texts[3:4] != [","] or texts[-1] != ")" or \
            not re.fullmatch(r"[A-Za-z_]\w*(?:\.[A-Za-z_]\w*)*", member):
        raise InputError(f"{where}: '.offset' must be offsetof(<struct>, <member>)")
    return texts[2], member


def parse_row(tokens, unit):
    where = f"{unit.path}:{tokens[0].line}"
    if words(tokens)[:1] != ["{"]:
        raise InputError(f"{where}: a field row must be a braced initializer")
    values = designators(braced(tokens, unit.path), unit.path, FIELD_MEMBERS)
    struct, member = offsetof_value(values.get("offset"), where)
    return Row(string_value(values.get("name", []), unit.path), word_value(values, "scalar", SCALAR_SPEC, where),
               word_value(values, "role", ROLE_SPEC, where), struct, member,
               number_value(values, "count", unit),
               word_value(values, "bounded", BOUNDED_SPEC, where),
               number_value(values, "low", unit), number_value(values, "high", unit), tokens[0].line)


def symbols_of(tokens, where):
    symbols = []
    for part in split_top(tokens, ","):
        texts = words(part)
        if len(texts) != 2 or texts[0] != "&":
            raise InputError(f"{where}:{part[0].line}: a list element must be '&<object>'")
        symbols.append(texts[1])
    return symbols


def count_of(tokens, symbol, length, unit):
    plain = [text for text in words(tokens) if text not in "()"]
    if plain[:1] == ["sizeof"] and len(plain) == 8 and plain[2:4] == ["/", "sizeof"] and plain[5:] == ["[", "0", "]"]:
        if plain[1] != symbol or plain[4] != symbol:
            raise InputError(f"{unit.path}:{tokens[0].line}: a count measures another array than '{symbol}'")
        return length
    return evaluate(tokens, unit)


def catalog_directory(path):
    directory = os.path.dirname(path)
    return os.path.dirname(directory) if os.path.basename(directory) == "src" else directory


class Index:
    """Every entry, field array and catalog defined in the catalog sources of a tree."""

    def __init__(self):
        self.entries, self.catalogs, self.units = {}, [], []

    def catalog_in(self, directory):
        found = [catalog for catalog in self.catalogs if catalog.directory == directory]
        return found[0] if found else None


DEFINITION = re.compile(r"(?:static )?const ev_(field|entry|catalog)( \* const)? (\w+)( \[ \])? =")


def define(index, unit, statement):
    match = DEFINITION.match(" ".join(words(statement)))
    if not match:
        return
    kind, pointer, symbol, array = match.groups()
    body = braced(statement, unit.path)
    if kind == "field" and array and not pointer:
        unit.arrays[symbol] = [parse_row(element, unit) for element in split_top(body, ",")]
    elif kind == "entry" and pointer and array:
        unit.lists[symbol] = symbols_of(body, unit.path)
    elif kind == "entry" and not pointer and not array:
        add_entry(index, unit, symbol, statement)
    elif kind == "catalog" and not pointer and not array:
        add_catalog(index, unit, symbol, statement)


def add_entry(index, unit, symbol, statement):
    values, line = designators(braced(statement, unit.path), unit.path, ENTRY_MEMBERS), statement[0].line
    if symbol in index.entries:
        raise InputError(f"{unit.path}:{line}: entry object '{symbol}' is defined twice in the tree")
    index.entries[symbol] = EntryDef(symbol, string_value(values.get("name", []), unit.path), values, unit, line)


def add_catalog(index, unit, symbol, statement):
    values, line = designators(braced(statement, unit.path), unit.path, CATALOG_MEMBERS), statement[0].line
    directory = catalog_directory(unit.path)
    if index.catalog_in(directory):
        raise InputError(f"{unit.path}:{line}: a second catalog in {directory}")
    list_name = words(values.get("entries", []))
    if len(list_name) != 1 or list_name[0] not in unit.lists:
        raise InputError(f"{unit.path}:{line}: '.entries' must name an entry list of this file")
    entries = unit.lists[list_name[0]]
    count = count_of(values.get("entry_count", [Token("0", line)]), list_name[0], len(entries), unit)
    if count > len(entries):
        raise InputError(f"{unit.path}:{line}: '.entry_count' is larger than the entry list")
    name = string_value(values.get("name", []), unit.path)
    index.catalogs.append(CatalogDef(symbol, name, evaluate(values.get("scope", []), unit), entries[:count], unit,
                                     directory, line))


def walk_error(error):
    raise InputError(f"{error.filename}: cannot list: {error.strerror}")


def catalog_lock(path):
    """A catalog's lock file is a *.lock under lib/, systems/ or apps/ outside every tests directory, in the work
    tree and on a base commit alike; a *.lock under tests/ is a test fixture and no catalog's lock (section 7.3)."""
    parts = path.split("/")
    return path.endswith(".lock") and parts[0] in SCAN_ROOTS and "tests" not in parts[1:-1]


def tree_files(root, suffix):
    """Every file ending in `suffix` under lib/, systems/ and apps/, outside tests directories."""
    found = []
    for top in SCAN_ROOTS:
        if not os.path.isdir(os.path.join(root, top)):
            continue
        for directory, subdirectories, files in os.walk(os.path.join(root, top), onerror=walk_error):
            subdirectories[:] = sorted(name for name in subdirectories if name != "tests")
            found += [os.path.relpath(os.path.join(directory, name), root) for name in sorted(files)
                      if name.endswith(suffix)]
    return found


def catalog_sources(root):
    return [path for path in tree_files(root, ".c") if DEFINES.search(read_bytes(os.path.join(root, path)))]


def build_index(root):
    if not os.path.isdir(root):
        raise InputError(f"{root}: not a directory")
    index = Index()
    for path in catalog_sources(root):
        unit = load_unit(root, path)
        index.units.append(unit)
        for statement in unit.statements:
            define(index, unit, statement)
    return index


def rows_of(entry, key, count_key):
    if key not in entry.values or words(entry.values[key]) == ["NULL"]:
        return []
    symbol = words(entry.values[key])
    if len(symbol) != 1 or symbol[0] not in entry.unit.arrays:
        raise InputError(f"{entry.unit.path}:{entry.line}: '.{key}' must name a field array of this file")
    rows = entry.unit.arrays[symbol[0]]
    count = count_of(entry.values[count_key], symbol[0], len(rows), entry.unit) if count_key in entry.values else 0
    if count > len(rows):
        raise InputError(f"{entry.unit.path}:{entry.line}: '.{count_key}' is larger than '{symbol[0]}'")
    return rows[:count]


def single_struct(rows, unit):
    structs = sorted({row.struct for row in rows})
    if len(structs) != 1:
        raise InputError(f"{unit.path}:{rows[0].line}: the rows of one part name {len(structs)} structs")
    return structs[0]


def type_word(leaf):
    return leaf.scalar + (f"[{leaf.count}]" if leaf.count > 1 else "")


def part_model(rows, kind, unit):
    """Canonical lines (section 3.3), range lines and size of a fixed part or a tail record, from the struct."""
    if not rows:
        return [], [], 0
    shape = layout_of(single_struct(rows, unit), unit)
    if shape.padded:
        raise InputError(f"{unit.path}:{rows[0].line}: struct '{rows[0].struct}' has implicit padding")
    if [leaf.path for leaf in shape.leaves] != [row.member for row in rows]:
        raise InputError(f"{unit.path}:{rows[0].line}: rows do not match '{rows[0].struct}'; run 'evlock.py lint'")
    lines = [f"{kind} {leaf.path} {type_word(leaf)} {leaf.offset} {SCALAR_SIZES[leaf.scalar] * leaf.count} {row.role}"
             for leaf, row in zip(shape.leaves, rows)]
    ranges = [(kind, leaf.path, row.low, row.high) for leaf, row in zip(shape.leaves, rows) if row.bounded]
    return lines, ranges, shape.size


def tail_line(entry, form, records):
    unit, where = entry.unit, f"{entry.unit.path}:{entry.line}"
    if form != "records" and records[0]:
        raise InputError(f"{where}: tail record fields on an entry without a records tail")
    if form == "none":
        return "tail none"
    if form == "text":
        return f"tail text {number_value(entry.values, 'tail_max_bytes', unit)}"
    if number_value(entry.values, "tail_record_bytes", unit) != records[2]:
        raise InputError(f"{where}: '.tail_record_bytes' is not the size of the record struct")
    return f"tail records {number_value(entry.values, 'tail_max_bytes', unit)} {records[2]}"


def entry_model(entry):
    """The canonical text of section 3.3 and the range lines of one entry."""
    where = f"{entry.unit.path}:{entry.line}"
    fixed = part_model(rows_of(entry, "fields", "field_count"), "field", entry.unit)
    if number_value(entry.values, "fixed_bytes", entry.unit) != fixed[2]:
        raise InputError(f"{where}: '.fixed_bytes' is not the size of the fixed part's struct")
    records = part_model(rows_of(entry, "tail_fields", "tail_field_count"), "record", entry.unit)
    form = word_value(entry.values, "tail", TAIL_SPEC, where)
    lines = [f"entry {entry.name}"] + fixed[0] + [tail_line(entry, form, records)] + records[0]
    return "\n".join(lines) + "\n", fixed[1] + records[1]


def entry_digest(text):
    return hashlib.sha256(text.encode("ascii")).hexdigest()


def chain_head(name, digests):
    """h(0) = SHA-256(catalog name), h(n) = SHA-256(h(n-1) || entry hash n) over the raw bytes (section 3.3)."""
    head = hashlib.sha256(name.encode("ascii")).digest()
    for digest in digests:
        head = hashlib.sha256(head + bytes.fromhex(digest)).digest()
    return head.hex()


def lock_lines(data, path):
    text = ascii_text(data, path)
    if not text.endswith("\n"):
        raise InputError(f"{path}: lock syntax: the last line does not end in a newline")
    lines = text[:-1].split("\n")
    for number, line in enumerate(lines, 1):
        if len(line) > MAX_LOCK_LINE or "\r" in line:
            raise InputError(f"{path}:{number}: lock syntax: line longer than {MAX_LOCK_LINE} bytes or with a CR")
    return lines


def checked_name(name, path, number):
    if len(name) > MAX_NAME_BYTES:
        raise InputError(f"{path}:{number}: lock syntax: name longer than {MAX_NAME_BYTES} bytes")
    return name


def add_range(entry, item, path, number):
    keys = [(kind, name) for kind, name, _, _ in entry.ranges]
    if (item[0], item[1]) in keys or (item[0] == "field" and "record" in [key[0] for key in keys]):
        raise InputError(f"{path}:{number}: lock syntax: range line repeated or a field after a record")
    entry.ranges.append(item)


def read_body_line(line, number, entries, path):
    entry = ENTRY_LINE.fullmatch(line)
    if entry:
        if int(entry[1]) != len(entries):
            raise InputError(f"{path}:{number}: lock syntax: index {entry[1]} out of sequence")
        entries.append(LockEntry(int(entry[1]), checked_name(entry[2], path, number), entry[3], [], number))
        return
    found = RANGE_LINE.fullmatch(line)
    if not found or not entries:
        raise InputError(f"{path}:{number}: lock syntax: line not understood: '{line}'")
    add_range(entries[-1], (found[1], checked_name(found[2], path, number), int(found[3]), int(found[4])), path,
              number)


def parse_lock(data, path):
    lines = lock_lines(data, path)
    first = FIRST_LINE.fullmatch(lines[0])
    if not first:
        raise InputError(f"{path}:1: lock syntax: first line must be 'lock 1 <catalog> <scope>'")
    entries = []
    for number, line in enumerate(lines[1:-1], 2):
        read_body_line(line, number, entries, path)
    head = HEAD_LINE.fullmatch(lines[-1]) if len(lines) > 1 else None
    if not head:
        raise InputError(f"{path}:{len(lines)}: lock syntax: the last line must be the head line")
    return Lock(path, checked_name(first[1], path, 1), first[2], entries, int(head[1]), head[2], len(lines))


def entry_line(index, model):
    return f"{index} {model.name} {model.digest}"


def range_line(item):
    return "range {} {} {} {}".format(*item)


def scope_word(scope):
    return "library" if scope == LIBRARY_SCOPE else str(scope)


def link_finding(path, shown):
    """A catalog's lock is its own file: a symbolic link is refused, never followed (section 7.3, T522c)."""
    return Finding("lock-is-link", shown, f"'{path}' is a symbolic link; a catalog's lock must be a regular file")


class Locks:
    """The lock file of each catalog directory, read and parsed once."""

    def __init__(self, root):
        self.root, self.parsed = root, {}

    def path_in(self, directory):
        names = sorted(name for name in os.listdir(os.path.join(self.root, directory)) if name.endswith(".lock"))
        if len(names) != 1:
            raise InputError(f"{directory}: a catalog directory needs exactly one .lock file, it has {len(names)}")
        return os.path.join(directory, names[0])

    def link(self, directory):
        """The lock-is-link finding of a catalog directory whose lock is a symbolic link, else None."""
        path = self.path_in(directory)
        return link_finding(path, path) if os.path.islink(os.path.join(self.root, path)) else None

    def of(self, directory):
        path = self.path_in(directory)
        if path not in self.parsed:
            self.parsed[path] = parse_lock(read_bytes(os.path.join(self.root, path)), path)
        return self.parsed[path]

    def entry(self, directory, name):
        found = [entry for entry in self.of(directory).entries if entry.name == name]
        return found[0] if found else None


def catalog_models(catalog, index):
    models = []
    for symbol in catalog.entries:
        if symbol not in index.entries:
            raise InputError(f"{catalog.unit.path}:{catalog.line}: '&{symbol}' is defined in no catalog source")
        entry = index.entries[symbol]
        text, ranges = entry_model(entry)
        owner = catalog_directory(entry.unit.path)
        models.append(Model(entry.name, entry_digest(text), ranges, None if owner == catalog.directory else owner))
    return models


def range_finding(name, entry, expected, path):
    for position in range(max(len(entry.ranges), len(expected))):
        want = expected[position] if position < len(expected) else None
        got = entry.ranges[position] if position < len(entry.ranges) else None
        if want != got:
            where = f"{path}:{entry.line + 1 + min(position, len(entry.ranges))}"
            return Finding(name, where, f"expected '{range_line(want)}'" if want else "one range line too many")
    return None


def library_finding(entry, model, path, locks):
    """A listed library or foreign entry must have its owner's hash and range lines (sections 6.3, 7.3)."""
    if locks.link(model.owner):
        return link_finding(locks.path_in(model.owner), f"{path}:{entry.line}")
    owner = locks.entry(model.owner, entry.name)
    if owner is None or owner.digest != entry.digest:
        return Finding("library-hash-mismatch", f"{path}:{entry.line}",
                       f"'{entry.name}' does not have the hash of its line in {locks.path_in(model.owner)}")
    return range_finding("library-range-mismatch", entry, owner.ranges, path)


def entry_finding(entry, models, path, locks):
    where = f"{path}:{entry.line}"
    position = next((place for place, model in enumerate(models) if model.name == entry.name), None)
    if entry.index >= len(models) or position is None:
        return Finding("entry-removed", where, f"'{entry.name}' is not an entry of the catalog")
    if position != entry.index:
        return Finding("entry-reordered", where, f"'{entry.name}' is entry {position} of the catalog")
    model = models[entry.index]
    if model.owner:
        return library_finding(entry, model, path, locks)
    if entry.digest != model.digest:
        return Finding("entry-changed", where, f"expected '{entry_line(entry.index, model)}'")
    return range_finding("range-changed", entry, model.ranges, path)


def end_finding(catalog, models, lock):
    where = f"{lock.path}:{lock.head_line}"
    if len(models) > len(lock.entries):
        missing = len(lock.entries)
        return Finding("lock-stale", where, f"missing '{entry_line(missing, models[missing])}'")
    head = chain_head(catalog.name, [model.digest for model in models])
    if (lock.head_count, lock.head_digest) != (len(models), head):
        return Finding("lock-stale", where, f"expected 'head {len(models)} {head}'")
    return None


def lock_finding(catalog, models, locks):
    """The first problem in line order, as evcat_lock_check reports it (section 3.3)."""
    if locks.link(catalog.directory):
        return locks.link(catalog.directory)
    lock = locks.of(catalog.directory)
    first = f"lock 1 {catalog.name} {scope_word(catalog.scope)}"
    if f"lock 1 {lock.name} {lock.scope}" != first:
        raise InputError(f"{lock.path}:1: the first line names another catalog or scope; expected '{first}'")
    for entry in lock.entries:
        finding = entry_finding(entry, models, lock.path, locks)
        if finding:
            return finding
    return end_finding(catalog, models, lock)


def orphan_locks(root, index, locks):
    """A lock file that no readable catalog owns would go unchecked, so it stops the check."""
    owned = {locks.path_in(catalog.directory) for catalog in index.catalogs}
    orphans = [path for path in tree_files(root, ".lock") if path not in owned]
    if orphans:
        raise InputError(f"{orphans[0]}: a lock file whose directory defines no catalog this tool can read")


def run_check(root):
    index, locks = build_index(root), Locks(root)
    orphan_locks(root, index, locks)
    findings, entries = [], 0
    for catalog in index.catalogs:
        models = catalog_models(catalog, index)
        entries += len(models)
        finding = lock_finding(catalog, models, locks)
        findings += [finding] if finding else []
    if not index.catalogs:
        return findings, "evlock check: found no catalogs; nothing checked"
    return findings, (f"evlock check: {len(index.catalogs)} catalogs with {entries} entries checked against their "
                      f"lock files, {len(findings)} findings")


def lint_row(row, leaves, unit):
    where = f"{unit.path}:{row.line}"
    leaf = leaves.get(row.member)
    if leaf is None:
        if any(path.startswith(row.member + ".") for path in leaves):
            return [Finding("row-type", where, f"member '{row.member}' is a struct, not a scalar")]
        raise InputError(f"{where}: offsetof({row.struct}, {row.member}) names no member")
    found = []
    if row.name != row.member:
        found.append(Finding("row-name", where, f"row name '{row.name}' is not the member '{row.member}'"))
    if row.scalar != leaf.scalar:
        found.append(Finding("row-type", where, f"row scalar {row.scalar}, member '{row.member}' is {leaf.scalar}"))
    if row.count != leaf.count:
        found.append(Finding("row-count", where, f"row count {row.count}, member '{row.member}' has {leaf.count}"))
    return found + reserved_range_findings(row, where)


def reserved_range_findings(row, where):
    """A reserved field must be zero: a range on it is refused, and one without 0 fails every event's value check."""
    if row.role != "reserved" or not row.bounded:
        return []
    effect = "every event of the entry fails the value check" if not row.low <= 0 <= row.high else \
        "a reserved field is always zero, so the range only misleads"
    return [Finding("row-reserved-range", where, f"reserved field '{row.name}' has the range {row.low}..{row.high}; "
                    f"{effect}")]


def order_findings(rows, leaves, unit):
    listed, wanted = [row.member for row in rows], [leaf.path for leaf in leaves]
    if listed == wanted:
        return []
    missing = [path for path in wanted if path not in listed]
    detail = f"no row for {', '.join(missing)}" if missing else "rows do not list each member once in struct order"
    return [Finding("row-missing", f"{unit.path}:{rows[0].line}", f"{detail} of '{rows[0].struct}'")]


def lint_rows(rows, unit):
    if not rows:
        return []
    shape = layout_of(single_struct(rows, unit), unit)
    leaves = {leaf.path: leaf for leaf in shape.leaves}
    findings = [finding for row in rows for finding in lint_row(row, leaves, unit)]
    return findings + order_findings(rows, shape.leaves, unit)


def prefix_findings(unit, index):
    entries = [entry for entry in index.entries.values() if entry.unit is unit]
    if not entries:
        return []
    catalog = index.catalog_in(catalog_directory(unit.path))
    if catalog is None:
        raise InputError(f"{unit.path}: defines entries but its directory defines no catalog")
    prefix = catalog.name.split(".")[-1] + "."
    return [Finding("library-entry-redefined", f"{unit.path}:{entry.line}",
                    f"'{entry.name}' lacks the prefix '{prefix}' of catalog '{catalog.name}'")
            for entry in entries if not entry.name.startswith(prefix)]


def system_entry(value):
    """One entry of an application's `systems`: "systems/<dir>" names the system <dir>; a table
    {name = "<name>", root = "systems/<dir>"} names it <name>. Returns (root, name)."""
    if isinstance(value, str):
        root, name = value, value.rsplit("/", 1)[-1]
    elif isinstance(value, dict) and set(value) == {"name", "root"}:
        root, name = value["root"], value["name"]
    else:
        raise InputError(f"{SCOPE_FILE}: a system is \"systems/<dir>\" or "
                         f"{{ name = \"<name>\", root = \"systems/<dir>\" }}")
    if not isinstance(root, str) or not SYSTEM_ROOT.fullmatch(root) or not isinstance(name, str) or \
            not SYSTEM_NAME.fullmatch(name):
        raise InputError(f"{SCOPE_FILE}: system '{name}' at '{root}': a root is systems/<word>, a name one word")
    return root, name


def system_names(applications):
    """The name of every system root the applications list; one root with two names or two roots with one name is
    an error of the scope file."""
    names = {}
    for application in applications:
        systems = application.get("systems") if isinstance(application, dict) else None
        if not isinstance(systems, list):
            raise InputError(f"{SCOPE_FILE}: an application's 'systems' must be a list")
        for root, name in (system_entry(value) for value in systems):
            if names.get(root, name) != name or any(other != root and known == name for other, known in names.items()):
                raise InputError(f"{SCOPE_FILE}: system '{name}' at '{root}' clashes with an earlier root or name")
            names[root] = name
    return names


def load_system_names(root):
    text = ascii_text(read_bytes(os.path.join(root, SCOPE_FILE)), SCOPE_FILE)
    try:
        applications = tomllib.loads(text).get("application", [])
    except tomllib.TOMLDecodeError as error:
        raise InputError(f"{SCOPE_FILE}: {error}") from error
    if not isinstance(applications, list):
        raise InputError(f"{SCOPE_FILE}: 'application' must be an array of tables")
    return system_names(applications)


def path_name(directory, names):
    """The name a catalog's directory gives it: <system>.<B> under systems/<dir>/<B>/catalog and <system>.foreign
    under systems/<dir>/foreign, <system> being the name the scope file gives systems/<dir>; <L> under
    lib/mod/<L>/catalog; None for any other directory, the runtime's included. A system root the scope file does
    not list raises KeyError."""
    parts = directory.split("/")
    if len(parts) == 4 and parts[0] == "systems" and parts[3] == "catalog":
        return f"{names['/'.join(parts[:2])]}.{parts[2]}"
    if len(parts) == 3 and parts[0] == "systems" and parts[2] == "foreign":
        return f"{names['/'.join(parts[:2])]}.foreign"
    if len(parts) == 4 and parts[:2] == ["lib", "mod"] and parts[3] == "catalog":
        return parts[2]
    return None


def name_finding(catalog, names):
    where = f"{catalog.unit.path}:{catalog.line}"
    try:
        wanted = path_name(catalog.directory, names)
    except KeyError:
        return Finding("catalog-outside-system", where, f"catalog '{catalog.name}' lies under a system root that no "
                       f"application of {SCOPE_FILE} lists")
    if wanted is None or catalog.name == wanted:
        return None
    return Finding("catalog-name-path", where, f"catalog '{catalog.name}' in {catalog.directory} must be named "
                   f"'{wanted}'")


def clock_finding(catalog):
    """clock-library-elsewhere (P726): evwire knows the wake as the entry `clock.wake` of the library named `clock`, so
    only lib/mod/clock/catalog may define a catalog of that name."""
    if catalog.name != CLOCK_LIBRARY or catalog.directory == CLOCK_DIRECTORY:
        return None
    return Finding("clock-library-elsewhere", f"{catalog.unit.path}:{catalog.line}", f"a catalog named '{CLOCK_LIBRARY}' "
                   f"in {catalog.directory}; only {CLOCK_DIRECTORY} may define it")


def name_findings(index, root):
    """catalog-name-path (section 7.3, revision 5): a catalog's name follows the directory it lives in, and the
    system word the name the scope file gives that system's root; clock-library-elsewhere."""
    names = load_system_names(root) if any(catalog.directory.startswith("systems/") for catalog in index.catalogs) \
        else {}
    findings = (name_finding(catalog, names) for catalog in index.catalogs)
    return [finding for finding in findings if finding] + [finding for finding in map(clock_finding, index.catalogs)
                                                           if finding]


def lint_findings(index, root):
    findings = name_findings(index, root)
    for unit in index.units:
        for rows in unit.arrays.values():
            findings += lint_rows(rows, unit)
        findings += prefix_findings(unit, index)
    return findings


def run_lint(root):
    index = build_index(root)
    findings, arrays = lint_findings(index, root), sum(len(unit.arrays) for unit in index.units)
    if not index.units:
        return findings, "evlock lint: found no catalog sources; nothing checked"
    return findings, (f"evlock lint: {arrays} field arrays and {len(index.entries)} entries in "
                      f"{len(index.units)} catalog sources checked, {len(findings)} findings")


def target_catalog(root, index, target):
    """The catalog that `target` names: its directory, or the source that defines it, relative to the root."""
    path = os.path.normpath(os.path.relpath(target, os.path.abspath(root)) if os.path.isabs(target) else target)
    if path in (".", "..") or path.startswith("../"):
        raise InputError(f"{target}: not a catalog source or directory inside the root")
    if os.path.isdir(os.path.join(root, path)):
        catalog = index.catalog_in(path)
    else:
        catalog = next((found for found in index.catalogs if found.unit.path == path), None)
    if catalog is None:
        raise InputError(f"{target}: neither a catalog directory nor the source that defines a catalog")
    return catalog


def resolved(model, locks):
    """A listed library or foreign entry as its owner's lock has it, the line `check` compares with (sections 3.3,
    6.3); an owner lock that is a link, lacks the entry or disagrees with the owner's source is an error."""
    if model.owner is None:
        return model
    path = locks.path_in(model.owner)
    if locks.link(model.owner):
        raise InputError(f"{path}: a symbolic link; '{model.name}' cannot be resolved")
    owner = locks.entry(model.owner, model.name)
    if owner is None:
        raise InputError(f"{path}: has no line for '{model.name}'; write that lock first")
    if (owner.digest, owner.ranges) != (model.digest, model.ranges):
        raise InputError(f"{path}: its lines for '{model.name}' do not match its source; write that lock first")
    return Model(owner.name, owner.digest, owner.ranges, model.owner)


def lock_text(catalog, models):
    """The canonical lock of section 3.3: the first line, each entry line followed by its range lines (bounded
    fixed fields, then bounded tail record fields, in field order) and the head line, each ending in a newline."""
    lines = [f"lock 1 {catalog.name} {scope_word(catalog.scope)}"]
    for position, model in enumerate(models):
        lines += [entry_line(position, model)] + [range_line(item) for item in model.ranges]
    lines.append(f"head {len(models)} {chain_head(catalog.name, [model.digest for model in models])}")
    return "\n".join(lines) + "\n"


def checked_text(catalog, models, locks):
    """The lock text, read back by `check`'s parser and line checks; a finding there is a fault of this tool."""
    text = lock_text(catalog, [resolved(model, locks) for model in models])
    lock = parse_lock(text.encode("ascii"), f"<lock of {catalog.name}>")
    findings = [entry_finding(entry, models, lock.path, locks) for entry in lock.entries]
    findings = [finding for finding in findings + [end_finding(catalog, models, lock)] if finding]
    if findings:
        raise InputError(f"{findings[0].where}: the written lock fails check: {findings[0].name}; nothing printed")
    return text


def run_write(root, target):
    """Findings, the lock text (None with findings) and a summary for the catalog `target` names."""
    index = build_index(root)
    catalog = target_catalog(root, index, target)
    findings = [finding for finding in lint_findings(index, root)
                if catalog_directory(finding.where.split(":")[0]) == catalog.directory]
    if findings:
        return findings, None, f"evlock write: {catalog.name}: {len(findings)} lint findings; nothing printed"
    models = catalog_models(catalog, index)
    text = checked_text(catalog, models, Locks(root))
    return [], text, f"evlock write: printed the lock of {catalog.name} with {len(models)} entries; wrote no file"


def git_output(root, arguments):
    try:
        result = subprocess.run(["git", "-C", root] + arguments, capture_output=True, check=False)
    except OSError as error:
        raise InputError(f"cannot run git: {error.strerror}") from error
    if result.returncode != 0:
        message = result.stderr.decode("utf-8", "replace").strip()
        raise InputError(f"git {' '.join(arguments)} failed: {message or 'exit ' + str(result.returncode)}")
    return result.stdout


def base_entries(root, commit):
    """Every file of a commit as (path, mode); a mode 120000 is a symbolic link, whose blob is its target path."""
    entries = []
    for item in git_output(root, ["ls-tree", "-r", "-z", commit]).split(b"\0"):
        if item:
            head, _, name = item.partition(b"\t")
            entries.append((name.decode("utf-8", "surrogateescape"), head.split(b" ")[0].decode("ascii")))
    return entries


def base_lock_paths(root, commit):
    """The catalog locks of the base commit with their modes; fixtures under tests/ are no catalog's lock."""
    return [(name, mode) for name, mode in base_entries(root, commit) if catalog_lock(name)]


def range_growth(old, new, path):
    """Ranges may only widen (ruling M3): no new bound, no higher low, no lower high."""
    before = {(kind, name): (low, high) for kind, name, low, high in old.ranges}
    found = []
    for kind, name, low, high in new.ranges:
        where = f"{path}:{new.line}"
        if (kind, name) not in before:
            found.append(Finding("range-tightened", where, f"{new.name}: {kind} '{name}' is newly bounded"))
        elif low > before[(kind, name)][0] or high < before[(kind, name)][1]:
            found.append(Finding("range-tightened", where, f"{new.name}: {kind} '{name}' narrowed from "
                                 f"{before[(kind, name)][0]}..{before[(kind, name)][1]} to {low}..{high}"))
    return found


def compare_growth(base, current):
    if (base.name, base.scope) != (current.name, current.scope):
        return [Finding("lock-not-extending-base", f"{current.path}:1", "the first line changed")]
    findings = []
    for old in base.entries:
        new = current.entries[old.index] if old.index < len(current.entries) else None
        if new is None or (new.name, new.digest) != (old.name, old.digest):
            where = f"{current.path}:{new.line if new else current.head_line}"
            findings.append(Finding("lock-not-extending-base", where,
                                    f"base line '{old.index} {old.name} {old.digest}' is not kept in place"))
        else:
            findings += range_growth(old, new, current.path)
    return findings


def grow_one(root, commit, path, mode):
    shown = f"{commit[:12]}:{path}"
    if mode == "120000":
        return [link_finding(shown, shown)]
    base = parse_lock(git_output(root, ["cat-file", "blob", f"{commit}:{path}"]), shown)
    if not os.path.lexists(os.path.join(root, path)):
        return [Finding("lock-not-extending-base", path, "the lock file of the base commit was removed")]
    if os.path.islink(os.path.join(root, path)):
        return [link_finding(path, path)]
    return compare_growth(base, parse_lock(read_bytes(os.path.join(root, path)), path))


def run_grows(root, base):
    revision = git_output(root, ["rev-parse", "--verify", "--quiet", "--end-of-options", base + "^{commit}"])
    commit = revision.decode("ascii").strip()
    findings, paths = [], base_lock_paths(root, commit)
    for path, mode in paths:
        findings += grow_one(root, commit, path, mode)
    if not paths:
        return findings, f"evlock grows: base {base} ({commit[:12]}) has no catalog lock files; nothing compared"
    return findings, (f"evlock grows: {len(paths)} catalog lock files of base {base} ({commit[:12]}) compared "
                      f"(*.lock under tests/ are fixtures), {len(findings)} findings")


def arguments(argv):
    parser = argparse.ArgumentParser(prog="evlock.py", description="Catalog lock check (runtime.md 7.3).")
    parser.add_argument("--root", default=".", help="the repository tree to check (default: .)")
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("lint", help="descriptor rows against the structs")
    commands.add_parser("check", help="hashes and range lines against the lock files")
    commands.add_parser("grows", help="lock files against those of a base revision").add_argument("base")
    write = commands.add_parser("write", help="print the lock that check accepts for one catalog; writes no file",
                                description="Prints to standard output the lock file that 'check' accepts for one "
                                "catalog, byte for byte. It never writes or changes a file: redirect the output into "
                                "the catalog's lock and commit it; 'grows' still compares that lock with the base, so a "
                                "changed, removed or reordered entry or a tightened range is still refused. A catalog "
                                "source with lint findings, or a listed library or foreign entry whose owner's lock "
                                "does not resolve it, prints nothing.")
    write.add_argument("target", help="the catalog's directory or the source that defines it, relative to --root")
    return parser.parse_args(argv)


def run(options):
    if options.command == "lint":
        return run_lint(options.root)
    if options.command == "check":
        return run_check(options.root)
    return run_grows(options.root, options.base)


def report(findings, summary, stream):
    for finding in findings:
        print(f"{finding.name} {finding.where}: {finding.detail}", file=stream)
    print(summary, file=stream)
    return EXIT_FINDINGS if findings else EXIT_CLEAN


def write_lock(options):
    """Only the lock text goes to standard output, and only once all of it is built and checked."""
    findings, text, summary = run_write(options.root, options.target)
    if text is not None:
        sys.stdout.write(text)
    return report(findings, summary, sys.stderr)


def main(argv=None):
    options = arguments(argv)
    try:
        if options.command == "write":
            return write_lock(options)
        findings, summary = run(options)
    except InputError as error:
        print(f"evlock {options.command}: error: {error}", file=sys.stderr)
        return EXIT_ERROR
    return report(findings, summary, sys.stdout)


if __name__ == "__main__":
    sys.exit(main())

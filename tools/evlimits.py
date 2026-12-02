#!/usr/bin/env python3
"""Size and style limits of plan/wave5.md section 2 on every C file under the checked paths of tools/evscopes.toml.

The measures are those of gate/docs/structure.md, read from a C lexer and parser instead of the clang AST: a body
runs from the line of its `{` to the line of its `}`; statements are the block items of every compound statement
plus every body of a control statement or label that is not a compound statement; nesting counts control
statements (`else if` stays flat) and bare blocks, the body being depth 0; cyclomatic is 1 plus each
`if for while do case ?: && || goto`; a `...` is one parameter.

A file under both a checked and an exempt path of [limits] is placed by the longer path. A [[limits.allow]] entry
raises one measure's limit for one function of one file to its `allowed` value; an entry that no checked function
needs is `allow-stale`, and every run prints how many entries are in use.

Exit 0: everything named in the summary line was checked and nothing was found.
Exit 1: findings, one line each: `<finding> <file>:<line>: <detail>`.
Exit 2: a scope file or C file the tool cannot read or parse, a bad base revision or bad usage. It never passes.
"""

import argparse
import collections
import os
import re
import sys
import tomllib

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import evlock  # noqa: E402
from evlock import Finding, InputError  # noqa: E402

SCOPE_FILE = "tools/evscopes.toml"
CTEST_HEADER = "gate/ctest/ctest.h"
PATH_ENTRY = re.compile(r"[a-z0-9_]+(?:/[a-z0-9_]+)*")

Limits = collections.namedtuple("Limits", "body_lines statements params nesting cyclomatic file_lines line_length")
PRODUCT_LIMITS = Limits(body_lines=20, statements=20, params=4, nesting=3, cyclomatic=10, file_lines=500,
                        line_length=160)
TEST_LIMITS = PRODUCT_LIMITS._replace(body_lines=30, statements=30)
MEASURES = (("function-length", "body_lines", "body lines"), ("statement-count", "statements", "statements"),
            ("parameter-count", "params", "parameters"), ("nesting-depth", "nesting", "nesting depth"),
            ("cyclomatic-complexity", "cyclomatic", "cyclomatic complexity"))

IDENTIFIER = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
PP_NUMBER = re.compile(r"\.?[0-9](?:[eEpP][+-]|[A-Za-z0-9_.])*")
LITERAL_START = re.compile(r"(?:u8|[LuU])?[\"']")
PUNCTUATORS = sorted("%:%: ... <<= >>= -> ++ -- << >> <= >= == != && || *= /= %= += -= &= ^= |= ## <: :> <% %> %: "
                     "[ ] ( ) { } . & * + - ~ ! / % < > ^ | ? : ; = , #".split(), key=len, reverse=True)
DIGRAPHS = {"<:": "[", ":>": "]", "<%": "{", "%>": "}", "%:": "#", "%:%:": "##"}

END = "end"
OPENERS = {"(": ")", "[": "]", "{": "}"}
CLOSERS = frozenset(OPENERS.values())
STORAGE = frozenset("typedef extern static _Thread_local thread_local auto register inline _Noreturn noreturn".split())
QUALIFIERS = frozenset("const volatile restrict _Atomic".split())
TYPE_WORDS = frozenset("void char short int long float double signed unsigned _Bool _Complex".split())
TAGS = frozenset(("struct", "union", "enum"))
GROUPS = frozenset(("_Alignas", "alignas", "__attribute__"))
STATEMENT_WORDS = frozenset("if else while do for switch case default break continue return goto".split())
EXPRESSION_WORDS = frozenset(("sizeof", "_Alignof", "alignof", "_Generic"))
STATIC_ASSERTS = frozenset(("_Static_assert", "static_assert"))
KEYWORDS = STORAGE | QUALIFIERS | TYPE_WORDS | TAGS | GROUPS | STATEMENT_WORDS | EXPRESSION_WORDS | STATIC_ASSERTS
DECISIONS = frozenset(("if", "for", "while", "case", "goto", "&&", "||", "?"))
POINTER_FOLLOW = frozenset(("=", ";", ",", "["))
SCOPE_ROLES = {"file": "variable", "block": "local", "member": "field"}

Token = collections.namedtuple("Token", "kind text line spaced")
Comment = collections.namedtuple("Comment", "line form")
Directive = collections.namedtuple("Directive", "line name words")
Declarator = collections.namedtuple("Declarator", "name line params")
Name = collections.namedtuple("Name", "text line role owner position")
Function = collections.namedtuple("Function", "name line params body_lines statements nesting cyclomatic")
Scope = collections.namedtuple("Scope", "checked exempt allows")
Allow = collections.namedtuple("Allow", "file function measure allowed reason")
ALLOW_KEYS = Allow._fields
ALLOW_FILE = re.compile(r"[a-z0-9_]+(?:/[a-z0-9_]+)*\.[ch]")
Macro = collections.namedtuple("Macro", "decisions functions")


class Lexer:
    """Tokens, comments and preprocessor lines of one C file. A line splice is read inside a preprocessor line or a
    comment only; a splice anywhere else, and every character that is not C, stops the tool."""

    def __init__(self, text, path):
        self.text, self.path, self.position, self.line = text, path, 0, 1
        self.spaced, self.line_start, self.open = True, True, None
        self.tokens, self.comments, self.directives = [], [], []

    def fail(self, detail):
        raise InputError(f"{self.path}:{self.line}: cannot parse: {detail}")

    def run(self):
        while self.position < len(self.text):
            self.step()
        self.close_directive()
        return self

    def step(self):
        text, at = self.text, self.position
        if text.startswith("\\\n", at):
            self.splice()
        elif text[at] == "\n":
            self.close_directive()
            self.advance(1, 1)
            self.line_start = True
        elif text[at] in " \t\r\f\v":
            self.advance(1)
        elif text.startswith("//", at):
            self.line_comment()
        elif text.startswith("/*", at):
            self.block_comment()
        else:
            self.token()

    def advance(self, count, newlines=0):
        self.position += count
        self.line += newlines
        self.spaced = True

    def splice(self):
        if self.open is None:
            self.fail("a line continues with '\\' outside a preprocessor line")
        self.advance(2, 1)

    def line_comment(self):
        self.comments.append(Comment(self.line, "//"))
        end = self.position
        while end < len(self.text) and self.text[end] != "\n":
            end += 2 if self.text.startswith("\\\n", end) else 1
        self.advance(end - self.position, self.text.count("\\\n", self.position, end))

    def block_comment(self):
        end = self.text.find("*/", self.position + 2)
        if end < 0:
            self.fail("a /* comment is never closed")
        self.comments.append(Comment(self.line, "/* */"))
        self.advance(end + 2 - self.position, self.text.count("\n", self.position, end))

    def token(self):
        text, at = self.text, self.position
        start = LITERAL_START.match(text, at)
        if start:
            return self.literal(start.end() - 1)
        for kind, pattern in (("name", IDENTIFIER), ("number", PP_NUMBER)):
            found = pattern.match(text, at)
            if found:
                return self.emit(kind, found.group(0), found.end())
        mark = next((item for item in PUNCTUATORS if text.startswith(item, at)), None)
        if mark is None:
            self.fail(f"the character {text[at]!r} is not C")
        return self.emit("punct", DIGRAPHS.get(mark, mark), at + len(mark))

    def literal(self, quote_at):
        quote, end = self.text[quote_at], quote_at + 1
        while end < len(self.text) and self.text[end] not in (quote, "\n"):
            end += 2 if self.text[end] == "\\" else 1
        if end >= len(self.text) or self.text[end] != quote or "\n" in self.text[quote_at:end]:
            self.fail("a string or character literal is not closed on its line")
        if quote == "'" and end == quote_at + 1:
            self.fail("an empty character literal")
        return self.emit("string" if quote == '"' else "char", self.text[self.position:end + 1], end + 1)

    def emit(self, kind, text, end):
        token = Token(kind, text, self.line, self.spaced)
        if text == "#" and self.line_start and self.open is None:
            self.open = Directive(self.line, "", [])
        elif self.open is not None:
            self.open.words.append(token)
        elif text in ("#", "##"):
            self.fail(f"'{text}' outside a preprocessor line")
        else:
            self.tokens.append(token)
        self.position, self.spaced, self.line_start = end, False, False

    def close_directive(self):
        if self.open is not None:
            words = self.open.words
            self.directives.append(Directive(self.open.line, words[0].text if words else "", words[1:]))
            self.open = None


class Measure:
    """The statement count and the deepest nesting of one function body."""

    def __init__(self):
        self.statements, self.nesting = 0, 0

    def reach(self, depth):
        self.nesting = max(self.nesting, depth)


class Reader:
    """A cursor over the tokens of one file."""

    def __init__(self, tokens, path):
        self.tokens, self.path, self.position = tokens, path, 0
        self.end = Token(END, "", tokens[-1].line if tokens else 1, True)

    def peek(self, ahead=0):
        index = self.position + ahead
        return self.tokens[index] if index < len(self.tokens) else self.end

    def text(self, ahead=0):
        return self.peek(ahead).text

    def is_name(self, ahead=0):
        token = self.peek(ahead)
        return token.kind == "name" and token.text not in KEYWORDS

    def fail(self, detail, token=None):
        token = token or self.peek()
        shown = "the end of the file" if token.kind == END else f"'{token.text}'"
        raise InputError(f"{self.path}:{token.line}: cannot parse: {detail}, found {shown}")

    def take(self, wanted=None):
        token = self.peek()
        if token.kind == END or (wanted is not None and token.text != wanted):
            self.fail(f"expected '{wanted}'" if wanted else "the file ends inside a declaration or statement")
        self.position += 1
        return token

    def group(self):
        closers = [OPENERS[self.take().text]]
        while closers:
            token, before = self.take(), self.tokens[self.position - 2]
            if token.text == "{" and before.text == "(":
                self.fail("a statement expression is not C", token)
            if token.text in OPENERS:
                closers.append(OPENERS[token.text])
            elif token.text in CLOSERS and token.text != closers.pop():
                self.fail("unbalanced brackets", token)

    def skip_until(self, stops):
        while self.text() not in stops:
            token = self.peek()
            if token.text in OPENERS:
                self.group()
            elif token.kind == END or token.text in CLOSERS:
                self.fail(f"expected {' or '.join(repr(stop) for stop in sorted(stops))}")
            else:
                self.position += 1

    def skip_word(self):
        self.position += 1
        if self.text() == "(":
            self.group()


class Declarations(Reader):
    """Declarations and declarators: every name a file introduces, and where each function definition starts."""

    def __init__(self, tokens, path, macros):
        super().__init__(tokens, path)
        self.macros, self.names, self.functions, self.typedefs = macros, [], [], set()

    def unit(self):
        while self.peek().kind != END:
            self.external()
        return self

    def external(self):
        if self.text() == ";":
            self.position += 1
        elif self.text() in self.macros and self.text(1) == "(":
            self.macro_definitions()
        elif self.text() in STATIC_ASSERTS:
            self.static_assert()
        else:
            self.declaration("file")

    def macro_definitions(self):
        """A ctest macro used at file scope defines the functions of its expansion, measured at the use: the body
        is the longer of the macro's text and the use (gate/docs/structure.md)."""
        name, start = self.take(), self.position
        self.group()
        site = self.tokens[self.position - 1].line - name.line + 1
        arguments = sum(token.text in DECISIONS for token in self.tokens[start:self.position])
        for function in self.macros[name.text].functions:
            self.functions.append(function._replace(line=name.line, body_lines=max(function.body_lines, site),
                                                    cyclomatic=function.cyclomatic + arguments))
        if self.text() == ";":
            self.position += 1

    def static_assert(self):
        self.position += 1
        if self.text() != "(":
            self.fail("expected '(' after a static assertion")
        self.group()
        self.take(";")

    def declaration(self, scope):
        typedef, first = self.specifiers(), [True]

        def each():
            declarator, is_first = self.declarator(False), first.pop() if first else False
            if is_first and scope == "file" and declarator.params is not None and self.text() == "{":
                self.definition(declarator)
                return False
            self.introduce(declarator, role_of(typedef, declarator, scope))
            if self.text() == "=":
                self.position += 1
                self.skip_until((",", ";"))
            return True
        self.declarators(each)

    def declarators(self, each):
        """Calls `each` per declarator of a list that ends in ';'; `each` says False after a function body."""
        if self.text() == ";":
            self.position += 1
            return
        while each():
            if self.text() != ",":
                self.take(";")
                return
            self.position += 1

    def specifiers(self):
        state = {"typedef": False, "typed": False}
        while self.specifier(state):
            pass
        if not state["typed"]:
            self.fail("expected a type")
        return state["typedef"]

    def specifier(self, state):
        word, kind = self.text(), self.specifier_kind(state)
        if kind is None:
            return False
        if kind == "tag":
            self.tagged()
        elif kind == "group":
            self.skip_word()
        else:
            self.position += 1
        state["typedef"] |= word == "typedef"
        state["typed"] |= kind in ("type", "tag") or word == "_Atomic" and kind == "group"
        return True

    def specifier_kind(self, state):
        word = self.text()
        if word in GROUPS or (word == "_Atomic" and self.text(1) == "("):
            return "group"
        if word in STORAGE or word in QUALIFIERS:
            return "word"
        if word in TAGS:
            return "tag"
        if word in TYPE_WORDS or (not state["typed"] and self.is_name()):
            return "type"
        return None

    def tagged(self):
        keyword = self.take().text
        while self.text() in GROUPS:
            self.skip_word()
        tag = self.take() if self.is_name() else None
        if self.text() != "{":
            if tag is None:
                self.fail(f"expected a tag or a body after '{keyword}'")
            return
        if tag is not None:
            self.names.append(Name(tag.text, tag.line, "tag", None, None))
        if keyword == "enum":
            self.enumerators()
        else:
            self.members()

    def members(self):
        self.take("{")
        while self.text() != "}":
            if self.text() in STATIC_ASSERTS:
                self.static_assert()
            else:
                self.member()
        self.take("}")

    def member(self):
        self.specifiers()

        def each():
            if self.text() != ":":
                self.introduce(self.declarator(False), "field")
            if self.text() == ":":
                self.position += 1
                self.skip_until((",", ";"))
            return True
        self.declarators(each)

    def enumerators(self):
        self.take("{")
        while self.text() != "}":
            if not self.is_name():
                self.fail("expected an enumeration constant")
            token = self.take()
            self.names.append(Name(token.text, token.line, "enum constant", None, None))
            if self.text() == "=":
                self.position += 1
                self.skip_until((",", "}"))
            if self.text() != "}":
                self.take(",")
        self.take("}")

    def declarator(self, abstract):
        while self.text() == "*" or self.text() in QUALIFIERS or self.text() in GROUPS:
            if self.text() in GROUPS:
                self.skip_word()
            else:
                self.position += 1
        if self.text() == "(" and self.nested_ahead(abstract):
            self.position += 1
            inner = self.declarator(abstract)
            self.take(")")
            self.suffixes(None)
            return inner
        token = self.take() if self.is_name() else None
        if token is None and not abstract:
            self.fail("expected a name in a declarator")
        params = self.suffixes(token)
        return Declarator(token.text if token else None, token.line if token else self.peek().line, params)

    def nested_ahead(self, abstract):
        """In a parameter, '(' opens a nested declarator before '*', '(' or a name that is not a known type."""
        if not abstract:
            return True
        return self.text(1) in ("*", "(") or (self.is_name(1) and self.text(1) not in self.typedefs)

    def suffixes(self, token):
        """Array and function suffixes; the parameter count of the list right after the name, or None."""
        params, first = None, True
        while self.text() in ("[", "(") or self.text() in GROUPS:
            if self.text() == "(":
                found = self.parameter_list(token.text if token is not None and first else None)
                params = found if first and token is not None else params
            elif self.text() == "[":
                self.group()
            else:
                self.skip_word()
            first = False
        return params

    def parameter_list(self, owner):
        self.take("(")
        if self.text() == ")" or (self.text() == "void" and self.text(1) == ")"):
            self.position += 1 if self.text() == ")" else 2
            return 0
        count = 0
        while count == 0 or self.text() == ",":
            self.position += 1 if count else 0
            self.parameter(owner, count)
            count += 1
        self.take(")")
        return count

    def parameter(self, owner, index):
        if self.text() == "...":
            self.position += 1
            return
        self.specifiers()
        declarator = self.declarator(True)
        if declarator.name is not None:
            self.names.append(Name(declarator.name, declarator.line, "parameter", owner, index))

    def introduce(self, declarator, role):
        if declarator.name is not None:
            self.names.append(Name(declarator.name, declarator.line, role, None, None))
            if role == "type":
                self.typedefs.add(declarator.name)


def role_of(typedef, declarator, scope):
    if typedef:
        return "type"
    return "function" if declarator.params is not None else SCOPE_ROLES[scope]


class Parser(Declarations):
    """Function bodies, measured as gate/docs/structure.md measures them."""

    def definition(self, declarator):
        self.introduce(declarator, "function")
        start, measure = self.position, Measure()
        self.compound(measure, 0, True)
        body = self.tokens[start:self.position]
        cyclomatic = 1 + sum(self.decisions(token) for token in body)
        self.functions.append(Function(declarator.name, declarator.line, declarator.params,
                                       body[-1].line - body[0].line + 1, measure.statements, measure.nesting,
                                       cyclomatic))

    def decisions(self, token):
        """A decision of the text, and those a ctest macro adds where it is expanded (CHECK's '?:')."""
        return (token.text in DECISIONS) + (self.macros[token.text].decisions if token.text in self.macros else 0)

    def compound(self, measure, depth, transparent):
        here = depth if transparent else depth + 1
        measure.reach(here)
        self.take("{")
        while self.text() != "}":
            measure.statements += 1
            self.block_item(measure, here)
        self.position += 1

    def block_item(self, measure, depth):
        if self.text() in STATIC_ASSERTS:
            self.static_assert()
        elif self.declaration_ahead():
            self.declaration("block")
        else:
            self.statement(measure, depth, False)

    def declaration_ahead(self):
        word = self.text()
        if word in STORAGE or word in QUALIFIERS or word in TYPE_WORDS or word in TAGS or word in GROUPS:
            return True
        if not self.is_name() or self.text(1) == ":":
            return False
        return word in self.typedefs or self.is_name(1) or self.pointer_declaration_ahead()

    def pointer_declaration_ahead(self):
        ahead = 1
        while self.text(ahead) == "*" or self.text(ahead) in QUALIFIERS:
            ahead += 1
        return ahead > 1 and self.is_name(ahead) and self.text(ahead + 1) in POINTER_FOLLOW

    def statement(self, measure, depth, transparent):
        word = self.text()
        if word == "{":
            self.compound(measure, depth, transparent)
        elif word in ("if", "while", "do", "for", "switch"):
            getattr(self, f"control_{word}")(measure, depth)
        elif word in ("case", "default") or (self.is_name() and self.text(1) == ":"):
            self.labeled(measure, depth)
        elif word in ("goto", "break", "continue", "return"):
            self.jump()
        elif word in KEYWORDS and word not in EXPRESSION_WORDS:
            self.fail("a statement cannot start with this word")
        else:
            self.skip_until((";",))
            self.position += 1

    def body(self, measure, depth):
        if self.text() == "{":
            self.compound(measure, depth, True)
        else:
            measure.statements += 1
            self.statement(measure, depth, False)

    def condition(self):
        if self.text() != "(":
            self.fail("expected '('")
        self.group()

    def control_if(self, measure, depth, else_if=False):
        here = depth if else_if else depth + 1
        measure.reach(here)
        self.position += 1
        self.condition()
        self.body(measure, here)
        if self.text() != "else":
            return
        self.position += 1
        if self.text() == "if":
            measure.statements += 1
            self.control_if(measure, here, True)
        else:
            self.body(measure, here)

    def control_while(self, measure, depth):
        measure.reach(depth + 1)
        self.position += 1
        self.condition()
        self.body(measure, depth + 1)

    control_switch = control_while

    def control_do(self, measure, depth):
        measure.reach(depth + 1)
        self.position += 1
        self.body(measure, depth + 1)
        self.take("while")
        self.condition()
        self.take(";")

    def control_for(self, measure, depth):
        measure.reach(depth + 1)
        self.position += 1
        self.take("(")
        if self.declaration_ahead():
            self.declaration("block")
        else:
            self.skip_until((";",))
            self.take(";")
        self.skip_until((";",))
        self.take(";")
        self.skip_until((")",))
        self.take(")")
        self.body(measure, depth + 1)

    def labeled(self, measure, depth):
        word = self.take()
        if word.text == "case":
            self.case_value()
        elif word.text != "default":
            self.names.append(Name(word.text, word.line, "label", None, None))
        self.take(":")
        if self.text() == "}":
            self.fail("a label needs a statement after it")
        if self.text() != "{":
            measure.statements += 1
        self.statement(measure, depth, False)

    def case_value(self):
        pending = 0
        while self.text() != ":" or pending:
            if self.text() in OPENERS:
                self.group()
                continue
            if self.peek().kind == END or self.text() in CLOSERS or self.text() == ";":
                self.fail("expected ':' after a case value")
            pending += {"?": 1, ":": -1}.get(self.text(), 0)
            self.position += 1

    def jump(self):
        word = self.take().text
        if word == "goto":
            if not self.is_name():
                self.fail("expected a label after 'goto'")
            self.position += 1
        if word == "return":
            self.skip_until((";",))
        self.take(";")


def guard_indices(path, lexed):
    """The directives of a header's include guard: `#ifndef G` and `#define G` first, `#endif` last, every token
    between them; an empty set when the header has no such guard."""
    found, tokens = lexed.directives, lexed.tokens
    if not path.endswith(".h") or len(found) < 3:
        return set()
    first, second, last = found[0], found[1], found[-1]
    if first.name != "ifndef" or len(first.words) != 1 or first.words[0].kind != "name":
        return set()
    if second.name != "define" or [word.text for word in second.words] != [first.words[0].text]:
        return set()
    if last.name != "endif" or last.words or (tokens and not second.line < tokens[0].line <= tokens[-1].line <
                                                                 last.line):
        return set()
    return {0, 1, len(found) - 1}


def directive_detail(directive, macros, test):
    if directive.name == "define" and directive.words:
        words = directive.words
        name = words[0].text
        if test and name in macros:
            return f"#define of the ctest macro {name}; a test may only use it"
        shape = "function-like macro" if len(words) > 1 and words[1].text == "(" and not words[1].spaced else "macro"
        return f"#define of the {shape} {name}, which is not the include guard"
    if directive.name == "pragma":
        return "#pragma"
    return f"#{directive.name} is neither an #include nor part of the include guard"


def macro_findings(path, lexed, macros, test):
    guard = guard_indices(path, lexed)
    found = [Finding("macro", f"{path}:{directive.line}", directive_detail(directive, macros, test))
             for index, directive in enumerate(lexed.directives) if directive.name != "include" and index not in guard]
    for token in lexed.tokens:
        if token.text == "_Pragma":
            found.append(Finding("macro", f"{path}:{token.line}", "_Pragma"))
        elif token.text in macros and not test:
            found.append(Finding("macro", f"{path}:{token.line}", f"the ctest macro {token.text} outside a test file"))
    return found


def comment_findings(path, lexed):
    return [Finding("comment", f"{path}:{comment.line}", f"a {comment.form} comment") for comment in lexed.comments]


def text_findings(path, text, limits):
    lines = text.split("\n") if text else []
    if text.endswith("\n"):
        lines.pop()
    widths = [len(line.encode("utf-8")) for line in lines]
    found = [Finding("line-length", f"{path}:{number}", f"{width} bytes, limit {limits.line_length}")
             for number, width in enumerate(widths, 1) if width > limits.line_length]
    if len(lines) > limits.file_lines:
        found.append(Finding("file-length", path, f"{len(lines)} lines, limit {limits.file_lines}"))
    return found


def limits_of(path):
    return TEST_LIMITS if "tests" in path.split("/")[:-1] else PRODUCT_LIMITS


def function_findings(path, functions, allows):
    """A measure above its limit is a finding, unless an allow entry names it and the value stays within it."""
    found, limits = [], limits_of(path)
    for function in functions:
        for finding, field, words in MEASURES:
            value, limit = getattr(function, field), getattr(limits, field)
            allow = allows.get((path, function.name, finding))
            if value > limit and allow is not None:
                allows.used.add(allow)
                limit = allow.allowed
            if value > limit:
                found.append(Finding(finding, f"{path}:{function.line}",
                                     f"{function.name}: {words} {value}, limit {limit}"))
    return found


class Allows(dict):
    """The allow entries by (file, function, measure), and those a function over its limit used on this run."""

    def __init__(self, entries):
        super().__init__(((entry.file, entry.function, entry.measure), entry) for entry in entries)
        self.used = set()

    def stale(self):
        return [Finding("allow-stale", entry.file, f"[[limits.allow]] {entry.function} {entry.measure} "
                        f"{entry.allowed}: no checked function of that name exceeds the limit of that measure")
                for entry in self.values() if entry not in self.used]


def module_of(path):
    directory = os.path.dirname(path)
    return os.path.dirname(directory) if os.path.basename(directory) in ("src", "tests") else directory


def quoted_includes(lexed):
    return [directive.words[0].text[1:-1] for directive in lexed.directives
            if directive.name == "include" and len(directive.words) == 1 and directive.words[0].kind == "string"
            and directive.words[0].text.startswith('"')]


def foreign_headers(root, path, lexed):
    """The headers a file includes by a quoted name, found in the tree, that belong to another module."""
    found = []
    for include in quoted_includes(lexed):
        for candidate in (include, os.path.join(os.path.dirname(path), include)):
            relative = os.path.normpath(candidate)
            if relative.split(os.sep)[0] != ".." and os.path.isfile(os.path.join(root, relative)) and \
                    module_of(relative) != module_of(path):
                found.append(relative)
    return found


def short_name_findings(context, path, lexed, parsed):
    found = []
    for name in parsed.names:
        if len(name.text) > 2 or fixed_elsewhere(context, path, lexed, name):
            continue
        owner = f" of {name.owner}" if name.owner else ""
        found.append(Finding("short-name", f"{path}:{name.line}", f"{name.role} '{name.text}'{owner}"))
    return found


def fixed_elsewhere(context, path, lexed, name):
    """A parameter name is fixed when a header of another module declares the same function with that name in
    that place."""
    if name.role != "parameter" or name.owner is None:
        return False
    wanted = (name.owner, name.position, name.text)
    return any(wanted in context.fixed_names(header) for header in foreign_headers(context.root, path, lexed))


class Context:
    """The tree being checked: the ctest macro names and the parameter names fixed by other modules' headers."""

    def __init__(self, root, macros, allows):
        self.root, self.macros, self.fixed, self.functions, self.tests = root, macros, {}, 0, 0
        self.allows = allows

    def parse(self, path):
        text = utf8_text(evlock.read_bytes(os.path.join(self.root, path)), path)
        lexed = Lexer(text, path).run()
        try:
            return text, lexed, Parser(lexed.tokens, path, self.macros).unit()
        except RecursionError as error:
            raise InputError(f"{path}: cannot parse: declarations or statements nested too deeply") from error

    def fixed_names(self, header):
        if header not in self.fixed:
            names = self.parse(header)[2].names
            self.fixed[header] = {(name.owner, name.position, name.text) for name in names if name.owner}
        return self.fixed[header]

    def check(self, path):
        text, lexed, parsed = self.parse(path)
        test = "tests" in path.split("/")[:-1]
        self.functions += len(parsed.functions)
        self.tests += test
        found = text_findings(path, text, limits_of(path)) + comment_findings(path, lexed)
        found += macro_findings(path, lexed, self.macros, test) + function_findings(path, parsed.functions,
                                                                                    self.allows)
        found += short_name_findings(self, path, lexed, parsed)
        return sorted(found, key=lambda finding: (int(finding.where.partition(":")[2] or 0), finding.name))


def utf8_text(data, path):
    try:
        return data.decode("utf-8")
    except UnicodeDecodeError as error:
        raise InputError(f"{path}: not UTF-8 text") from error


def macro_of(directive):
    """What a use of a macro adds: the decisions of its replacement, and the functions it defines if the
    replacement is a function definition."""
    words = directive.words[1:]
    if words and words[0].text == "(" and not words[0].spaced:
        words = words[[word.text for word in words].index(")") + 1:]
    try:
        functions = Parser(words, CTEST_HEADER, {}).unit().functions
    except InputError:
        functions = []
    return Macro(sum(word.text in DECISIONS for word in words), functions)


def ctest_macros(root):
    text = utf8_text(evlock.read_bytes(os.path.join(root, CTEST_HEADER)), CTEST_HEADER)
    lexed = Lexer(text, CTEST_HEADER).run()
    guard = guard_indices(CTEST_HEADER, lexed)
    macros = {directive.words[0].text: macro_of(directive) for index, directive in enumerate(lexed.directives)
              if directive.name == "define" and directive.words and index not in guard}
    if not macros:
        raise InputError(f"{CTEST_HEADER}: defines no macro, so the ctest macros are unknown")
    return macros


def path_list(table, key):
    value = table[key]
    if not isinstance(value, list) or not all(isinstance(item, str) and PATH_ENTRY.fullmatch(item) for item in value):
        raise InputError(f"{SCOPE_FILE}: [limits] {key} must be a list of paths of the form {PATH_ENTRY.pattern}")
    if len(set(value)) != len(value):
        raise InputError(f"{SCOPE_FILE}: [limits] {key} lists a path twice")
    return value


def allow_entry(value, measures):
    """One [[limits.allow]] entry: a function whose signature or shape an interface it does not own fixes."""
    if not isinstance(value, dict) or set(value) != set(ALLOW_KEYS):
        raise InputError(f"{SCOPE_FILE}: a [[limits.allow]] entry needs exactly the keys {', '.join(ALLOW_KEYS)}")
    entry = Allow(*(value[key] for key in ALLOW_KEYS))
    if not isinstance(entry.file, str) or not ALLOW_FILE.fullmatch(entry.file) or \
            not isinstance(entry.function, str) or not IDENTIFIER.fullmatch(entry.function):
        raise InputError(f"{SCOPE_FILE}: [[limits.allow]] needs a C file path and a function name: {value}")
    if not isinstance(entry.measure, str) or entry.measure not in measures or not isinstance(entry.reason, str) or \
            not entry.reason.strip():
        raise InputError(f"{SCOPE_FILE}: [[limits.allow]] for {entry.function} needs a measure of "
                         f"{', '.join(measures)} and a reason")
    limit = getattr(limits_of(entry.file), measures[entry.measure])
    if type(entry.allowed) is not int or entry.allowed <= limit:
        raise InputError(f"{SCOPE_FILE}: [[limits.allow]] for {entry.function}: allowed must be an integer above "
                         f"the limit {limit}")
    return entry


def allow_entries(table):
    value = table.get("allow", [])
    if not isinstance(value, list):
        raise InputError(f"{SCOPE_FILE}: [limits] allow must be an array of tables, [[limits.allow]]")
    measures = {finding: field for finding, field, _ in MEASURES}
    entries = [allow_entry(item, measures) for item in value]
    keys = [(entry.file, entry.function, entry.measure) for entry in entries]
    if len(set(keys)) != len(keys):
        raise InputError(f"{SCOPE_FILE}: [[limits.allow]] names one file, function and measure twice")
    return entries


def load_scope(root):
    text = evlock.ascii_text(evlock.read_bytes(os.path.join(root, SCOPE_FILE)), SCOPE_FILE)
    try:
        table = tomllib.loads(text).get("limits")
    except tomllib.TOMLDecodeError as error:
        raise InputError(f"{SCOPE_FILE}: {error}") from error
    if not isinstance(table, dict) or not {"checked", "exempt"} <= set(table) <= {"checked", "exempt", "allow"}:
        raise InputError(f"{SCOPE_FILE}: needs a [limits] table with the lists 'checked' and 'exempt' and, at most, "
                         f"[[limits.allow]] entries")
    scope = Scope(path_list(table, "checked"), path_list(table, "exempt"), allow_entries(table))
    if not scope.checked:
        raise InputError(f"{SCOPE_FILE}: [limits] checked is empty, so nothing would be checked")
    both = sorted(set(scope.checked) & set(scope.exempt))
    if both:
        raise InputError(f"{SCOPE_FILE}: [limits] '{both[0]}' is both checked and exempt")
    return scope


def under(path, prefix):
    """A prefix matches whole path parts: lib/rt/ev covers lib/rt/ev/x.c, never lib/rt/evcat/x.c."""
    return path == prefix or path.startswith(prefix + "/")


def place_of(path, scope):
    """The longest matching prefix decides, so a checked library inside an exempt tier is checked, and the reverse."""
    matches = [(len(prefix), place) for place, prefixes in (("checked", scope.checked), ("exempt", scope.exempt))
               for prefix in prefixes if under(path, prefix)]
    return max(matches)[1] if matches else None


def git_names(root, arguments):
    listing = evlock.git_output(root, arguments).split(b"\0")
    return {name.decode("utf-8", "surrogateescape") for name in listing if name}


def tree_files(root):
    """The C files of the work tree that git tracks or would track: tracked, and new files not ignored."""
    names = git_names(root, ["ls-files", "-z", "--cached", "--others", "--exclude-standard"])
    return sorted(name for name in names if name.endswith((".c", ".h")) and os.path.isfile(os.path.join(root, name)))


def base_files(root, base):
    revision = evlock.git_output(root, ["rev-parse", "--verify", "--quiet", "--end-of-options", base + "^{commit}"])
    commit = revision.decode("ascii").strip()
    return git_names(root, ["ls-tree", "-r", "-z", "--name-only", commit])


def run(root, base):
    scope = load_scope(root)
    context, old = Context(root, ctest_macros(root), Allows(scope.allows)), base_files(root, base)
    findings, counts = [], collections.Counter()
    for path in tree_files(root):
        place = place_of(path, scope)
        counts[place or ("unscoped" if path in old else "added")] += 1
        if place == "checked":
            findings += context.check(path)
        elif place is None and path not in old:
            findings.append(Finding("file-without-limits-scope", path, f"added since {base} and under no checked "
                                    f"or exempt path of [limits] in {SCOPE_FILE}"))
    findings += context.allows.stale()
    summary = (f"evlimits: {counts['checked']} files under checked paths ({context.tests} in tests/) with "
               f"{context.functions} function definitions checked; {counts['exempt']} files under exempt paths and "
               f"{counts['unscoped']} unscoped files of base {base} not checked; {len(context.allows.used)} of "
               f"{len(scope.allows)} allow entries in use; {len(findings)} findings")
    return findings, summary


def main(argv=None):
    parser = argparse.ArgumentParser(prog="evlimits.py", description="Size and style limits (plan/wave5.md 2).")
    parser.add_argument("--root", default=".", help="the repository work tree to check (default: .)")
    parser.add_argument("base", help="the base revision: a C file added since it must lie in [limits]")
    options = parser.parse_args(argv)
    try:
        findings, summary = run(options.root, options.base)
    except InputError as error:
        print(f"evlimits: error: {error}", file=sys.stderr)
        return evlock.EXIT_ERROR
    for finding in findings:
        print(f"{finding.name} {finding.where}: {finding.detail}")
    print(summary)
    return evlock.EXIT_FINDINGS if findings else evlock.EXIT_CLEAN


if __name__ == "__main__":
    sys.exit(main())

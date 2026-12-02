"""Fixture trees for the tool tests.

`fixtures/demo` is the sample of plan/wave5/runtime.md section 4 (catalogs, locks, glue, BUCK files) plus the
nested probe of section 3.3 and driver, edge, view and runtime packages. Its systems lie in systems/tally and
systems/kiosk, not systems/demo_tally and systems/demo_kiosk as in section 4, because `catalog-name-path` (7.3)
ties the catalog names tally.counts, kiosk.desk and kiosk.foreign to those directories. Its BUCK files are stored
as `BUCK.fixture` so that Buck2 never loads them; `Tree` copies the fixture into a scratch directory (under
$TMPDIR), renames them to `BUCK` and applies one case's edits there.
"""

import contextlib
import io
import os
import shutil
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
TESTS = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(TESTS)
REPOSITORY = os.path.dirname(TOOLS)
FIXTURES = os.path.join(TESTS, "fixtures")
sys.path.insert(0, TOOLS)

import evborders  # noqa: E402
import evlock  # noqa: E402

GIT_ENVIRONMENT = {"GIT_CONFIG_GLOBAL": os.devnull, "GIT_CONFIG_NOSYSTEM": "1", "GIT_AUTHOR_NAME": "fixture",
                   "GIT_AUTHOR_EMAIL": "fixture@example.invalid", "GIT_COMMITTER_NAME": "fixture",
                   "GIT_COMMITTER_EMAIL": "fixture@example.invalid"}


def git(root, *arguments):
    environment = dict(os.environ, **GIT_ENVIRONMENT)
    subprocess.run(["git", "-C", root] + list(arguments), check=True, capture_output=True, env=environment)


class Tree:
    """A scratch copy of a fixture tree that one test edits."""

    def __init__(self, scratch, fixture="demo"):
        self.root = os.path.join(scratch, "tree")
        shutil.copytree(os.path.join(FIXTURES, fixture), self.root)
        for directory, _, files in os.walk(self.root):
            if "BUCK.fixture" in files:
                os.rename(os.path.join(directory, "BUCK.fixture"), os.path.join(directory, "BUCK"))

    def path(self, relative):
        return os.path.join(self.root, relative)

    def read(self, relative):
        with open(self.path(relative), encoding="utf-8") as handle:
            return handle.read()

    def write(self, relative, text):
        os.makedirs(os.path.dirname(self.path(relative)), exist_ok=True)
        with open(self.path(relative), "w", encoding="utf-8", newline="") as handle:
            handle.write(text)

    def edit(self, relative, old, new):
        text = self.read(relative)
        if text.count(old) != 1:
            raise AssertionError(f"{relative}: the edit text occurs {text.count(old)} times: {old!r}")
        self.write(relative, text.replace(old, new))

    def remove(self, relative):
        os.remove(self.path(relative))

    def copy(self, source, relative):
        """Writes `relative` as a regular file with the text of `source`, replacing a link there."""
        text = self.read(source)
        if os.path.lexists(self.path(relative)):
            os.remove(self.path(relative))
        self.write(relative, text)

    def link(self, relative, target):
        """Replaces `relative` by a symbolic link to `target`, a path relative to the link's directory."""
        if os.path.lexists(self.path(relative)):
            os.remove(self.path(relative))
        os.makedirs(os.path.dirname(self.path(relative)), exist_ok=True)
        os.symlink(target, self.path(relative))

    def commit(self):
        git(self.root, "init", "-q", "-b", "base")
        git(self.root, "add", "-A")
        git(self.root, "commit", "-q", "-m", "base")

    def apply(self, edits):
        for edit in edits:
            if edit[0] == "edit":
                self.edit(*edit[1:])
            elif edit[0] == "write":
                self.write(*edit[1:])
            elif edit[0] == "rmtree":
                shutil.rmtree(self.path(edit[1]))
            elif edit[0] == "move":
                os.makedirs(os.path.dirname(self.path(edit[2])), exist_ok=True)
                shutil.move(self.path(edit[1]), self.path(edit[2]))
            elif edit[0] == "copy":
                self.copy(*edit[1:])
            elif edit[0] == "link":
                self.link(*edit[1:])
            else:
                self.remove(edit[1])


@contextlib.contextmanager
def tree(edits=(), committed=False, base=()):
    """A fixture tree with `edits` applied; with `committed`, the tree with only `base` applied is the commit
    `base`."""
    with tempfile.TemporaryDirectory(prefix="t522-") as scratch:
        built = Tree(scratch)
        built.apply(base)
        if committed:
            built.commit()
        built.apply(edits)
        yield built


def run_main(main, arguments):
    """Runs a tool's main() and returns its exit code and its standard output."""
    output, errors = io.StringIO(), io.StringIO()
    with contextlib.redirect_stdout(output), contextlib.redirect_stderr(errors):
        code = main(arguments)
    return code, output.getvalue() + errors.getvalue()


def names(findings):
    return {finding.name for finding in findings}

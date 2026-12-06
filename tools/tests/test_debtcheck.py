"""Tests of tools/debtcheck.sh: the packages a change touches, the exit codes, and the ratchet itself on a scratch package in
a temporary git repository (never in the real tree). The ratchet tests need the gate's debt tool and pinned toolchain at the
paths of the environment (defaults: the lead's) and are skipped without them."""

import os
import re
import shutil
import subprocess
import tempfile
import unittest

from fixturetree import GIT_ENVIRONMENT, TOOLS

SCRIPT = os.path.join(TOOLS, "debtcheck.sh")
GATE = os.environ.get("RIGOR_GATE_DIR", "/data/simple-cache/gate-debt")
CLANG = os.environ.get("RIGOR_CLANG", "/data/simple-cache/gate-tc/llvm/bin/clang-19")
SYSROOT = os.environ.get("RIGOR_SYSROOT", "/data/simple-cache/gate-tc/sysroot")
HAVE_TOOLCHAIN = os.path.isfile(os.path.join(GATE, "tools", "debt.sh")) and os.path.isfile(CLANG) and os.path.isdir(SYSROOT)
NO_TOOLCHAIN = {"RIGOR_GATE_DIR": "/nonexistent-gate", "RIGOR_CLANG": "/nonexistent-clang",
                "RIGOR_SYSROOT": "/nonexistent-sysroot", "DEBTCHECK_BASELINE": "/nonexistent-baseline.tsv"}
BUCK = 'load("@gate//rules:c.bzl", "c_library")\n\nc_library(\n    name = "scratch",\n    srcs = ["scratch.c"],\n' \
       '    headers = ["scratch.h"],\n    deps = [],\n    visibility = ["PUBLIC"],\n)\n'
HEADER = ("#ifndef LIB_SCRATCH_SCRATCH_H\n#define LIB_SCRATCH_SCRATCH_H\n\n#include <stdint.h>\n\nstruct scratch_state {\n    uint32_t total;\n};"
          "\n\nuint32_t scratch_total(const struct scratch_state *state);\n\n#endif\n")
SOURCE = '#include "lib/scratch/scratch.h"\n\nuint32_t scratch_total(const struct scratch_state *state)\n{\n    return state->total;\n}\n'
PLAIN_INT_HEADER = HEADER.replace("    uint32_t total;\n", "    uint32_t total;\n    int small_count;\n")
TWICE_PLAIN_INT_HEADER = PLAIN_INT_HEADER.replace("};", "};\n\nstruct scratch_other {\n    int small_count;\n};", 1)
MORE_BUCK = BUCK + '\nc_library(\n    name = "more",\n    srcs = ["more.c"],\n    headers = ["more.h"],\n    deps = [":scratch"],\n' \
                   '    visibility = ["PUBLIC"],\n)\n'
MORE_HEADER = ('#ifndef LIB_SCRATCH_MORE_H\n#define LIB_SCRATCH_MORE_H\n\n#include "lib/scratch/scratch.h"\n\n'
               'uint32_t scratch_more(const struct scratch_state *state);\n\n#endif\n')
MORE_SOURCE = '#include "lib/scratch/more.h"\n\nuint32_t scratch_more(const struct scratch_state *state)\n{\n    return state->total + 1u;\n}\n'
TWIN_BUCK = BUCK + '\nc_library(\n    name = "twin",\n    srcs = ["{source}"],\n    headers = [],\n    deps = [],\n)\n'
TWIN_SOURCE = ('#include <stdint.h>\n\nuint32_t scratch_total(const void *state);\n\n'
               'uint32_t scratch_total(const void *state)\n{\n    return state != 0 ? 1u : 0u;\n}\n')


def git(root, *arguments):
    subprocess.run(["git", "-C", root] + list(arguments), check=True, capture_output=True, env=dict(os.environ, **GIT_ENVIRONMENT))


def write(root, relative, text):
    path = os.path.join(root, relative)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as handle:
        handle.write(text)


def run_debtcheck(root, *arguments, environment=None):
    result = subprocess.run(["bash", SCRIPT] + list(arguments), cwd=root, capture_output=True, text=True, check=False,
                            env=dict(os.environ, **(environment or {})))
    return result.returncode, result.stdout + result.stderr


def touched(output):
    found = re.search(r"package\(s\) touched against \S+: (.*)", output)
    return found.group(1).split() if found else []


class Repository:
    def __init__(self, files):
        self.scratch = tempfile.mkdtemp(prefix="t702a-")
        self.root = os.path.join(self.scratch, "repo")
        os.makedirs(self.root)
        for relative, text in files.items():
            write(self.root, relative, text)
        git(self.root, "init", "-q", "-b", "base")
        git(self.root, "add", "-A")
        git(self.root, "commit", "-q", "-m", "base")

    def close(self):
        shutil.rmtree(self.scratch)


class Finder(unittest.TestCase):
    def setUp(self):
        files = {f"{top}/{name}/BUCK": "" for top, name in (("lib", "alpha"), ("lib", "beta"), ("apps", "gamma"),
                                                            ("systems", "delta"), ("lib", "alpha/inner"), ("tools", "other"))}
        files.update({f"{top}/{name}/{name.split('/')[-1]}.c": "int value;\n" for top, name in
                      (("lib", "alpha"), ("lib", "beta"), ("apps", "gamma"), ("systems", "delta"), ("lib", "alpha/inner"))})
        files.update({"README.md": "x\n", "lib/loose.c": "int loose;\n", "tools/other/tool.c": "int tool;\n", "docs/BUCK": ""})
        self.repository = Repository(files)
        self.addCleanup(self.repository.close)
        self.root = self.repository.root

    def packages(self):
        code, output = run_debtcheck(self.root, "base", environment=NO_TOOLCHAIN)
        return code, touched(output), output

    def test_an_untouched_tree_passes_at_once(self):
        code, output = run_debtcheck(self.root, "base", environment=NO_TOOLCHAIN)
        self.assertEqual(code, 0, output)
        self.assertIn("no package touched", output)

    def test_files_outside_packages_and_outside_the_three_roots_touch_nothing(self):
        for relative in ("README.md", "lib/loose.c", "tools/other/tool.c", "docs/new.md"):
            write(self.root, relative, "changed\n")
        code, found, output = self.packages()
        self.assertEqual((code, found), (0, []), output)

    def test_an_uncommitted_edit_and_an_untracked_file_touch_their_packages(self):
        write(self.root, "lib/beta/beta.c", "int changed;\n")
        write(self.root, "apps/gamma/new/file.c", "int added;\n")
        code, found, output = self.packages()
        self.assertEqual((code, found), (2, ["apps/gamma", "lib/beta"]), output)

    def test_a_committed_change_counts_and_a_later_base_hides_it(self):
        git(self.root, "checkout", "-q", "-b", "work")
        write(self.root, "systems/delta/delta.c", "int changed;\n")
        git(self.root, "commit", "-q", "-am", "change")
        self.assertEqual(self.packages()[1], ["systems/delta"])
        code, output = run_debtcheck(self.root, "HEAD", environment=NO_TOOLCHAIN)
        self.assertEqual((code, touched(output)), (0, []), output)

    def test_a_rename_touches_both_packages(self):
        git(self.root, "mv", "lib/beta/beta.c", "apps/gamma/beta.c")
        self.assertEqual(self.packages()[1], ["apps/gamma", "lib/beta"])

    def test_a_deleted_file_touches_its_package_and_a_deleted_package_touches_nothing(self):
        git(self.root, "rm", "-q", "lib/beta/beta.c")
        self.assertEqual(self.packages()[1], ["lib/beta"])
        shutil.rmtree(os.path.join(self.root, "systems/delta"))
        self.assertEqual(self.packages()[1], ["lib/beta"])

    def test_a_nested_package_is_judged_with_its_parent_and_alone_when_only_it_changed(self):
        write(self.root, "lib/alpha/inner/inner.c", "int changed;\n")
        self.assertEqual(self.packages()[1], ["lib/alpha/inner"])
        write(self.root, "lib/alpha/alpha.c", "int changed;\n")
        self.assertEqual(self.packages()[1], ["lib/alpha"])

    def test_a_changed_buck_file_touches_its_package(self):
        write(self.root, "lib/beta/BUCK", "# changed\n")
        self.assertEqual(self.packages()[1], ["lib/beta"])

    def test_usage_errors_exit_2(self):
        self.assertEqual(run_debtcheck(self.root)[0], 2)
        self.assertEqual(run_debtcheck(self.root, "no-such-revision")[0], 2)
        self.assertEqual(run_debtcheck(self.scratch_outside(), "base")[0], 2)

    def scratch_outside(self):
        return tempfile.gettempdir()


class MissingToolchain(unittest.TestCase):
    def setUp(self):
        self.repository = Repository({"lib/scratch/BUCK": BUCK, "lib/scratch/scratch.h": HEADER, "lib/scratch/scratch.c": SOURCE})
        self.addCleanup(self.repository.close)
        write(self.repository.root, "lib/scratch/scratch.c", SOURCE + "\n")

    def exit_with(self, **replacement):
        code, output = run_debtcheck(self.repository.root, "base", environment=dict(NO_TOOLCHAIN, **replacement))
        return code, output

    def test_each_missing_piece_exits_2_and_is_named(self):
        if not HAVE_TOOLCHAIN:
            self.skipTest("no toolchain to complete the other pieces")
        baseline = os.path.join(self.repository.scratch, "baseline.tsv")
        write(self.repository.scratch, "baseline.tsv", "")
        valid = {"RIGOR_GATE_DIR": GATE, "RIGOR_CLANG": CLANG, "RIGOR_SYSROOT": SYSROOT, "DEBTCHECK_BASELINE": baseline}
        for name, expected in (("RIGOR_GATE_DIR", "no gate directory"), ("RIGOR_CLANG", "no clang"),
                               ("RIGOR_SYSROOT", "no sysroot"), ("DEBTCHECK_BASELINE", "no baseline")):
            with self.subTest(missing=name):
                code, output = run_debtcheck(self.repository.root, "base", environment=dict(valid, **{name: NO_TOOLCHAIN[name]}))
                self.assertEqual(code, 2, output)
                self.assertIn(expected, output)

    def test_nothing_touched_passes_even_without_a_toolchain(self):
        git(self.repository.root, "checkout", "-q", "--", ".")
        self.assertEqual(self.exit_with()[0], 0)


@unittest.skipUnless(HAVE_TOOLCHAIN, "the gate's debt tool and the pinned toolchain are not at the configured paths")
class Ratchet(unittest.TestCase):
    def setUp(self):
        self.repository = Repository({"lib/scratch/BUCK": BUCK, "lib/scratch/scratch.h": HEADER, "lib/scratch/scratch.c": SOURCE})
        self.addCleanup(self.repository.close)
        self.root = self.repository.root
        self.baseline = os.path.join(self.repository.scratch, "baseline.tsv")
        environment = dict(os.environ, RIGOR_GATE_DIR=GATE, RIGOR_CLANG=CLANG, RIGOR_SYSROOT=SYSROOT)
        subprocess.run(["bash", os.path.join(GATE, "tools", "debt.sh"), "--cell", "simple", "--write-baseline", self.baseline,
                        "lib/scratch"], cwd=self.root, check=True, capture_output=True, env=environment)

    def check(self):
        return run_debtcheck(self.root, "base", environment={"DEBTCHECK_BASELINE": self.baseline})

    def write_baseline(self):
        subprocess.run(["bash", os.path.join(GATE, "tools", "debt.sh"), "--cell", "simple", "--write-baseline", self.baseline,
                        "lib/scratch"], cwd=self.root, check=False, capture_output=True,
                       env=dict(os.environ, RIGOR_GATE_DIR=GATE, RIGOR_CLANG=CLANG, RIGOR_SYSROOT=SYSROOT))

    def add_more(self, header):
        write(self.root, "lib/scratch/scratch.h", header)
        write(self.root, "lib/scratch/BUCK", MORE_BUCK)
        write(self.root, "lib/scratch/more.h", MORE_HEADER)
        write(self.root, "lib/scratch/more.c", MORE_SOURCE)

    def test_a_new_target_including_an_old_header_finding_passes(self):
        write(self.root, "lib/scratch/scratch.h", PLAIN_INT_HEADER)
        self.write_baseline()
        self.add_more(PLAIN_INT_HEADER)
        code, output = self.check()
        self.assertEqual(code, 0, output)
        self.assertRegex(output, r"credited\tplain-integer-type\t//lib/scratch:more\t.*small_count.*old debt of //lib/scratch:scratch")
        self.assertIn("1 finding(s) beyond the baseline credited", output)

    def test_a_new_finding_in_a_touched_header_still_fails(self):
        self.add_more(PLAIN_INT_HEADER)
        code, output = self.check()
        self.assertEqual(code, 1, output)
        self.assertIn("small_count", output)
        self.assertNotIn("credited\t", output)
        self.assertIn("0 finding(s) beyond the baseline credited as old debt, 2 remaining", output)

    def test_a_count_above_the_largest_baseline_count_fails(self):
        write(self.root, "lib/scratch/scratch.h", PLAIN_INT_HEADER)
        self.write_baseline()
        self.add_more(TWICE_PLAIN_INT_HEADER)
        code, output = self.check()
        self.assertEqual(code, 1, output)
        self.assertNotIn("credited\tplain-integer-type", output)
        self.assertRegex(output, r"plain-integer-type\t//lib/scratch:more\t.*small_count")

    def test_a_duplicate_definition_is_still_keyed_with_its_locations(self):
        write(self.root, "lib/scratch/BUCK", TWIN_BUCK.replace("{source}", "twin.c"))
        write(self.root, "lib/scratch/twin.c", TWIN_SOURCE)
        self.write_baseline()
        os.remove(os.path.join(self.root, "lib/scratch/twin.c"))
        write(self.root, "lib/scratch/BUCK", TWIN_BUCK.replace("{source}", "twin_moved.c"))
        write(self.root, "lib/scratch/twin_moved.c", TWIN_SOURCE)
        code, output = self.check()
        self.assertEqual(code, 1, output)
        self.assertRegex(output, r"duplicate-definition\t.*scratch_total.*twin_moved\.c")
        self.assertNotIn("credited\tduplicate-definition", output)

    def test_a_change_that_adds_nothing_passes(self):
        write(self.root, "lib/scratch/scratch.c", "\n" + SOURCE)
        code, output = self.check()
        self.assertEqual(code, 0, output)
        self.assertIn("1 package(s) touched", output)

    def test_a_plain_int_struct_member_fails_and_is_printed(self):
        write(self.root, "lib/scratch/scratch.h", PLAIN_INT_HEADER)
        code, output = self.check()
        self.assertEqual(code, 1, output)
        self.assertIn("plain-integer-type", output)
        self.assertIn("small_count", output)

    def test_a_source_that_does_not_scan_exits_2(self):
        write(self.root, "lib/scratch/scratch.c", SOURCE + "this is not C;\n")
        code, output = self.check()
        self.assertEqual(code, 2, output)
        self.assertIn("unit-not-scanned", output)

    def test_the_same_member_in_the_baseline_passes(self):
        write(self.root, "lib/scratch/scratch.h", PLAIN_INT_HEADER)
        subprocess.run(["bash", os.path.join(GATE, "tools", "debt.sh"), "--cell", "simple", "--write-baseline", self.baseline,
                        "lib/scratch"], cwd=self.root, check=False, capture_output=True,
                       env=dict(os.environ, RIGOR_GATE_DIR=GATE, RIGOR_CLANG=CLANG, RIGOR_SYSROOT=SYSROOT))
        self.assertEqual(self.check()[0], 0)


TWIN_PACKAGE_BUCK = 'load("@gate//rules:c.bzl", "c_library")\n\nc_library(\n    name = "twin",\n    srcs = ["twin.c"],\n' \
                    '    headers = [],\n    deps = [],\n)\n'


def twin_source(*names):
    return "#include <stdint.h>\n" + "".join(f"\nuint32_t {name}(const void *state);\n\nuint32_t {name}(const void *state)\n"
                                            "{\n    return state != 0 ? 1u : 0u;\n}\n" for name in names)


@unittest.skipUnless(HAVE_TOOLCHAIN, "the gate's debt tool and the pinned toolchain are not at the configured paths")
class Duplicates(unittest.TestCase):
    PACKAGES = ("lib/scratch/core", "lib/scratch/left", "lib/scratch/right")

    def setUp(self):
        files = {}
        for package in self.PACKAGES:
            files[f"{package}/BUCK"] = TWIN_PACKAGE_BUCK
            files[f"{package}/twin.c"] = twin_source("scratch_twin")
        self.repository = Repository(files)
        self.addCleanup(self.repository.close)
        self.root = self.repository.root
        self.baseline = os.path.join(self.repository.scratch, "baseline.tsv")
        subprocess.run(["bash", os.path.join(GATE, "tools", "debt.sh"), "--cell", "simple", "--write-baseline", self.baseline]
                       + list(self.PACKAGES), cwd=self.root, check=False, capture_output=True,
                       env=dict(os.environ, RIGOR_GATE_DIR=GATE, RIGOR_CLANG=CLANG, RIGOR_SYSROOT=SYSROOT))
        with open(self.baseline, encoding="utf-8") as handle:
            self.assertIn('scratch_twin\t{"locations":["lib/scratch/core/twin.c","lib/scratch/left/twin.c","lib/scratch/right/twin.c"]}',
                          handle.read())

    def touch(self, package, *names):
        write(self.root, f"{package}/BUCK", TWIN_PACKAGE_BUCK)
        write(self.root, f"{package}/twin.c", twin_source(*names) + "\n")

    def check(self):
        return run_debtcheck(self.root, "base", environment={"DEBTCHECK_BASELINE": self.baseline})

    def test_a_duplicate_seen_in_part_is_credited(self):
        self.touch("lib/scratch/core", "scratch_twin")
        self.touch("lib/scratch/left", "scratch_twin")
        code, output = self.check()
        self.assertEqual(code, 0, output)
        self.assertRegex(output, r'credited\tduplicate-definition\t.*scratch_twin\t\{"locations":\["lib/scratch/core/twin.c",'
                                 r'"lib/scratch/left/twin.c"\]\}\tcovered by the baseline locations .*right/twin.c')

    def test_a_duplicate_with_a_new_location_fails(self):
        self.touch("lib/scratch/core", "scratch_twin")
        self.touch("lib/scratch/added", "scratch_twin")
        code, output = self.check()
        self.assertEqual(code, 1, output)
        self.assertRegex(output, r"duplicate-definition\t.*scratch_twin\t.*lib/scratch/added/twin.c")
        self.assertNotIn("credited\tduplicate-definition", output)

    def test_a_new_duplicate_name_fails(self):
        self.touch("lib/scratch/core", "scratch_twin", "scratch_fresh")
        self.touch("lib/scratch/left", "scratch_twin", "scratch_fresh")
        code, output = self.check()
        self.assertEqual(code, 1, output)
        self.assertRegex(output, r"credited\tduplicate-definition\t.*scratch_twin\t")
        self.assertRegex(output, r"(?m)^duplicate-definition\t.*scratch_fresh\t")
        self.assertNotIn("credited\tduplicate-definition\t\t:\tscratch_fresh", output)

    def first_seen_together(self):
        subprocess.run(["bash", os.path.join(GATE, "tools", "debt.sh"), "--cell", "simple", "--write-baseline", self.baseline,
                        "lib/scratch/core"], cwd=self.root, check=False, capture_output=True,
                       env=dict(os.environ, RIGOR_GATE_DIR=GATE, RIGOR_CLANG=CLANG, RIGOR_SYSROOT=SYSROOT))
        with open(self.baseline, encoding="utf-8") as handle:
            self.assertNotIn("duplicate-definition", handle.read())
        write(self.root, "lib/scratch/core/notes.txt", "touched\n")
        write(self.root, "lib/scratch/left/notes.txt", "touched\n")

    def test_an_old_duplicate_seen_together_for_the_first_time_is_credited(self):
        self.first_seen_together()
        code, output = self.check()
        self.assertEqual(code, 0, output)
        self.assertRegex(output, r'credited\tduplicate-definition\t.*scratch_twin\t\{"locations":\["lib/scratch/core/twin.c",'
                                 r'"lib/scratch/left/twin.c"\]\}\tunchanged since base')
        self.assertIn("1 finding(s) beyond the baseline credited as old debt, 0 remaining", output)

    def test_a_duplicate_in_an_edited_file_still_fails(self):
        self.first_seen_together()
        write(self.root, "lib/scratch/left/twin.c", twin_source("scratch_twin") + "\n")
        code, output = self.check()
        self.assertEqual(code, 1, output)
        self.assertNotIn("credited\tduplicate-definition", output)

    def test_a_duplicate_after_a_buck_change_still_fails(self):
        self.first_seen_together()
        write(self.root, "lib/scratch/left/BUCK", TWIN_PACKAGE_BUCK + "\n")
        code, output = self.check()
        self.assertEqual(code, 1, output)
        self.assertNotIn("credited\tduplicate-definition", output)

if __name__ == "__main__":
    unittest.main()

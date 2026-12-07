import datetime
import json
import os
import pathlib
import shutil
import subprocess
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
SCRIPT = HERE.parent / "lake.sh"
UNKNOWN_TIME = -(2**63)
DAY_US = 86400000000

READER = """
import json
import sys

import duckdb

pattern = sys.argv[1]
rows = duckdb.connect().execute(
    "SELECT system, kind, seq, cause, time_us, received, origin_system, origin_seq, lower(hex(payload)), filename "
    "FROM read_parquet(?, filename = true) ORDER BY system, seq",
    [pattern],
).fetchall()
types = duckdb.connect().execute("DESCRIBE SELECT * FROM read_parquet(?)", [pattern]).fetchall()
print(json.dumps({"rows": rows, "types": [[column[0], column[1]] for column in types]}))
"""


def tool(name):
    path = os.environ.get(name, "")
    if not path:
        raise unittest.SkipTest("set %s to run the lake script tests" % name)
    return path


def lake_environment(extra=None):
    environment = dict(os.environ)
    environment["LAKE_UV"] = tool("LAKE_UV")
    environment.update(extra or {})
    return environment


def generate(raw, groups):
    subprocess.run([tool("LAKEGEN"), str(raw), str(groups)], check=True, timeout=60)


def run_lake(raw, lake, extra=None, check=True):
    command = [str(SCRIPT), tool("LAKEPRINT"), str(raw), str(lake)]
    result = subprocess.run(command, env=lake_environment(extra), timeout=300, start_new_session=True, check=False)
    if check:
        assert result.returncode == 0, result.returncode
    return result.returncode


def read_lake(lake):
    pattern = str(lake / "*" / "*" / "*" / "*.parquet")
    command = [tool("LAKE_UV"), "run", "--offline", "--no-project", "--with", "duckdb==2.0.1", "python", "-I", "-c"]
    result = subprocess.run(command + [READER, pattern], env=lake_environment(), capture_output=True, text=True, timeout=120)
    assert result.returncode == 0, result.stderr
    stored = json.loads(result.stdout)
    for row in stored["rows"]:
        row[9] = pathlib.Path(row[9]).relative_to(lake).as_posix()
    return stored


def printed_rows(raw, work):
    marks = work / "empty-marks"
    marks.write_text("")
    result = subprocess.run([tool("LAKEPRINT"), str(raw), str(marks)], capture_output=True, text=True, timeout=60, check=True)
    return [line.split("\t") for line in result.stdout.splitlines() if line[:1].isdigit()]


def day_of(time_us):
    if time_us == UNKNOWN_TIME:
        return "unknown"
    return (datetime.date(1970, 1, 1) + datetime.timedelta(days=time_us // DAY_US)).isoformat()


def stored_row(row):
    system, kind, seq, cause, time_us, received, origin_system, origin_seq, payload, filename = row
    folder = pathlib.Path(filename)
    first, last = folder.stem.split("-")[1:3]
    place = [folder.parent.parent.parent.name, folder.parent.parent.name, folder.parent.name, int(first), int(last)]
    fields = [str(system), str(kind), str(seq), str(cause), str(time_us), "1" if received else "0"]
    return fields + [str(origin_system), str(origin_seq), payload], place


def crash_tools(folder, counter):
    for name in ("mv", "sync", "uv"):
        real = tool("LAKE_UV") if name == "uv" else shutil.which(name)
        script = folder / name
        script.write_text(
            "#!/bin/sh\n"
            'count=$(($(cat "%s") + 1))\n'
            'echo "$count" > "%s"\n'
            'if [ "$count" -eq "$LAKE_CRASH_AT" ]; then kill -KILL 0; fi\n'
            'exec %s "$@"\n' % (counter, counter, real)
        )
        script.chmod(0o755)


class LakeScript(unittest.TestCase):
    def setUp(self):
        base = os.environ.get("LAKE_TEST_TMP", None)
        self.work = pathlib.Path(tempfile.mkdtemp(prefix="lake-", dir=base))
        self.addCleanup(shutil.rmtree, self.work, True)

    def test_duckdb_reads_every_column_back(self):
        raw = self.work / "raw" / "events"
        lake = self.work / "lake"
        raw.parent.mkdir()
        generate(raw, 11)
        expected = printed_rows(raw, self.work)
        run_lake(raw, lake)
        stored = read_lake(lake)
        self.assertEqual([name for name, _ in stored["types"]][:9], ["system", "kind", "seq", "cause", "time_us", "received",
                                                                     "origin_system", "origin_seq", "payload"])
        self.assertEqual([kind for _, kind in stored["types"]][:9], ["USMALLINT", "USMALLINT", "UBIGINT", "UBIGINT", "BIGINT",
                                                                     "BOOLEAN", "USMALLINT", "UBIGINT", "BLOB"])
        rows = [stored_row(row) for row in stored["rows"]]
        self.assertEqual(sorted(fields for fields, _ in rows), sorted(expected))
        for fields, place in rows:
            self.assertEqual(place[:3], [fields[0], fields[1], day_of(int(fields[4]))])
            self.assertTrue(place[3] <= int(fields[2]) <= place[4])
        days = {place[2] for _, place in rows}
        self.assertIn("unknown", days)
        self.assertIn("1969-12-31", days)
        self.assertTrue(any(fields[5] == "1" for fields, _ in rows))
        self.assertTrue(any(fields[8] == "" for fields, _ in rows))

    def lake_after(self, raw_base, name, crash_at):
        raw = self.work / name / "raw" / "events"
        lake = self.work / name / "lake"
        tools = self.work / name / "tools"
        counter = self.work / name / "counter"
        tools.mkdir(parents=True)
        shutil.copytree(raw_base.parent, raw.parent)
        counter.write_text("0")
        crash_tools(tools, counter)
        crashing = {"PATH": "%s:%s" % (tools, os.environ.get("PATH", "")), "LAKE_CRASH_AT": str(crash_at), "LAKE_UV": str(tools / "uv")}
        status = run_lake(raw, lake, crashing, check=False)
        run_lake(raw, lake)
        generate(raw, 9)
        run_lake(raw, lake)
        self.assertFalse((lake / ".batch").exists())
        return status, int(counter.read_text()), read_lake(lake)["rows"]

    def test_a_rerun_after_a_crash_gives_each_row_once(self):
        raw_base = self.work / "base" / "events"
        raw_base.parent.mkdir()
        generate(raw_base, 5)
        status, steps, reference = self.lake_after(raw_base, "reference", 0)
        self.assertEqual(status, 0)
        self.assertGreater(steps, 4)
        keys = [(row[0], row[2]) for row in reference]
        self.assertEqual(len(keys), len(set(keys)))
        for crash_at in range(1, steps + 1):
            status, _, rows = self.lake_after(raw_base, "crash-%d" % crash_at, crash_at)
            self.assertNotEqual(status, 0, crash_at)
            self.assertEqual(rows, reference, crash_at)


if __name__ == "__main__":
    unittest.main()

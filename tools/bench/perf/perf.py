#!/usr/bin/env python3
"""The measurements of plan/wave5/perf.md (task P701): stored bytes by part, system and kind for every action of the
phase 3 bench, syncs and calls a second on a real file without the runner's rest ticks, idle ticks by system, and a
profile of a verifying replay.

usage: perf.py --work <directory under /data> --core <n> --bin <directory> [--only <step>]...

`--bin` holds release builds of `perf_bench` (//tools/bench/perf), `parity_new` (//tools/parity/new) and
`phase3_new` (//tools/bench/phase3). The work directory must hold `seed/club.dlog` (`parity_old seed <work>/seed`).
Every program runs as its own process pinned to `--core` with `taskset`; a time is the best of five, the case's
base (its opening, conversion and first tick) subtracted. The measures go to <work>/perf.json; the load average
beside each timed figure to <work>/perf-load.txt."""
import argparse
import json
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "phase3"))

import attribute  # noqa: E402
import cases  # noqa: E402

REPEATS = 5
ACTIONS = ["people.add", "people.update", "people.remove", "people.list", "reservations.book",
           "reservations.update", "reservations.cancel", "reservations.reinstate", "reservations.get",
           "reservations.list"]
DRIVES = [("1", None), ("4", None), ("4", "16")]
IDLE_SECONDS = 3600
SECONDS_A_DAY = 86400
TICK_BINDINGS_WHOLE = 15
PROFILE_RATE = "2000"
STATE_BYTES = 1474072


class Perf:
    def __init__(self, options):
        self.options = options
        self.measures = {}
        self.loads = []

    def path(self, *parts):
        return os.path.join(self.options.work, "perf", *parts)

    def program(self, name):
        return os.path.join(self.options.bin, name)

    def run(self, command, capture=True):
        pinned = ["taskset", "-c", str(self.options.core)] + command
        start = time.perf_counter()
        result = subprocess.run(pinned, capture_output=True, text=True, check=False)
        spent = time.perf_counter() - start
        if result.returncode != 0:
            raise RuntimeError("%s exited %d: %s" % (command[0], result.returncode, result.stderr[-2000:]))
        return spent, result.stdout

    def note_load(self, figure):
        with open("/proc/loadavg") as handle:
            self.loads.append("%s: load %s" % (figure, " ".join(handle.read().split()[:3])))

    def case(self, name, text):
        path = self.path("cases", name + ".case")
        with open(path, "w") as handle:
            handle.write(text)
        return path

    def step_entries(self):
        _, text = self.run([self.program("perf_bench"), "entries"])
        with open(self.path("entries.txt"), "w") as handle:
            handle.write(text)

    def entries(self):
        with open(self.path("entries.txt")) as handle:
            return attribute.parse_entries(handle.read())

    def sim(self, case_path, seeded, tag):
        seed = os.path.join(self.options.work, "seed", "club.dlog") if seeded else "-"
        event_file = self.path("out", tag + ".raw")
        self.run([self.program("parity_new"), "sim", case_path, seed, self.path("out", tag + ".txt"), event_file])
        with open(event_file, "rb") as handle:
            return handle.read()

    def step_bytes(self):
        entries = self.entries()
        found = {}
        for action in ACTIONS:
            seeded, case_text, _, calls = cases.sample_cases(action, 0)
            data = self.sim(self.case("sample", case_text), seeded, "sample")
            every = attribute.calls_of(data, entries)
            last = every[-calls:]
            first = last[0]["offset"]
            count, close = attribute.closes_of(data, entries, first)
            found[action] = attribute.plain(attribute.average(last, close, count))
        self.measures["bytes"] = found

    def prepared(self):
        base = self.case("base", cases.base_case())
        self.case("w1", cases.w1_case())
        self.sim(base, True, "base")
        return self.path("out", "base.raw")

    def real_run(self, case_name, prepared, extra):
        directory = self.path("real", case_name)
        shutil.rmtree(directory, ignore_errors=True)
        os.makedirs(directory)
        shutil.copyfile(prepared, os.path.join(directory, "events.raw"))
        return self.run([self.program("perf_bench"), "drive", self.path("cases", case_name + ".case"), directory] + extra)

    def step_drive(self):
        prepared = self.prepared()
        found = {}
        for together, group in DRIVES:
            extra = [together] + ([group] if group else [])
            label = "together %s group %s" % (together, group or "2")
            best = None
            for repeat in range(REPEATS):
                self.note_load("drive %s, run %d" % (label, repeat + 1))
                base_seconds, _ = self.real_run("base", prepared, extra)
                seconds, text = self.real_run("w1", prepared, extra)
                spent = seconds - base_seconds
                best = spent if best is None else min(best, spent)
            found[label] = dict(drive_counts(text), seconds=best)
            found[label]["calls_a_second"] = found[label]["calls"] / best
            found[label]["sim"] = self.sim_rate(prepared, extra)
        self.measures["drive"] = found

    def sim_rate(self, prepared, extra):
        best = None
        for _ in range(REPEATS):
            base_seconds, _ = self.run([self.program("perf_bench"), "sim", self.path("cases", "base.case"), prepared] +
                                       extra)
            seconds, text = self.run([self.program("perf_bench"), "sim", self.path("cases", "w1.case"), prepared] + extra)
            best = seconds - base_seconds if best is None else min(best, seconds - base_seconds)
        return {"seconds": best, "calls_a_second": drive_counts(text)["calls"] / best,
                "fsyncs_a_call": drive_counts(text)["calls_fsyncs"] / drive_counts(text)["calls"]}

    def step_idle(self):
        entries = self.entries()
        base = self.sim(self.case("base", cases.base_case()), True, "idle-base")
        data = self.sim(self.case("idle", cases.idle_case(IDLE_SECONDS)), True, "idle")
        ticks, groups, stored = attribute.ticks_of(data, entries, len(base))
        self.measures["idle"] = attribute.plain({"seconds": IDLE_SECONDS, "ticks": ticks, "groups": groups,
                                                 "bytes": stored, "day_scale": SECONDS_A_DAY / IDLE_SECONDS})

    def step_replay(self):
        event_file = self.path("out", "w1.raw")
        self.sim(self.case("w1", cases.w1_case()), True, "w1")
        found = {}
        for name, rounds in (("verify", 1), ("fold", 20)):
            best = None
            for repeat in range(REPEATS):
                self.note_load("replay %s, run %d" % (name, repeat + 1))
                idle, _ = self.run([self.program("phase3_new"), "replay", event_file, name, "0"])
                spent, text = self.run([self.program("phase3_new"), "replay", event_file, name, str(rounds)])
                best = (spent - idle) / rounds if best is None else min(best, (spent - idle) / rounds)
            words = text.split()
            found[name] = {"seconds": best, "records": int(words[words.index("records") + 1])}
            found[name]["records_a_second"] = found[name]["records"] / best
        found["profile"] = self.profile(event_file)
        self.measures["replay"] = found

    def step_digest(self):
        found = {"bytes": STATE_BYTES, "rounds": DIGEST_ROUNDS}
        for kind in ("crc", "words"):
            best = None
            for _ in range(REPEATS):
                idle, _ = self.run([self.program("perf_bench"), "digest", kind, "0"])
                spent, _ = self.run([self.program("perf_bench"), "digest", kind, str(DIGEST_ROUNDS)])
                best = (spent - idle) / DIGEST_ROUNDS if best is None else min(best, (spent - idle) / DIGEST_ROUNDS)
            found[kind] = {"seconds": best, "bytes_a_second": STATE_BYTES / best}
        self.measures["digest"] = found

    def step_callgrind(self):
        small = os.path.join(os.path.dirname(HERE), "phase3", "tests", "data", "small.raw")
        output = self.path("out", "small.callgrind")
        self.run(["valgrind", "--tool=callgrind", "--callgrind-out-file=" + output, self.program("phase3_new"), "replay",
                  small, "verify", "1"])
        found = {}
        for inclusive in ("yes", "no"):
            _, text = self.run(["callgrind_annotate", "--inclusive=" + inclusive, "--threshold=100", output])
            found["inclusive" if inclusive == "yes" else "exclusive"] = callgrind_lines(text)
        self.measures["callgrind"] = found

    def profile(self, event_file):
        data = self.path("out", "verify.perf")
        self.run(["perf", "record", "-q", "-o", data, "-F", PROFILE_RATE, "--", self.program("phase3_new"), "replay",
                  event_file, "verify", "1"])
        _, text = self.run(["perf", "report", "-i", data, "--stdio", "--sort", "symbol", "--percent-limit", "0.1"])
        return profile_lines(text)


def drive_counts(text):
    lines = [line.split() for line in text.splitlines()]
    counts = {}
    for words in lines:
        if words and words[0] == "drive":
            counts.update({words[index]: int(words[index + 1]) for index in range(1, len(words) - 1, 2)})
        elif words and words[0] in ("start", "calls", "ticks"):
            counts.update({words[0] + "_" + words[index]: int(words[index + 1]) for index in range(1, len(words) - 1, 2)})
    return counts


def callgrind_lines(text):
    found = {"total": 0}
    for line in text.splitlines():
        words = line.split()
        if len(words) >= 3 and words[1] == "(100.0%)" and words[2] == "PROGRAM":
            found["total"] = int(words[0].replace(",", ""))
        for site in CALLGRIND_SITES:
            if len(words) >= 3 and words[-2].endswith(":" + site):
                found[site] = int(words[0].replace(",", ""))
    return found


def profile_lines(text):
    found = []
    for line in text.splitlines():
        words = line.split()
        if len(words) >= 3 and words[0].endswith("%") and not line.startswith("#"):
            symbol = words[2] if words[1].startswith("[") else words[1]
            found.append({"share": float(words[0].rstrip("%")), "symbol": symbol})
    return found


STEPS = ["entries", "bytes", "drive", "idle", "replay", "digest", "callgrind"]
DIGEST_ROUNDS = 200
CALLGRIND_SITES = ["rawfile_crc32c", "evstep_states_digest", "evstep_guard_before", "evstep_guard_after",
                   "evstep_guard_fold_before", "evstep_guard_fold_after", "evstep_area_clear", "evstep_check_rest",
                   "evstep_plan_digest", "evstep_handle", "evstep_fold_step", "evstep_run"]


def options_of(arguments):
    parser = argparse.ArgumentParser(description="plan/wave5/perf.md, the P701 measurements")
    parser.add_argument("--work", required=True)
    parser.add_argument("--core", type=int, required=True)
    parser.add_argument("--bin", required=True)
    parser.add_argument("--only", action="append", choices=STEPS)
    return parser.parse_args(arguments)


def main(arguments):
    options = options_of(arguments)
    if not os.path.abspath(options.work).startswith("/data/"):
        sys.stderr.write("perf.py: the work directory must lie under /data\n")
        return 2
    perf = Perf(options)
    for part in ("cases", "out", "real"):
        os.makedirs(perf.path(part), exist_ok=True)
    measures_path = perf.path("perf.json")
    if os.path.exists(measures_path):
        with open(measures_path) as handle:
            perf.measures = json.load(handle)
    for name in options.only or STEPS:
        getattr(perf, "step_" + name)()
        with open(measures_path, "w") as handle:
            handle.write(json.dumps(perf.measures, indent=1, sort_keys=True))
        with open(perf.path("perf-load.txt"), "a") as handle:
            handle.write("".join(line + "\n" for line in perf.loads))
        perf.loads = []
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

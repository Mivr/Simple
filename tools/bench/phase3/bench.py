#!/usr/bin/env python3
"""The phase 3 measurement of plan/wave5/port.md 4.9: starts the twin runners of section 6.1 (tools/parity/old and
tools/parity/new) and the two replay programs of this package as separate processes, each pinned to one core with
`taskset`, times them from outside, reads the files they keep and writes plan/wave5/phase3-measure.md.

usage: bench.py --work <directory under /data> --core <n> --parity-old <program> --parity-new <program>
                --phase3-old <program> --phase3-new <program> [--root <repository>] [--report <file>] [--only <step>]

Timing: a run's time is its process's wall time; every case starts with one tick, and the base case (that tick
alone, on the same seed) is run beside it, so the difference is the cost of the calls without the seed's opening or
conversion. Each figure is the best of five; the old and the new side of a figure run back to back. The load average
is written beside every figure into <work>/load.txt."""
import argparse
import json
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import cases  # noqa: E402
import eventfile  # noqa: E402
import lines  # noqa: E402
import report  # noqa: E402

REPEATS = 5
MEBIBYTE = 1048576.0
TICK_BINDINGS_WHOLE = 15
HOURS_A_DAY = 24
ROUNDS = {"verify": 1, "fold": 20, "refold": 20, "old": 20}


class Bench:
    def __init__(self, options):
        self.options = options
        self.work = options.work
        self.core = str(options.core)
        self.measures = {}
        self.load_lines = []

    def path(self, *parts):
        return os.path.join(self.work, *parts)

    def note_load(self, figure):
        with open("/proc/loadavg") as handle:
            load = handle.read().split()[:3]
        line = "%s: load %s" % (figure, " ".join(load))
        self.load_lines.append(line)
        print(line, flush=True)


def pinned(core, command):
    return ["taskset", "-c", core] + list(command)


def timed(core, command):
    """Runs one program as its own process, pinned to `core`; its wall time in seconds."""
    start = time.perf_counter()
    result = subprocess.run(pinned(core, command), stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, check=False)
    seconds = time.perf_counter() - start
    if result.returncode != 0:
        raise RuntimeError("%s exited %d: %s" % (command[0], result.returncode, result.stderr.decode()[-2000:]))
    return seconds


def run_two(core, old_command, new_command):
    """The old and the new side of one figure, back to back, as two processes; their two times."""
    return timed(core, old_command), timed(core, new_command)


def output_of(core, command):
    result = subprocess.run(pinned(core, command), capture_output=True, check=False, text=True)
    if result.returncode != 0:
        raise RuntimeError("%s exited %d: %s" % (command[0], result.returncode, result.stderr[-2000:]))
    return result.stdout


def write(path, text):
    with open(path, "w") as handle:
        handle.write(text)


def read_bytes(path):
    with open(path, "rb") as handle:
        return handle.read()


def timed_output(core, command):
    start = time.perf_counter()
    result = subprocess.run(pinned(core, command), capture_output=True, check=False, text=True)
    seconds = time.perf_counter() - start
    if result.returncode != 0:
        raise RuntimeError("%s exited %d: %s" % (command[0], result.returncode, result.stderr[-2000:]))
    return seconds, result.stdout


def transcript_flags(path):
    with open(path, encoding="utf-8", errors="replace") as handle:
        return [line.split(" ", 2)[1] for line in handle.read().splitlines()[1:]]


def same_transcripts(old_path, new_path, last):
    """Both sides answered alike, and the last `last` steps without an error."""
    if read_bytes(old_path) != read_bytes(new_path):
        raise RuntimeError("the transcripts differ: %s %s" % (old_path, new_path))
    flags = transcript_flags(old_path)
    if any(flag != "0" for flag in flags[len(flags) - last:] if last > 0):
        raise RuntimeError("a measured call was refused: " + old_path)


def plan_of(text):
    plan = {"marks": {}, "ticks": []}
    for line in text.splitlines():
        words = line.split()
        if words[0] == "system":
            plan[words[2]] = {"step_bytes": int(words[4]), "bound": int(words[8])}
        elif words[0] == "marks":
            plan["marks"] = {"F": int(words[2]), "S": int(words[4]), "D": int(words[6]), "P": int(words[8])}
        elif words[0] == "tick":
            plan["ticks"].append("%s %s" % (words[1], words[2]))
    return plan


class Steps(Bench):
    def program(self, name):
        return getattr(self.options, name)

    def case_file(self, name, text):
        path = self.path("cases", name + ".case")
        write(path, text)
        return path

    def sim_commands(self, case_path, seeded, tag):
        seed = self.path("seed", "club.dlog") if seeded else "-"
        old = [self.program("parity_old"), "sim", case_path, seed, self.path("out", tag + ".old.txt"),
               self.path("out", tag + ".dlog")]
        new = [self.program("parity_new"), "sim", case_path, seed, self.path("out", tag + ".new.txt"),
               self.path("out", tag + ".raw")]
        return old, new

    def sim_pair(self, case_path, seeded, tag):
        old, new = self.sim_commands(case_path, seeded, tag)
        return run_two(self.core, old, new)

    def prepare(self):
        for part in ("cases", "out", "real", "seed"):
            os.makedirs(self.path(part), exist_ok=True)
        if not os.path.exists(self.path("seed", "club.dlog")):
            subprocess.run([self.program("parity_old"), "seed", self.path("seed")], check=True)
        self.base = self.case_file("base", cases.base_case())
        self.w1 = self.case_file("w1", cases.w1_case())
        self.w2 = [self.case_file("w2-%d" % run, cases.w2_case(run)) for run in range(cases.W2_RUNS)]

    def step_plan(self):
        text = output_of(self.core, [self.program("phase3_new"), "plan"])
        write(self.path("plan.txt"), text)
        self.measures["plan"] = plan_of(text)

    def step_lines(self):
        self.measures["lines"] = lines.measure(self.options.root)

    def sweep(self, figure, run_cases, calls):
        """Best of five sweeps; a sweep sums each run's time less its base case's, old and new back to back."""
        best = {"old": None, "new": None}
        for repeat in range(REPEATS):
            self.note_load("%s, sweep %d" % (figure, repeat + 1))
            total = {"old": 0.0, "new": 0.0}
            for run_case in run_cases:
                base_old, base_new = self.sim_pair(self.base, True, "sweep-base")
                run_old, run_new = self.sim_pair(run_case, True, "sweep-run")
                total["old"] += run_old - base_old
                total["new"] += run_new - base_new
            for side in total:
                best[side] = total[side] if best[side] is None else min(best[side], total[side])
        return {side: calls / best[side] for side in best}, best

    def step_w1_sim(self):
        rates, seconds = self.sweep("W1 simulated", [self.w1] * cases.W1_RUNS, cases.W1_RUNS * 2 * cases.W1_PAIRS)
        self.measures.setdefault("speed", {})["w1_sim"] = rates
        self.measures["w1_seconds"] = seconds

    def step_w2_sim(self):
        rates, _ = self.sweep("W2 simulated", self.w2, cases.W2_RUNS * cases.W2_CALLS)
        self.measures.setdefault("speed", {})["w2_sim"] = rates

    def fresh(self, name, source):
        directory = self.path("real", name)
        shutil.rmtree(directory, ignore_errors=True)
        os.makedirs(directory)
        shutil.copyfile(source, os.path.join(directory, os.path.basename(source)))
        return directory

    def real_pair(self, case_path):
        old_dir = self.fresh("old", self.path("seed", "club.dlog"))
        new_dir = self.fresh("new", self.path("real", "prepared", "events.raw"))
        return run_two(self.core, [self.program("parity_old"), "run", case_path, old_dir, self.path("out", "real.old.txt")],
                       [self.program("parity_new"), "run", case_path, new_dir, self.path("out", "real.new.txt")])

    def step_w1_real(self):
        prepared = self.fresh("prepared", self.path("seed", "club.dlog"))
        subprocess.run([self.program("parity_new"), "run", self.base, prepared, self.path("out", "prepared.txt")],
                       check=True)
        best = {"old": None, "new": None}
        for repeat in range(REPEATS):
            self.note_load("W1 real file, run %d" % (repeat + 1))
            base_old, base_new = self.real_pair(self.base)
            run_old, run_new = self.real_pair(self.w1)
            for side, spent in (("old", run_old - base_old), ("new", run_new - base_new)):
                best[side] = spent if best[side] is None else min(best[side], spent)
        same_transcripts(self.path("out", "real.old.txt"), self.path("out", "real.new.txt"), 2 * cases.W1_PAIRS)
        calls = 2 * cases.W1_PAIRS
        self.measures.setdefault("speed", {})["w1_real"] = {side: calls / best[side] for side in best}

    def step_files(self):
        """One W1 run and its base on each side, kept: records per call, nanoseconds per record, the largest steps."""
        self.sim_pair(self.base, True, "w1-base")
        self.sim_pair(self.w1, True, "w1")
        same_transcripts(self.path("out", "w1.old.txt"), self.path("out", "w1.new.txt"), 2 * cases.W1_PAIRS)
        calls = 2 * cases.W1_PAIRS
        old = (eventfile.old_records(read_bytes(self.path("out", "w1.dlog"))) -
               eventfile.old_records(read_bytes(self.path("out", "w1-base.dlog")))) / calls
        new = (eventfile.stored_records(read_bytes(self.path("out", "w1.raw"))) -
               eventfile.stored_records(read_bytes(self.path("out", "w1-base.raw")))) / calls
        speed = self.measures.setdefault("speed", {})
        speed["records"] = {"old": old, "new": new}
        seconds = self.measures["w1_seconds"]
        all_calls = cases.W1_RUNS * calls
        speed["nanoseconds"] = {"old": seconds["old"] / all_calls / old * 1e9, "new": seconds["new"] / all_calls / new * 1e9}
        names = eventfile.kind_names(open(self.path("plan.txt")).read())
        largest = eventfile.largest_steps(read_bytes(self.path("out", "w1.raw")), names)
        self.measures["largest"] = {"venue": largest.get(1, 0), "front": largest.get(4, 0)}

    def replay_round(self, command, rounds):
        idle, _ = timed_output(self.core, command + ["0"])
        spent, text = timed_output(self.core, command + [str(rounds)])
        records = int(text.split()[text.split().index("records") + 1])
        return (spent - idle) / rounds, records

    def step_replay(self):
        old_file = self.path("out", "w1.dlog")
        new_file = self.path("out", "w1.raw")
        old_command = [self.program("phase3_old"), "replay", old_file]
        best = {}
        for repeat in range(REPEATS):
            for name in ("verify", "fold", "refold"):
                self.note_load("replay %s, run %d" % (name, repeat + 1))
                old = self.replay_round(old_command, ROUNDS["old"])
                new = self.replay_round([self.program("phase3_new"), "replay", new_file, name], ROUNDS[name])
                for key, value in (("old", old), (name, new)):
                    best[key] = value if key not in best else min(best[key], value)
        speed = self.measures.setdefault("speed", {})
        speed["replay"] = {key: best[key][1] / best[key][0] for key in ("old", "verify", "fold")}
        mebibytes = {"old": os.path.getsize(old_file) / MEBIBYTE, "new": os.path.getsize(new_file) / MEBIBYTE}
        speed["refold"] = {"old": best["old"][0] * 1000.0 / mebibytes["old"],
                           "new": best["refold"][0] * 1000.0 / mebibytes["new"]}
        self.measures["replay_seconds"] = {key: best[key][0] for key in best}

    def sample_run(self, action, run):
        seeded, case_text, base_text, calls = cases.sample_cases(action, run)
        case_path = self.case_file("sample", case_text)
        base_path = self.case_file("sample-base", base_text)
        self.sim_pair(base_path, seeded, "sample-base")
        self.sim_pair(case_path, seeded, "sample")
        same_transcripts(self.path("out", "sample.old.txt"), self.path("out", "sample.new.txt"), calls)
        old = os.path.getsize(self.path("out", "sample.dlog")) - os.path.getsize(self.path("out", "sample-base.dlog"))
        names = eventfile.kind_names(open(self.path("plan.txt")).read())
        new = eventfile.call_bytes(read_bytes(self.path("out", "sample.raw")), names)[-calls:]
        return old, sum(new), calls

    def step_samples(self):
        stored = self.measures.setdefault("bytes", {})
        for action in report.ACTIONS:
            totals = [0, 0.0, 0]
            for run in range(cases.SAMPLE_RUNS[action]):
                for index, value in enumerate(self.sample_run(action, run)):
                    totals[index] += value
            label = label_of(action)
            stored[label] = {"old": totals[0] / totals[2], "new": totals[1] / totals[2], "calls": totals[2]}
            print("%s: %d calls, old %.1f, new %.1f bytes a call" % (action, totals[2], stored[label]["old"],
                                                                      stored[label]["new"]), flush=True)

    def step_idle(self):
        idle = self.case_file("idle", cases.idle_case(cases.IDLE_SECONDS))
        self.sim_pair(self.base, True, "idle-base")
        self.sim_pair(idle, True, "idle")
        old = os.path.getsize(self.path("out", "idle.dlog")) - os.path.getsize(self.path("out", "idle-base.dlog"))
        new = os.path.getsize(self.path("out", "idle.raw")) - os.path.getsize(self.path("out", "idle-base.raw"))
        bindings = len(self.measures["plan"]["ticks"])
        stored = self.measures.setdefault("bytes", {})
        stored[report.M3_IDLE[0]] = {"old": old, "new": new}
        whole = HOURS_A_DAY * TICK_BINDINGS_WHOLE / bindings
        stored[report.M3_IDLE[1]] = {"old": old * whole, "new": new * whole}
        for label in report.M3_IDLE[2:]:
            stored[label] = {"old": 0, "new": None}
        self.measures["unmeasured"] = [label + ": not measured: phase 3 has no Outside system and no connector; "
                                       "T677a–c measure the polls (M3b)" for label in report.M3_IDLE[2:]]
        self.measures["tick_bindings"] = self.measures["plan"]["ticks"]

    def step_report(self):
        write(self.options.report, report.render(self.measures))


def label_of(action):
    if action == "people.list":
        return report.M3_FIXED[2]
    return "bytes per `%s`" % action


STEPS = ["plan", "lines", "w1_sim", "files", "w1_real", "w2_sim", "replay", "samples", "idle", "report"]


def options_of(arguments):
    parser = argparse.ArgumentParser(description="plan/wave5/port.md 4.9, the phase 3 measurement")
    parser.add_argument("--work", required=True)
    parser.add_argument("--core", type=int, required=True)
    for name in ("parity-old", "parity-new", "phase3-old", "phase3-new"):
        parser.add_argument("--" + name, required=True)
    root = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
    parser.add_argument("--root", default=root)
    parser.add_argument("--report", default=os.path.join(root, "plan", "wave5", "phase3-measure.md"))
    parser.add_argument("--only", action="append", choices=STEPS)
    return parser.parse_args(arguments)


def main(arguments):
    options = options_of(arguments)
    if not os.path.abspath(options.work).startswith("/data/"):
        sys.stderr.write("bench.py: the work directory must lie under /data\n")
        return 2
    bench = Steps(options)
    measures_path = bench.path("measures.json")
    if os.path.exists(measures_path):
        bench.measures = json.load(open(measures_path))
    bench.prepare()
    for name in options.only or STEPS:
        getattr(bench, "step_" + name)()
        write(measures_path, json.dumps(bench.measures, indent=1, sort_keys=True))
        with open(bench.path("load.txt"), "a") as handle:
            handle.write("".join(line + "\n" for line in bench.load_lines))
        bench.load_lines = []
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

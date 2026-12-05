#!/usr/bin/env python3
"""Where the bytes of a raw event file go (lib/rt/rawfile/README.md), for plan/wave5/perf.md.

usage: attribute.py calls <event file> <entries file> [<base event file>]
       attribute.py idle <event file> <entries file> <base event file>

The entries file is the output of `perf_bench entries` (system, kind, fixed bytes, tail maximum, folds, handlers and
name per kind). A call is the step of its `http.received` and every step a record of the call caused in another
system (a RECEIVED record names its origin), up to its `http.closed`; a group's COMMIT (40 bytes) is shared among the
steps of the group by their bytes. Every byte of a record is put into one part: the frame (16), the origin of a
RECEIVED record (16), the event head (32), the fixed part, the tail and the padding to 8, so the parts sum to the
record. Records before the end of the base file are not counted."""
import collections
import json
import struct
import sys

HEADER_BYTES = 64
FRAME_BYTES = 16
ORIGIN_BYTES = 16
HEAD_BYTES = 32
COMMIT_BYTES = 40
EVENT = 1
RECEIVED = 2
COMMIT = 4
PARTS = ("frame", "origin", "head", "fixed", "tail", "padding", "commit")
SYSTEMS = {1: "venue", 2: "money", 3: "outside", 4: "front"}


def parse_entries(text):
    """{(system, kind): {"name", "fixed", "tail_max", "folds", "handlers"}} from `perf_bench entries`."""
    entries = {}
    for line in text.splitlines():
        words = line.split()
        if len(words) == 8 and words[0] == "entry":
            system, kind, fixed, tail_max, folds, handlers = (int(word) for word in words[1:7])
            entries[(system, kind)] = {"name": words[7], "fixed": fixed, "tail_max": tail_max, "folds": folds,
                                       "handlers": handlers}
    return entries


def records(data):
    """Every record of a raw event file in file order, with its group number (counted from the first COMMIT)."""
    found = []
    offset = HEADER_BYTES
    group = 0
    while offset + FRAME_BYTES <= len(data):
        size, system, kind_of_record, detail = struct.unpack_from("<4xIHBxI", data, offset)
        if size < FRAME_BYTES or size % 8 != 0 or offset + size > len(data):
            raise ValueError("a record at offset %d does not fit the file" % offset)
        record = {"offset": offset, "size": size, "type": kind_of_record, "system": system, "group": group}
        if kind_of_record in (EVENT, RECEIVED):
            head = offset + FRAME_BYTES + (ORIGIN_BYTES if kind_of_record == RECEIVED else 0)
            length, kind, _, seq, cause, _ = struct.unpack_from("<IHHQQq", data, head)
            record.update(len=length, kind=kind, seq=seq, cause=cause)
            if kind_of_record == RECEIVED:
                record["origin"] = (detail, struct.unpack_from("<Q", data, offset + FRAME_BYTES)[0])
        group += 1 if kind_of_record == COMMIT else 0
        found.append(record)
        offset += size
    return found


def parts_of(record, entries):
    """The bytes of one EVENT or RECEIVED record by part; they sum to its size."""
    fixed_most = entries.get((record["system"], record["kind"]), {}).get("fixed", record["len"])
    fixed = min(record["len"], fixed_most)
    origin = ORIGIN_BYTES if record["type"] == RECEIVED else 0
    padding = record["size"] - FRAME_BYTES - origin - HEAD_BYTES - record["len"]
    return {"frame": FRAME_BYTES, "origin": origin, "head": HEAD_BYTES, "fixed": fixed,
            "tail": record["len"] - fixed, "padding": padding}


def name_of(record, entries):
    return entries.get((record["system"], record["kind"]), {}).get("name", str(record["kind"]))


def steps_of(found, entries):
    """Steps: a record with `cause` 0 or a RECEIVED record starts one; each knows the step that caused it."""
    steps = []
    where = {}
    for record in found:
        if record["type"] not in (EVENT, RECEIVED):
            continue
        if record["cause"] == 0 or record["type"] == RECEIVED or not steps:
            steps.append({"records": [], "parent": None, "name": name_of(record, entries)})
        steps[-1]["records"].append(record)
        where[(record["system"], record["seq"])] = len(steps) - 1
    for step in steps:
        first = step["records"][0]
        if first["type"] == RECEIVED:
            step["parent"] = where.get(first["origin"])
    return steps


def commit_shares(found):
    totals = collections.Counter()
    for record in found:
        if record["type"] != COMMIT:
            totals[record["group"]] += record["size"]
    return {group: COMMIT_BYTES / totals[group] for group in totals if totals[group] > 0}


def root_of(steps, index):
    seen = 0
    while steps[index]["parent"] is not None and seen < len(steps):
        index = steps[index]["parent"]
        seen += 1
    return index


def new_call(offset=0):
    return {"offset": offset, "bytes": 0.0, "records": 0, "groups": set(), "parts": collections.Counter(),
            "systems": collections.Counter(), "kinds": collections.Counter()}


def add_record(call, record, entries, share):
    commit = record["size"] * share
    name = "%s %s%s" % (SYSTEMS.get(record["system"], record["system"]), "received " if record["type"] == RECEIVED
                        else "", name_of(record, entries))
    for part, value in parts_of(record, entries).items():
        call["parts"][part] += value
    call["parts"]["commit"] += commit
    call["bytes"] += record["size"] + commit
    call["records"] += 1
    call["groups"].add(record["group"])
    call["systems"][SYSTEMS.get(record["system"], str(record["system"]))] += record["size"] + commit
    call["kinds"][name] += record["size"] + commit


def calls_of(data, entries, after=HEADER_BYTES):
    """Every call that starts at or after `after`, in request order, with its bytes by part, system and kind."""
    found = records(data)
    steps = steps_of(found, entries)
    shares = commit_shares(found)
    calls = collections.OrderedDict()
    for index, step in enumerate(steps):
        first = step["records"][0]
        if step["name"] == "http.received" and first["offset"] >= after:
            calls[index] = new_call(first["offset"])
    for index, step in enumerate(steps):
        root = root_of(steps, index)
        if root not in calls:
            continue
        for record in step["records"]:
            add_record(calls[root], record, entries, shares.get(record["group"], 0.0))
    return list(calls.values())


def closes_of(data, entries, after=HEADER_BYTES):
    """The `http.closed` steps (a driver input of their own, outside the call's chain) after `after`."""
    found = records(data)
    shares = commit_shares(found)
    close = new_call()
    count = 0
    for step in steps_of(found, entries):
        if step["name"] == "http.closed" and step["records"][0]["offset"] >= after:
            count += 1
            for record in step["records"]:
                add_record(close, record, entries, shares.get(record["group"], 0.0))
    return count, close


def average(calls, extra=None, extra_count=0):
    """The mean call, a close of the connection included when `extra` is given."""
    count = len(calls)
    mean = {"calls": count, "bytes": 0.0, "records": 0.0, "groups": 0.0, "parts": collections.Counter(),
            "systems": collections.Counter(), "kinds": collections.Counter()}
    if count == 0:
        return mean
    for call in calls + ([extra] if extra is not None else []):
        weight = 1.0 / count
        mean["bytes"] += call["bytes"] * weight
        mean["records"] += call["records"] * weight
        mean["groups"] += len(call["groups"]) * weight
        for key in ("parts", "systems", "kinds"):
            for name, value in call[key].items():
                mean[key][name] += value * weight
    mean["closes"] = extra_count
    return mean


def ticks_of(data, entries, after):
    """Tick records after `after`, per system: count, bytes by part and the groups they took."""
    found = [record for record in records(data) if record["offset"] >= after]
    shares = commit_shares(found)
    result = {}
    for record in found:
        if record["type"] != EVENT or name_of(record, entries) != "clock.tick":
            continue
        system = SYSTEMS.get(record["system"], str(record["system"]))
        entry = result.setdefault(system, {"records": 0, "bytes": 0.0, "parts": collections.Counter(), "groups": set()})
        entry["records"] += 1
        entry["bytes"] += record["size"] * (1.0 + shares.get(record["group"], 0.0))
        entry["groups"].add(record["group"])
        for part, value in parts_of(record, entries).items():
            entry["parts"][part] += value
        entry["parts"]["commit"] += record["size"] * shares.get(record["group"], 0.0)
    groups = set(record["group"] for record in found if record["type"] == COMMIT)
    return result, len(groups), sum(record["size"] for record in found)


def plain(value):
    if isinstance(value, set):
        return len(value)
    if isinstance(value, dict):
        return {str(key): plain(item) for key, item in value.items()}
    if isinstance(value, float):
        return round(value, 1)
    return value


def read(path):
    with open(path, "rb") as handle:
        return handle.read()


def main(arguments):
    if len(arguments) not in (3, 4) or arguments[0] not in ("calls", "idle") or (arguments[0] == "idle" and
                                                                               len(arguments) != 4):
        sys.stderr.write(__doc__.split("\n\n")[1] + "\n")
        return 2
    data = read(arguments[1])
    entries = parse_entries(read(arguments[2]).decode())
    after = len(read(arguments[3])) if len(arguments) == 4 else HEADER_BYTES
    if arguments[0] == "calls":
        calls = calls_of(data, entries, after)
        count, close = closes_of(data, entries, after)
        print(json.dumps(plain(average(calls, close, count)), indent=1, sort_keys=True))
        return 0
    ticks, groups, stored = ticks_of(data, entries, after)
    print(json.dumps(plain({"ticks": ticks, "groups": groups, "bytes": stored}), indent=1, sort_keys=True))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

"""Reading the files the runners keep: the new raw event file (lib/rt/rawfile/README.md) and the old log
(lib/rt/dlog/README.md), for plan/wave5/port.md 4.9 M2 to M4.

A step of the new file is a record whose `cause` is 0 (an input, a routed record, a start) and the records after it
whose `cause` is not 0. A call is the step of its `http.received` and every step a record of the call's steps caused
in another system (a RECEIVED record names its origin), so it runs from the request to the last `http.send`; each
group's COMMIT is shared among the group's steps by their bytes."""
import collections
import struct

HEADER_BYTES = 64
EVENT = 1
RECEIVED = 2
COMMIT = 4
COMMIT_BYTES = 40
OLD_HEADER_BYTES = 32
OLD_RECORD_BYTES = 104


def kind_names(plan_text):
    """The `kind <system> <kind> <name>` lines of `phase3_new plan` as {(system, kind): name}."""
    names = {}
    for line in plan_text.splitlines():
        words = line.split()
        if len(words) == 4 and words[0] == "kind":
            names[(int(words[1]), int(words[2]))] = words[3]
    return names


def records(data, names):
    """Every record of a new event file, in file order, with its group number."""
    found = []
    offset = HEADER_BYTES
    group = 0
    while offset + 16 <= len(data):
        size, system, kind_of_record, detail = struct.unpack_from("<4xIHBxI", data, offset)
        if size < 16 or offset + size > len(data):
            raise ValueError("a record at offset %d does not fit the file" % offset)
        record = {"offset": offset, "size": size, "type": kind_of_record, "system": system, "group": group}
        if kind_of_record in (EVENT, RECEIVED):
            head = offset + 16 + (16 if kind_of_record == RECEIVED else 0)
            _, kind, _, seq, cause, _ = struct.unpack_from("<IHHQQq", data, head)
            record.update(kind=kind, seq=seq, cause=cause, name=names.get((system, kind), str(kind)))
            if kind_of_record == RECEIVED:
                record["origin"] = (detail, struct.unpack_from("<Q", data, offset + 16)[0])
        if kind_of_record == COMMIT:
            group += 1
        found.append(record)
        offset += size
    return found


def steps_of(found):
    steps = []
    where = {}
    for record in found:
        if record["type"] not in (EVENT, RECEIVED):
            continue
        if record["cause"] == 0 or not steps:
            steps.append({"records": [], "parent": None})
        steps[-1]["records"].append(record)
        where[(record["system"], record["seq"])] = len(steps) - 1
    for step in steps:
        first = step["records"][0]
        if first["type"] == RECEIVED:
            step["parent"] = where.get(first["origin"])
    return steps


def commit_shares(found):
    """The COMMIT bytes each group adds per byte of its records."""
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


def call_bytes(data, names):
    """The stored bytes of every call, in request order: its steps' records and their share of COMMIT records."""
    found = records(data, names)
    steps = steps_of(found)
    shares = commit_shares(found)
    totals = collections.OrderedDict()
    for index, step in enumerate(steps):
        if step["records"][0]["name"] == "http.received":
            totals[index] = 0.0
    for index, step in enumerate(steps):
        root = root_of(steps, index)
        if root in totals:
            totals[root] += sum(record["size"] * (1.0 + shares.get(record["group"], 0.0)) for record in step["records"])
    return list(totals.values())


def stored_records(data):
    """EVENT and RECEIVED records of a new event file."""
    return sum(1 for record in records(data, {}) if record["type"] in (EVENT, RECEIVED))


def largest_steps(data, names, after_name="http.received"):
    """Per system, the largest bytes a step emitted (its records after the first), from the first `after_name` step on."""
    largest = collections.Counter()
    started = False
    for step in steps_of(records(data, names)):
        first = step["records"][0]
        started = started or first["name"] == after_name
        if started:
            emitted = sum(record["size"] for record in step["records"][1:])
            largest[first["system"]] = max(largest[first["system"]], emitted)
    return dict(largest)


def old_records(data):
    """Records of an old log: a 32-byte header and 104-byte records."""
    return max(len(data) - OLD_HEADER_BYTES, 0) // OLD_RECORD_BYTES

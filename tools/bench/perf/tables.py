#!/usr/bin/env python3
"""The tables of plan/wave5/perf.md from the measures perf.py wrote.

usage: tables.py <work>/perf/perf.json"""
import json
import sys

PARTS = ["frame", "origin", "head", "fixed", "tail", "padding", "commit"]
ROLES = ["request", "reply", "answer", "facts", "connection"]
TYPED_ACTIONS = ("add", "update", "remove", "book", "cancel", "reinstate", "get", "list")


def role_of(kind):
    """The role of a stored record in a call, from its system and name as attribute.py writes them."""
    words = kind.split()
    name = words[-1]
    if name in ("http.received", "call.asked") or name.startswith("call.request_"):
        return "request"
    if name in ("call.reply", "http.send"):
        return "reply"
    if name.endswith(".answered"):
        return "answer"
    if name in ("mcpserve.pending", "io.line", "http.closed"):
        return "connection"
    if name.split(".")[-1] in TYPED_ACTIONS:
        return "request"
    return "facts"


def number(value):
    return "{:,.0f}".format(value)


def row(cells):
    return "| " + " | ".join(cells) + " |"


def header(cells):
    return [row(cells), row(["---"] * len(cells))]


def parts_table(found):
    lines = header(["Action", "Calls", "Bytes a call", "Records", "Groups"] + PARTS)
    for action, measure in found.items():
        cells = [action, number(measure["calls"]), number(measure["bytes"]), "%.1f" % measure["records"],
                 "%.1f" % measure["groups"]]
        lines.append(row(cells + [number(measure["parts"].get(part, 0)) for part in PARTS]))
    return lines


def roles_table(found):
    lines = header(["Action", "Bytes a call"] + ROLES + ["front", "venue"])
    for action, measure in found.items():
        roles = dict.fromkeys(ROLES, 0.0)
        for kind, value in measure["kinds"].items():
            roles[role_of(kind)] += value
        systems = [number(measure["systems"].get(name, 0)) for name in ("front", "venue")]
        lines.append(row([action, number(measure["bytes"])] + [number(roles[name]) for name in ROLES] + systems))
    return lines


def kinds_table(measure):
    lines = header(["Record (system, kind)", "Role", "Bytes a call"])
    for kind, value in sorted(measure["kinds"].items(), key=lambda item: -item[1]):
        lines.append(row([kind, role_of(kind), "%.1f" % value]))
    return lines


def drive_table(found):
    lines = header(["Drive", "Calls a second, real file", "Syncs a call", "Bytes written a call",
                    "Calls a second, simulated", "Turns"])
    for label, measure in found.items():
        lines.append(row([label, "%.1f" % measure["calls_a_second"], "%.2f" % (measure["calls_fsyncs"] / measure["calls"]),
                          number(measure["calls_written"] / measure["calls"]),
                          number(measure["sim"]["calls_a_second"]), number(measure["turns"])]))
    return lines


def idle_table(found):
    lines = header(["System", "Tick records an hour", "Groups", "Bytes an hour"] + PARTS + ["Bytes a day"])
    for system, measure in found["ticks"].items():
        cells = [system, number(measure["records"]), number(measure["groups"]), number(measure["bytes"])]
        cells += [number(measure["parts"].get(part, 0)) for part in PARTS]
        lines.append(row(cells + [number(measure["bytes"] * found["day_scale"])]))
    lines.append(row(["all", "", number(found["groups"]), number(found["bytes"])] + [""] * len(PARTS) +
                     [number(found["bytes"] * found["day_scale"])]))
    return lines


def replay_table(found):
    lines = header(["Pass", "Records", "Seconds", "Records a second"])
    for name in ("verify", "fold"):
        measure = found[name]
        lines.append(row([name, number(measure["records"]), "%.4f" % measure["seconds"],
                          number(measure["records_a_second"])]))
    lines += [""] + header(["Symbol (perf, cycles)", "Share"])
    lines += [row([entry["symbol"], "%.2f%%" % entry["share"]]) for entry in found["profile"]]
    return lines


def callgrind_table(found):
    total = found["inclusive"]["total"]
    lines = header(["Function", "Inclusive instructions", "Share", "Exclusive instructions", "Share"])
    for site, value in sorted(found["inclusive"].items(), key=lambda item: -item[1]):
        if site == "total":
            continue
        alone = found["exclusive"].get(site, 0)
        lines.append(row([site, number(value), "%.2f%%" % (100.0 * value / total), number(alone),
                          "%.2f%%" % (100.0 * alone / total)]))
    lines.append(row(["all", number(total), "100%", number(found["exclusive"]["total"]), ""]))
    return lines


def digest_table(found):
    lines = header(["Digest of %s bytes" % number(found["bytes"]), "Seconds", "Bytes a second"])
    for kind in ("crc", "words"):
        lines.append(row([kind, "%.6f" % found[kind]["seconds"], number(found[kind]["bytes_a_second"])]))
    return lines


def render(measures):
    sections = []
    if "bytes" in measures:
        sections += [["## Bytes by part"], parts_table(measures["bytes"]), ["## Bytes by role"],
                     roles_table(measures["bytes"])]
        for action in ("people.update", "reservations.book", "people.list"):
            sections += [["## Records of " + action], kinds_table(measures["bytes"][action])]
    for key, title, table in (("drive", "Drive", drive_table), ("idle", "Idle hour", idle_table),
                              ("replay", "Replay", replay_table), ("callgrind", "Callgrind", callgrind_table),
                              ("digest", "Digest", digest_table)):
        if key in measures:
            sections += [["## " + title], table(measures[key])]
    return "\n".join("\n".join(section) + "\n" for section in sections)


def main(arguments):
    if len(arguments) != 1:
        sys.stderr.write(__doc__.split("\n\n")[1] + "\n")
        return 2
    with open(arguments[0]) as handle:
        sys.stdout.write(render(json.load(handle)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

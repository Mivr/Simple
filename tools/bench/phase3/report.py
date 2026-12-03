"""plan/wave5/phase3-measure.md: the tables of plan/wave5/port.md 4.9, filled from the measures `bench.py` keeps.

TABLES names every table, its columns and its rows; `render` fills them and `check` (the report's test) finds every
row and a figure in every cell of it. A cell that could not be measured reads `not measured` and has one line under
its table that says why."""
import re

NOT_MEASURED = "not measured"
NONE = "—"

M1_ROWS = ["people", "reservations", "both", "also reported, not compared"]
M2_ROWS = ["W1 calls per second, simulated file system", "W1 calls per second, real file",
           "W2 calls per second, simulated file system",
           "stored records per W1 call (EVENT and RECEIVED records; the old log's records)",
           "nanoseconds per stored record, W1, simulated",
           "replay of the W1 file: records per second (old `hub_replay` of the old log; new `evreplay_run` verifying, "
           "and `fold_only`)",
           "refold of the W1 file: milliseconds per MiB (`evhost_open`)"]
ACTIONS = ["people.list", "people.add", "people.update", "people.remove", "reservations.list", "reservations.get",
           "reservations.update", "reservations.cancel", "reservations.reinstate", "reservations.book"]
M3_FIXED = ["bytes per `people.update`", "bytes per `reservations.book`", "bytes per read call (`people.list`)"]
M3_MORE = ["bytes per `%s`" % action for action in ACTIONS
           if action not in ("people.update", "reservations.book", "people.list")]
M3_IDLE = ["bytes per idle hour, phase 3 (3 bindings)", "bytes per idle day from ticks, whole application (15 bindings)",
           "bytes per idle day from connector polls (M3b; phase 3 reports the prediction, T677a–c measure it)",
           "bytes per idle day, whole application, ticks and polls"]
M3_ROWS = M3_FIXED + M3_MORE + M3_IDLE
M3B_ROWS = ["d1", "icash", "viva", "all three"]
M4_BOUND_ROWS = ["static step bound (`evplan`, the largest start kind)", "`step_bytes` (the budget)",
                 "largest step seen in W1 (bytes the step emitted)"]
M4_MARK_ROWS = ["F", "S", "D", "P"]

TABLES = [
    ("M1. Code lines", ["Set", "Packages", "Old", "Predicted (4.6)", "Measured", "Of it glue", "Old test lines",
                        "Measured test lines"], M1_ROWS, ["Measured", "Of it glue", "Measured test lines"]),
    ("M2. Speed", ["Figure", "Old", "New", "Ratio"], M2_ROWS, ["Old", "New", "Ratio"]),
    ("M3. Stored bytes", ["Figure", "Old", "New", "Predicted", "Ratio"], M3_ROWS, ["Old", "New", "Ratio"]),
    ("M3b. Connector polls on an idle server", ["Connector", "Pulls a day while idle (periods of 4.7)",
                                                "Bytes a pull, predicted", "Bytes a day, predicted", "Measured by"],
     M3B_ROWS, ["Bytes a day, predicted"]),
    ("M4. Bounds", ["Figure", "Venue", "Front", "Predicted (4.8), Venue", "Predicted (4.8), Front"], M4_BOUND_ROWS,
     ["Venue", "Front"]),
    ("M4. Marks of the phase 3 application", ["Mark", "Computed", "Predicted (4.8)"], M4_MARK_ROWS, ["Computed"]),
]

M1_PACKAGES = {
    "people": "old `people/people`, `people/peopletool`, `root/app/src/caller.c`; new "
              "`systems/venue/people/{catalog,people,people_ask,people_view}`, `systems/venue/shared/venue_people`",
    "reservations": "old `reservations/resv`, `reservations/resvtool`; new "
                    "`systems/venue/reservations/{catalog,resv,resv_change,reservations_ask,reservations_view}`",
    "both": "",
    "also reported, not compared": "`systems/venue/calendar/catalog`, `systems/venue/shared/venue_calendar`, "
                                   "`systems/venue/foreign`, `systems/venue/system`, `systems/front/**` (Front's table "
                                   "in `systems/front/system` included), `apps/club/**`",
}
M1_PREDICTED = {"people": (1181, 1590), "reservations": (3232, 3940), "both": (4413, 5530)}
M3_PREDICTED = {"bytes per `people.update`": "about 2,200 against 312",
                "bytes per `reservations.book`": "about 3,000 against 416",
                "bytes per read call (`people.list`)": "about 1,500", M3_IDLE[0]: "about 640,000",
                M3_IDLE[1]: "about 78,000,000", M3_IDLE[2]: "about 57,000,000", M3_IDLE[3]: "about 135,000,000"}
M3B = [
    ["d1", "`RESV_CHANGED` 1,440 (60 s); `EVENTS` and `SERIES` 144 each (600 s); `RESV_ALL` and `RESV_MISSING` 24 each "
           "(3,600 s)", "1,500 (empty change list); 100,000 (36 KB of events and 90 puts); 10,200; about 310,000 (300 "
           "reservations and their puts); 1,500", "about 25,500,000", "T677b"],
    ["icash", "`ITEMS` and `GROUPS` 144 each (600 s); `COMPLETED`, `DELETED`, `OPEN` 96 each (900 s idle); side pass 144 "
              "(600 s); logins", "195,000 (75 KB of items and 300 puts); 17,700; 1,500 each; 1,500", "about 31,000,000",
     "T677a"],
    ["viva", "`SALES` 48 (1,800 s idle); `WALLETS` 96 (900 s); `ACCOUNT_TXNS` 48 (1,800 s); `BENEFICIARIES` 4 (21,600 "
             "s); token 24", "1,500; 3,300; 1,500; 15,200; 1,200", "about 550,000", "T677c"],
    ["all three", "", "", "about 57,000,000", ""],
]
M4_PREDICTED = {"F": "9,502,944", "S": "13,705,480", "D": "20,971,520", "P": "34,677,000"}


def number(value, places=0):
    if value is None:
        return NOT_MEASURED
    return "{:,.{}f}".format(value, places)


def ratio(new, old, places=2):
    if new is None or old is None:
        return NOT_MEASURED
    if old == 0:
        return NONE
    return "{:,.{}f}".format(new / old, places)


def table(title, columns, rows, notes):
    lines = ["## " + title, "", "| " + " | ".join(columns) + " |", "|" + "---|" * len(columns)]
    lines += ["| " + " | ".join(cells) + " |" for cells in rows]
    lines += [""] + ["- " + note for note in notes] + ([""] if notes else [])
    return lines


def m1_rows(measures):
    counted = measures["lines"]
    rows = []
    for name in M1_ROWS[:3]:
        old, predicted = M1_PREDICTED[name]
        new = counted[name]["new"]
        rows.append([name, M1_PACKAGES[name], number(old), number(predicted), number(new["code"]), number(new["glue"]),
                     number(counted[name]["old"]["tests"]), number(new["tests"])])
    also = counted["also"]["new"]
    rows.append([M1_ROWS[3], M1_PACKAGES[M1_ROWS[3]], NONE, NONE, number(also["code"]), number(also["glue"]), NONE,
                 number(also["tests"])])
    return rows


def m2_rows(measures):
    speed = measures["speed"]
    rows = []
    for key, label in zip(["w1_sim", "w1_real", "w2_sim", "records", "nanoseconds"], M2_ROWS[:5]):
        places = 1 if key == "records" else 0
        old, new = speed[key]["old"], speed[key]["new"]
        rows.append([label, number(old, places), number(new, places), ratio(new, old)])
    replay = speed["replay"]
    rows.append([M2_ROWS[5], number(replay["old"]), "verifying %s; `fold_only` %s" % (
        number(replay["verify"]), number(replay["fold"])), "%s; %s" % (
        ratio(replay["verify"], replay["old"], 4), ratio(replay["fold"], replay["old"]))])
    refold = speed["refold"]
    rows.append([M2_ROWS[6], number(refold["old"], 1), number(refold["new"], 1), ratio(refold["new"], refold["old"])])
    return rows


def m3_rows(measures):
    stored = measures["bytes"]
    rows = []
    for label in M3_ROWS:
        old, new = stored[label]["old"], stored[label]["new"]
        rows.append([label, number(old), number(new), M3_PREDICTED.get(label, NONE), ratio(new, old)])
    return rows


def m4_rows(measures):
    plan = measures["plan"]
    seen = measures["largest"]
    bound = ["static step bound (`evplan`, the largest start kind)", number(plan["venue"]["bound"]),
             number(plan["front"]["bound"]), "at least 2,228,784 (a routed `call.request_1`)",
             "855,368 (`clock.tick`) plus about 135,000"]
    budget = ["`step_bytes` (the budget)", number(plan["venue"]["step_bytes"]), number(plan["front"]["step_bytes"]),
              "4,194,304", "1,048,576"]
    largest = ["largest step seen in W1 (bytes the step emitted)", number(seen["venue"]), number(seen["front"]), NONE,
               NONE]
    marks = [[mark, number(plan["marks"][mark]), M4_PREDICTED[mark]] for mark in M4_MARK_ROWS]
    return [bound, budget, largest], marks


def render(measures):
    lines = ["# Phase 3 measurement", ""]
    lines += table(TABLES[0][0], TABLES[0][1], m1_rows(measures), [])
    lines += table(TABLES[1][0], TABLES[1][1], m2_rows(measures), [])
    lines += table(TABLES[2][0], TABLES[2][1], m3_rows(measures), measures.get("unmeasured", []))
    lines += table(TABLES[3][0], TABLES[3][1], M3B, [])
    bounds, marks = m4_rows(measures)
    lines += table(TABLES[4][0], TABLES[4][1], bounds, [])
    lines += table(TABLES[5][0], TABLES[5][1], marks, [])
    return "\n".join(lines).rstrip("\n") + "\n"


FIGURE = re.compile(r"[0-9]")


def cells_of(line):
    return [cell.strip() for cell in line.strip().strip("|").split("|")]


def sections(text):
    """{title: [row cells]} of every table under a `## ` heading."""
    found = {}
    title = None
    for line in text.splitlines():
        if line.startswith("## "):
            title = line[3:]
            found[title] = {"rows": [], "notes": [], "columns": None}
        elif title is not None and line.startswith("|") and not line.startswith("|---"):
            cells = cells_of(line)
            if found[title]["columns"] is None:
                found[title]["columns"] = cells
            else:
                found[title]["rows"].append(cells)
        elif title is not None and line.startswith("- "):
            found[title]["notes"].append(line[2:])
    return found


def check(text):
    """Every table of TABLES with its columns and rows, and in every measured column of a row a figure, or `not
    measured` with a line under the table that names the row, or a ratio `—` where the old figure is 0. Returns the
    problems found."""
    problems = []
    found = sections(text)
    for title, columns, rows, measured in TABLES:
        if title not in found:
            problems.append("no table " + title)
            continue
        problems += check_table((title, columns, rows, measured), found[title])
    return problems


def check_table(spec, found):
    title, columns, rows, measured = spec
    problems = []
    if found["columns"] != columns:
        problems.append("%s: columns %r" % (title, found["columns"]))
    labels = [cells[0] for cells in found["rows"]]
    if labels != rows:
        problems.append("%s: rows %r" % (title, labels))
    for cells in found["rows"]:
        if len(cells) != len(columns):
            problems.append("%s: row %s has %d cells" % (title, cells[0], len(cells)))
            continue
        row = dict(zip(columns, cells))
        problems += ["%s: %s, %s: %s" % (title, cells[0], column, why)
                     for column in measured for why in [cell_problem(row, column, found["notes"])] if why]
    return problems


def cell_problem(row, column, notes):
    cell = row[column]
    label = next(iter(row.values()))
    if cell == NOT_MEASURED:
        return "" if any(note.startswith(label + ": not measured") for note in notes) else "no line says why"
    if column == "Ratio" and cell == NONE:
        return "" if row.get("Old") == "0" else "a ratio is missing"
    return "" if FIGURE.search(cell) else "no figure"

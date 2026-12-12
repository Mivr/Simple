# tools/parity/case: cases, transcripts and the comparing program

The parity proof of `plan/wave5/port.md` section 6 runs one scripted session, a **case**, on the old server
(`tools/parity/old`, T600b) and on the new one (`tools/parity/new`, T600c). Each runner writes a **transcript**; the
dump tools (`tools/dump/old`, `tools/dump/new`) print the state each side folded; `parity_compare` judges the case.
This package holds the case format and its parser, the transcript line writer, captures with `$NAME`
substitution, the accepted differences of 6.4 and the comparing program. Contract: the T600a row of port.md 11.1,
sections 6.1 and 6.4, decision D18, ruling AI4.

Everything but the program is pure: the caller gives the bytes and the storage, nothing is read or allocated.

## Interface

| Declaration | What it does |
|---|---|
| `case_read(file, bytes, why)` | Reads a case into `file` (caller storage, about 1.5 MB). `CASE_OK`; `CASE_E_ARG` (NULL `file` or `why`, NULL bytes with a length; nothing touched); `CASE_E_TOO_LARGE` (over 1,048,576 bytes); `CASE_E_INVALID` (a refused line). A refusal appends its text to `why` and leaves `file` with no step, no capture name and no text |
| `case_text(file, span)` | The bytes of a span of `file`, decoded; `{NULL, 0}` for a span outside the text |
| `case_values_clear(values)` | Empties every captured value |
| `case_capture_take(file, index, reply, values)` | Runs capture step `index` (0-based) on `reply`: true and the value set, or false and the value emptied. False without a change for a step that is not a capture |
| `case_substitute(file, values, span, out)` | Appends the span with every `$NAME` replaced by its value, `$$` by `$`; false on overflow of `out` or an unknown name |
| `case_put_head(out, id)` | Appends the transcript's first line, `case <id>` |
| `case_put_line(out, step, is_error, text)` | Appends one transcript line, `<step> <0 or 1> <escaped text>` |
| `case_put_escaped(out, text)` | Appends `text` escaped as a transcript escapes it |
| `casecmp_read(accepted, bytes, why)` | Reads a file of accepted differences into caller storage; texts and results as `case_read` (limit 4,194,304 bytes) |
| `casecmp_run(input, accepted, counts, report)` | Compares two transcripts and two dumps of one case; `CASECMP_PASS`, `CASECMP_FAIL`, or `CASECMP_E_ARG` (a NULL pointer, a NULL text with a length, a case id outside the id rule) |
| `casecmp_program(count, arguments, report)` | The program: reads the five files named on its command line and judges; exit 0, 1 or 2 |

Every span of a read case points into the case's own decoded text (`file->text`), so the input bytes may be freed.
Steps past `step_count` are unspecified.

## The case format

One statement per line; a line ends with LF (the last may lack it). Empty lines and lines that start with `#` are
skipped. A line holding NUL or CR is refused. Words are separated by exactly one space; no line ends with a space
(the arguments of `call` excepted, which are taken as they are).

| Line | Meaning |
|---|---|
| `case <id>` | the first statement, exactly once; id 1 to 64 bytes of `A-Z a-z 0-9 _ . -` |
| `at <seconds>` / `at +<seconds>` | sets the case clock (Unix seconds, 0 to 253,402,300,799), or moves it forward; the clock may be set back; not a step |
| `call <credential> <form> <arguments>` | an MCP `tools/call` |
| `tools/list [<credential>]` | the MCP `tools/list` request; no credential is `-` |
| `initialize [<credential>]` | the MCP `initialize` request |
| `ticks <n>` | `n` clock ticks, 1 to 86,400, one a second: the clock moves `n` seconds |
| `answer <service> <operation> <status> <body>` | a scripted outside answer: service and operation 1 to 64 bytes of `a-z 0-9 _ . -` (starting with a letter or digit), status 100 to 599, body `-` (none) or a relative path of at most 255 bytes of `A-Z a-z 0-9 _ . - /` with no empty, `.` or `..` part, read from the case file's directory |
| `crash` | the server dies and starts again on what it stored |
| `capture <NAME> <before> <after>` | takes a value from the last reply into `$NAME` |

Every statement but `case` and `at` is a **step**; steps are numbered from 1 in file order, at most 4,096. Each step
keeps its source line and its **time**: the clock when the step starts. A step before the first `at` is refused.

**Credential:** `-` (no identity header), `token:<name>` (the fixture token of `tools/parity/keys` named by an email
or a label, at most 512 bytes), or `raw:<text>` (the header's exact text; `raw:""` is a present, empty header).

**Form:** `<family>.<action>` (`people.list`) or an old tool name (`list_people`); each name 1 to 64 bytes of
`a-z 0-9 _` starting with a letter.

**Arguments:** the rest of the line, byte for byte, at least one byte and not starting with a space; they need not
be JSON (a sweep sends broken JSON on purpose) and cannot hold LF, CR or NUL. `$NAME` (`A-Z` then `A-Z 0-9 _`, at
most 32 bytes in all) is replaced by a captured value at run time, and must be captured by an earlier step or the
line is refused; `$$` is a `$`; a `$` followed by anything else is itself.

**Words** (token names, raw texts, the texts of a capture) are bare (bytes above space, no `"`, no `\`, not DEL) or
quoted: `"..."` with the escapes `\\`, `\"`, `\n`, `\r`, `\t` and `\xHH`; a control byte inside quotes must be
escaped.

**Capture:** NAME is `A-Z` then `A-Z 0-9 _`, 1 to 32 bytes; at most 64 names per case; the same name may be captured
again. `before` may be empty (`""`), `after` may not. A capture needs an earlier reply step (`call`, `tools/list`,
`initialize`); the runner hands it the text of the last one. The value is the first non-empty run of at most 256
bytes, with no LF, that follows an occurrence of `before` (taken from the left; an empty `before` matches only at the
start of the reply) and is directly followed by `after`; for one occurrence the shortest such run is taken. So
`capture ID "person " ": Bob;"` finds the id of Bob's line, and `capture N "" " "` the first word of the reply. A
capture that finds nothing empties its name.

Example:

```
case people-add
at 1767225600
call token:a@example.com people.add {"name":"Ann Example","email":"ann@example.com"}
capture P_ID "person " ":"
call - list_people {}
ticks 60
crash
call raw:garbage people.update {"person":$P_ID,"name":"Ann B"}
```

## Refusals

The first refused line wins; the text is `line <n>: <reason>` with lines counted from 1, blank and comment lines
included. Whole-file texts: `the case is larger than 1048576 bytes`, `the case has no case line`, `the case has no
step`. Every reason is a fixed text, but for an unknown `$NAME`, which names it. The texts are pinned in
`tests/case_refusal_test.c`.

## Transcripts

A transcript is the first line `case <id>` and then one line per step, in step order, ended by LF:
`<step> <flag> <text>` with the flag `1` when the answer is an error (`isError`, or a JSON-RPC error) and `0`
otherwise. The runners write it with `case_put_head` and `case_put_line` and fill it as follows:

| Step | Flag and text |
|---|---|
| `call` | `isError` and the reply text |
| `tools/list`, `initialize` | `0` and the result as the runner prints it, `1` for an error answer |
| `capture` | `0` and the value, or `1` and an empty text when nothing was found |
| `ticks`, `answer`, `crash` | `0` and an empty text |

The text is escaped: `\` as `\\`, LF as `\n`, CR as `\r`, TAB as `\t`, every other byte below 0x20 and 0x7F as
`\xHH` (lower case); every other byte, UTF-8 included, is written as it is. So a transcript line never holds a
control byte and the same reply always gives the same bytes.

## Comparing

`parity_compare <case id> <old transcript> <new transcript> <old dump> <new dump> <accepted differences>` prints a
report on standard output and exits 0 when the case passes, 1 when it fails, 2 for a usage error, an unreadable file,
a file over 8,388,608 bytes, a refused accepted-differences file or a case id outside the rule. Files with no
accepted difference may be empty.

The case passes only when every line is equal or is matched by one accepted entry:

- each transcript and each dump ends with LF unless it is empty;
- the first line of each transcript is `case <id>` for the case id given;
- transcript line `k + 1` of each side is a well-formed line of step `k` (`k`, a space, `0` or `1`, a space); a
  malformed line differs even when both sides wrote it;
- the steps are compared line for line, then the dumps line for line; a line one side lacks differs and is never
  accepted;
- a differing line is accepted by an unused entry whose case id, place, old line and new line all equal it exactly:
  for a step the entry's step number, for a dump line the entry's selector, which must equal the first word (the
  bytes before the first space) of both dump lines. An entry accepts one line; a second equal difference needs a
  second entry. A dump entry whose two lines are `exchange` lines of different calls (service or operation, the
  second and third words) is a reorder; `casecmp_read` refuses it unless both lines are GET reads (fifth word `GET`),
  so no write or state-changing call is ever accepted as moved (ruling CU1).
- a dump entry of selector `exchange` may name a class after its selector (ruling CU7): `case <id> dump exchange
  poll-edge` or `case <id> dump exchange restart-cut`. Only a classed entry may write `none` for a side, and it then
  accepts a line that side lacks (never both sides). A `poll-edge` entry always names one lacking side; a
  `restart-cut` entry may also pair two different calls, writes included. Both are generated by `tools/parity/settle`
  for its explained classes; any other line one side lacks stays a difference.
- a dump or step entry may also name the class `lead` with a ruling and a written cause (rulings CU8, CU10, CU11):
  `case <id> dump <selector> lead CU<n> <cause>` or `case <id> step <n> lead CU<n> <cause>`. It pairs its two lines
  exactly, as a plain entry does; on an `exchange` entry it may write `none` for one side (never both, the other an
  exchange) and may pair two different calls, so a whole case the lead rules on can be named (ruling CU11 point 4, confirmed in CU12 inside the lead class
  only). A lead dump entry names each line whole: its selector is the first word of every line it names. A plain entry
  (no class) never writes `none`; casecmp refuses it when it reads the file. The lead entries of a file name at most five cases, and
  `tools/parity/accepted/tests/accepted_test.c` holds the whole trial to five cases. Only the lead writes them, for a
  difference whose every second has one named cause.
- `case <id> dump exchange unanswered-repeat <n>` with `old none` and the new line (rulings CU9, CU10, for d1): the new
  dump line `n` must be that line, an `exchange` of status 0 whose nearest exchange of the same call before or after
  it has the same request (method, path and body). The cold pull's empty-cursor poll (a request whose `"params":[`
  holds only empty strings) is never that neighbour: the scan looks past it to the next poll of the call on that side
  (ruling CU11 point 2). casecmp skips that one new line, and every other dump line of the
  case must then match: no other dump entry is consulted for the case. One per case.

The report has one block per line that is not equal (`step 3: differs`, then `old: <line>` and `new: <line>`, or
`old none` for a missing line; `dump line 7 (people): accepted by the entry of accepted line 12`), and ends with
`pass: ...` or `fail: <d> differing, <e> equal, <a> accepted`.

## Accepted differences

`tools/parity/accepted/<family>.txt` (6.4) holds entries of three lines; blank lines and `#` lines may stand between
entries, never inside one:

```
case <id> step <n>
old <the exact old transcript line>
new <the exact new transcript line>

case <id> dump <selector>
old <the exact old dump line>
new <the exact new dump line>
```

The old and new lines are everything after `old ` and `new `, compared byte for byte; there is no pattern. Limits:
4,096 entries, steps 1 to 4,096, a selector of bytes above space other than DEL. Refusals read `accepted line <n>:
<reason>`.

## Limits

Case 1,048,576 bytes and 4,096 steps; ids, family, action, tool, service and operation names 64 bytes; token names
512 bytes; body paths 255 bytes; 64 capture names of 32 bytes, values of 256 bytes; ticks 86,400 a step; times up to
253,402,300,799. Program files 8,388,608 bytes each, report 1,048,576 bytes (cut with a note on standard error).

## Proof

- `case_read_test`: every step kind, times, credentials and forms, quoted words, captures, comments, the largest
  case.
- `case_refusal_test`: every refusal text with its line number, the limits, NULL arguments.
- `case_capture_test`: capture rules, the 256-byte value, captures again, substitution and its failures.
- `case_transcript_test`: the line format, stability, every byte value, overflow.
- `casecmp_test`: equal sides pass; a differing step or dump line fails; malformed transcripts fail; an accepted
  entry matches case, place and both lines exactly, once; a reorder entry is read only between two GET reads
  (`a_reorder_entry_is_accepted_only_between_two_reads`); a line one side lacks is accepted only by a classed entry,
  a class is read only on an exchange entry with one lacking side for `poll-edge`, a `restart-cut` entry may pair moved
  writes (`a_line_one_side_lacks_is_accepted_only_by_a_classed_entry`, `a_class_is_read_only_where_it_fits`,
  `a_restart_cut_entry_may_pair_moved_writes`); a lead entry needs a ruling and a cause, and lead entries in a file name at most
  five cases (`a_lead_entry_names_a_ruling_and_a_cause`, `lead_entries_may_name_at_most_five_cases`); an unanswered repeat skips one new line, needs its neighbour, matches strictly
  and is read only as written (`an_unanswered_repeat_skips_one_new_line`,
  `an_unanswered_repeat_needs_its_neighbour_and_matches_strictly`, `an_unanswered_repeat_is_read_only_as_written`,
  `an_unanswered_repeat_looks_past_the_cold_poll`); a lead entry may name an exchange one side lacks
  (`a_lead_entry_may_name_an_exchange_one_side_lacks`), and those forms stay inside the lead class
  (`the_lead_widening_stays_inside_the_lead_class`); an entry for another step, case, selector or line accepts
  nothing.
- `casecmp_program_test`: the program's exits and its refusals, on files under `$TMPDIR`.
- `case_read_fuzz`: `case_read` on any bytes and on any bytes after a valid case, checking every span, kind, time and
  limit, running every capture and substitution, writing the transcript and comparing it with itself (must pass);
  and `casecmp_read` plus `casecmp_run` on any bytes, split into four sides at NUL bytes.

## Layout

`case.h`, `casecmp.h`, `casecmp_program.h`: the interfaces. `src/case_read.c`: lines and keywords.
`src/case_words.c`: separators, bare and quoted words, the text arena, steps. `src/case_names.c`: the name rules.
`src/case_call.c`: `call`, credentials, forms, `tools/list`, `initialize`. `src/case_steps.c`: `case`, `at`, `ticks`,
`answer`, `crash`, `capture`. `src/case_capture.c`: captures and substitution. `src/case_transcript.c`: transcript
lines. `src/casecmp_read.c`, `src/casecmp_compare.c`: accepted differences and the comparison.
`src/casecmp_program.c`, `src/parity_compare.c`: the program. `tests/casekit.*`: the test kit.

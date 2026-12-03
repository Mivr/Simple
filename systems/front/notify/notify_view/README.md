# notify.view

The view module of Front's `notify` tool group (`plan/wave5/port.md` 4.1, 4.5 (notify row), D7, D24, D29, D35, D36, D43,
D12; rulings BB1, T1 to T4): it turns the one closing record `notify.answered` into the bytes a client gets, as one
`call.reply` of rows (`lib/view/rows`), with every reply text of the old `systems/club/notify/alerttool`. Front's `notify`
has no generic instance (D36), so the reply is `mcp`'s `call.reply` (`MCP_CALL_REPLY`), named by its absolute kind as a
module of Front's own subsystems may.

| Part | Content |
|---|---|
| module name | `notify.view`; descriptor `notify_view_module` (`src/notify_view_glue.c`) |
| handles | `notify.answered` (`NOTIFY_ANSWERED`, tail: the argument error text, or the internal-failure text of a refusal with reason 0) |
| emits | `call.reply` (`MCP_CALL_REPLY`, entry `call_reply_entry`), exactly one per answer, `conn` the answer's `call.ticket.conn` |
| reads | `notify.list` (`alerts_list`, through the selector functions of `alerts.h`), `front.people` (`front_people_name`) |
| state, selector, scratch | none; the module is pure |

## The answer fields this view reads (the contract for `notify_ask`, T631b, and `alerts`, T631a)

The tool is `call.ticket.tool`: 0 `list_notifications`, 1 `mark_notification_done` (the golden order).

| Tool | Outcome | Fields | Reply | `is_error` |
|---|---|---|---|---|
| 0 | `READ` | `show` 1 open, 2 done, 3 all; `from_day` (0 = not given); `to_day` (`INT32_MAX` = not given); `offset` 0..2048 | header, lines under the 24,000 byte budget, the "not shown" line, warnings | 0 |
| any | `BAD_ARGUMENTS` | the tail (`text_bytes` = tail length) | the tail, plus `\n` unless it ends with one (an empty tail is `\n`) | 1 |
| 1 | `CHANGED` | `notification` (must exist in the list), `note_given` | `Done: notification <n>.` (`; the note was not saved completely.` when `note_given` and the list holds no whole note), the line, `<k> open notification(s) left.` | 0 |
| 1 | `UNCHANGED` | `notification`, `note_given` | `Unchanged: notification <n> was already done by <person> <time>.`, the line, the "note was not saved" line when `note_given`, the open count | 0 |
| 1 | `REFUSED` | `reason` | reason 3 `Refused: there is no room left for notes (<room> bytes free); ...`; other reasons `Refused: the change is not valid (reason <n>); nothing changed.`; reason 0 with a tail shows the tail like an argument error; reason 0 without a tail is broken | 1 |

An unfiltered list asks `from_day` 0 and `to_day` `INT32_MAX`; a date given is shown clamped to 1970-01-01..2199-12-31.
The list header, lines, warnings and "not shown" line are the old texts byte for byte. Times use `ALERTS_UTC_OFFSET_S`.

Broken answers still get a reply so the call ends (T3, T4): a `text_bytes` unlike the tail, a tool above 1, an outcome the
tool cannot give, a list shape no tool gives (`show` outside 1..3, `from_day` above `to_day`), `CHANGED` or `UNCHANGED` for
a notification the list does not hold, a missing selector. Text: `notifications are not available.` for the list tool or
when a selector is missing (the old unbound text), else `Not marked: the change could not be recorded.` (both errors).
An argument error is shown even when a selector is missing, as the old order had it.

## Where the design was silent, and what was chosen

- `note incomplete` in a line now means a stored note the pool cannot hold (offset or length outside the pool); `alerts`
  never stores a half note, so a note that did not fit shows no note segment.
- `CHANGED` and `UNCHANGED` print the record as it is, open or done, as the old tool did (`a_command_that_produces_no_fact_answers_unchanged`).
- The old paging read 128 ids a call; this view reads 32 (stack frame limit), with the same output.
- The write parts, part refusals and submit failures of the old tool are gone (D10); their cases are ported to the stored
  answers that remain (see below). Old cases for the arguments and the table are `notify_ask`'s.

## Old tests

All 47 reply cases of `alerttool_examples_test`, `_line_test`, `_subject_test`, `_mark_test`, `_paging_test` and
`_warning_test` keep their names and strings (D24, BB1). Changed set-ups, same strings: the old note parts and the failed
submits become the stored answers (`a_long_note_goes_in_parts_and_is_shown_whole`, `a_part_refused_mid_note_leaves_the_notification_done`,
`a_failed_submit_is_reported_as_not_marked` is a refusal with reason 0 and no tail, `a_failed_note_part_submit_leaves_the_note_incomplete`);
the "submits" checks count the replies instead. `alerttool_args_test` and `_table_test` belong to `notify_ask` and Front's table.

New: `user_texts_are_written_as_alerttool_wrote_them` (every byte 0 to 255 in a title, a note and a name), the argument
text cases, `the_budget_line_appears_at_the_old_place`, `a_line_ending_exactly_at_the_limit_is_still_shown`, the broken
cases, the stored-value cases (T1: extreme times, nights, amounts, counts, offsets, note slices), the folded cases (a list
built by the real `alerts` folds reads as one built by hand), the reply cases and the wiring test (the module wired into
Front beside `mcp` and `alerts` in a bench plan).

## Files

| File | Content |
|---|---|
| `notify_view.h` | shapes, keys, tool numbers, limits, the descriptor |
| `src/notify_view_glue.h`, `.c` | the glue of `runtime.md` 5.2: thunk, emit row, read rows, descriptor, emit and read functions |
| `src/notify_view_on.c`, `_plan.c` | the handler and the plan (which text, error or not) |
| `src/notify_view_put.c`, `_subject.c`, `_line.c` | dates, times, money, names; the subject of each kind; the notification line |
| `src/notify_view_list.c`, `_mark.c`, `_text.c` | the list (filter, paging, budget, warnings), the mark replies, argument and broken texts |
| `tests/notify_view_bench.c`, `.h` | the direct harness (the bench kit cannot name `mcp`'s kind, one subsystem only): states built by hand, answers, rendering |
| `tests/notify_view_folded.c`, `.h` | a kit over `alerts` and `front.people` that builds states by the real folds |
| `tests/notify_view_*_test.c` | examples, line, subject, mark, paging, warning, reply, text, broken, stored, budget, folded, wiring |
| `tests/notify_view_model*.c`, `.h`, `tests/notify_view_fuzz.c` | a model of the replies in standard C written from `alerttool` and the fuzz target: `notify.answered` with extreme fields over a 700 record list with extreme stored values, byte for byte |

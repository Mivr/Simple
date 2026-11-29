# resvtool: the tools of the reservations subsystem

The tool module of `reservations`: six MCP tools over the `resv` state module that let staff read the table
reservations of an event or a night, change, cancel and reinstate them, and book for a guest who called. Every change
is a request that waits for the website's reservation system; the answers show the reservations as they will be. The
contract is `plan/wave2/reservations.md` section 11 with `plan/wave2.md` sections 2, 4, 5, 8 and 11; rulings 12, 13,
16, 20, 22 and 33 change it. This file records the result and what was decided where the plan is silent.

## Toolset

`resvtool_toolset` = `"reservations"`, the tools in this fixed order (the index is in `CLUB_CALLED`), `ctx_bytes` =
`sizeof(resvtool_ctx_t)`, `bind`.

| # | tool | title | flags | commands, in order |
|---|---|---|---|---|
| 0 | `list_reservations` | List table reservations | `MCP_TOOL_READ_ONLY` | none |
| 1 | `get_reservation` | Show a table reservation | `MCP_TOOL_READ_ONLY` | none |
| 2 | `update_reservation` | Change a table reservation | 0 | `resv.request` (update), then the notes as `resv.request_text` parts |
| 3 | `cancel_reservation` | Cancel a table reservation | `MCP_TOOL_DESTRUCTIVE` | `resv.request` (cancel), then the reason parts |
| 4 | `reinstate_reservation` | Reinstate a table reservation | 0 | `resv.request` (reinstate) |
| 5 | `book_reservation` | Book a table | 0 | `resv.request` (book), then name, phone, email, notes parts |

`bind(ctx, env)` copies `*env`; it is false for a NULL `ctx` or `env`, and a NULL `env->call`, `env->slices.slice` or
`env->sink.submit`. Each call reads `RESV_SLICE_CORE`, `RESV_SLICE_TEXTS` and `CLUB_SLICE_CALENDAR` with
`club_slice`; one missing is the tool error `the reservations are not available`. `CLUB_SLICE_PEOPLE` is read for
the names in the history; without it a change shows `person <n>`.

A write submits `resv.request` with `person` and `at_utc` from `env->call`, reads the facts into `ctx->facts`
(`RESVTOOL_FACTS_CAP`), and when `resv.requested` came back sends each declared text in field order, parts in order,
owner `club_id_from_u32(change)`, stopping at the first part that is not stored.

## Limits

| what | value |
|---|---|
| party, arrival | `RESV_PARTY_MIN`..`RESV_PARTY_MAX` (2..6), `00:00`..`23:59` local |
| table, guest name, phone, email, notes, cancel reason | `RESV_TABLE_BYTES` 16 (1 or more), `RESV_NAME_MAX` 128 (1 or more), `RESV_PHONE_MAX` 32, `RESV_EMAIL_MAX` 128, `RESV_NOTES_MAX` 1,024, `RESV_CANCEL_REASON_MAX` 128 (1 or more) bytes |
| lines of one event per `list_reservations` call | `RESVTOOL_LIST_CAP` 64 |
| events of one night | `RESVTOOL_EVENTS_CAP` 8, the earliest by start |
| history lines in the record block | the newest `RESVTOOL_HISTORY_CAP` 32 |
| text of one answer | at most 24,000 bytes (ruling 16) |

Descriptions and schemas are `static const` structs whose numbers are digit characters computed from these
constants (`src/resvtool.c`, a `_Static_assert` on each number's width).

## Text

Plain text; every line ends with LF. Ids are canonical lowercase UUIDs. Times are local (`lib/fmt/eutime`,
`CLUB_UTC_OFFSET_S`) as `YYYY-MM-DD HH:MM` (ruling 13; `reservations.md` wrote ISO UTC); arrival is `HH:MM local`.
In a printed value a byte below 0x20 is a space and an empty value is `-`. Mark words: `in sync`, `change waiting`,
`last change failed`; status words `active`, `cancelled`, `not booked`; field words in the order `event, table,
party, arrival, notes, status, guest`.

- List line: `<id> | <HH:MM> | table <t> | party <n> | <guest name> | <status> | <mark>`. Event header: `<n>
  reservation(s) for event <id> "<name>", starts <time>.` (no name: no quotes; not a known event: `<id> (not in the
  calendar).`). By date: `<total> reservation(s) on <date> in <k> event(s).` then each event, or `No events on <date>.`
- The record block: `Reservation <id>: <mark>.`, then `event`, `table`, `party`, `arrival`, `status`, `name`, `phone`,
  `email`, `language`, `notes`, `created`, `updated`, `cancelled` (`-`, `<time> (<reason>)` or `time unknown
  (<reason>)`), `waiting for the website`, `changed on the website` (`<time> (<fields>)` or `-`), `history` (`none`
  or `<n> change(s)`, then `<m> older not shown.` when more than 32, then `change <id> | <time> | <name> | <kind> |
  <state>`; the name is `people_name`, or `person <n>`).
- A write that was recorded: `Requested; not yet on the website.` then the block.

## Paging (ruling 16)

The reservations of one call form one sequence: those of the event, or those of each event of the night in start
order, each in list order (arrival, table bytes, id bytes). `offset` skips that many. A call stops at the 65th line of
one event, or earlier at a line boundary when the text would pass 24,000 bytes less 200 for the closing line, and
then ends with `<m> more reservation(s) not shown; call list_reservations with offset <k> and the same other
arguments to see them.` An `offset` past the last reservation is an argument error naming the range. The record block
is at most about 10 KB (all texts at their limits and 32 history lines), so `get_reservation` and the write answers
are never cut.

## Errors and refusals

Arguments are checked in schema order before any command, after `arguments must be an object` and `unknown argument
<name>` (control bytes as spaces, cut at 64 bytes on a character with `...`); each failure is one line naming the
argument, `is_error` true. A missing required argument has the same message as a malformed one.

Every refusal is `is_error` true and starts with `Refused: ` (ruling 13): a `resv.rejected` answer with the lines of
`reservations.md` 11.8, or a rule checked here. Update, cancel and reinstate follow the line with the record block as
it is; a refused booking has the line only. A text part refused after `resv.requested` is `Refused: the <guest
name|phone|email|notes|reason> could not be stored (code <n>); the change will not be sent.`; a part whose submit
fails is the same line without `Refused: ` and the code; both then show the block (the next tick fails that change
with `texts incomplete`). A request whose submit fails or yields neither fact: `the change could not be recorded`.
Rejection texts carry table ids and codes only, never guest text.

## Decisions where the plan is silent or the rulings changed it

- A party size outside 2..6 and an arrival `HH:MM` with an hour of 24 or more are refused here before any command
  (`Refused: party size must be 2 to 6.`, `Refused: arrival must be between 00:00 and 23:59.`), so no
  `resv.rejected` enters the log. `party_size: an integer from 2 to 6` is for a value that is not a JSON integer;
  `arrival: expected HH:MM from 00:00 to 23:59` for one that is not two digits, `:`, and minutes 00..59.
- An event is known when `cal_event` returns an entry with `core.brand != 0` (ruling 20): `event_id: no event with
  this id` for a booking otherwise, `(not in the calendar)` in the text, and only known events count for a date.
- `list_reservations` takes `offset` (ruling 16). `get_reservation` keeps the 32-line history cap of the contract
  with its `<m> older not shown.` line; a 256-entry history has no paging argument.
- A booking by date takes the night's only known event; a night with more than one names their number.
- Scratch in `resvtool_ctx_t` (ruling 33): the facts of one submit, the views of one listing (`RESV_CAP +
  RESV_CHANGES_CAP`, enough for any offset), the history pointers and the events of one night. Nothing is kept
  between calls.

## Layout

- `resvtool.h`: the public header. `src/resvtool_internal.h`: what the sources share.
- `src/resvtool.c`: descriptions, schemas, the tool table, `bind` and the toolset.
- `src/resvtool_out.c` (start, errors, writers, local time, words), `src/resvtool_args.c` (argument checks and the
  local rules), `src/resvtool_submit.c` (the request and its text parts), `src/resvtool_answer.c` (outcome and refusal
  lines), `src/resvtool_block.c` and `src/resvtool_history.c` (the record block).
- Tools: `src/resvtool_list.c`, `src/resvtool_change.c` (get, update, cancel, reinstate), `src/resvtool_book.c`.
- `tests/rvtfx.h`, `tests/rvtfx.c`, `tests/rvtfx_words.c`: a hub of `people_module`, `cal_module` and `resv_module`
  filled with those modules' own commands (invented staff, events and guests), the bound toolset, a sink that can
  fail the n-th submit, the facts that reached the log, a JSON argument builder.
- Tests: `resvtool_table_test` (toolset, flags, limits in the texts, `tools/list` through `lib/fmt/mcp`),
  `resvtool_list_test`, `resvtool_get_test`, `resvtool_update_test`, `resvtool_cancel_test` (cancel, reinstate),
  `resvtool_book_test`, `resvtool_submit_test` (submit failures, a refused text part, the tick, the budget),
  `resvtool_args_test` (every argument error, bind, missing slices). `resvtool_args_fuzz` (`c_fuzz`): input bytes as
  the arguments of all six tools, raw or as the value of one known key over a seeded store; every answer is
  non-empty, at most 24,000 bytes, valid UTF-8 and ends with LF.

# alerttool: the tools of the notify subsystem

The tool module of `notify`: two MCP tools over the `alerts` state module that let any person, or an agent acting
for one, list the notifications the system raised and mark one done. The contract is `plan/wave3/notify.md` section
6 (with `plan/wave3.md` and the tool rules of `plan/wave2.md`); this file records the result and what was decided
where the contract is silent.

## Toolset

`alerttool_toolset` = `"notifications"`, the tools in this fixed order, `sizeof(alerttool_ctx_t)`, `bind`.

| # | tool | title | flags |
|---|---|---|---|
| 0 | `list_notifications` | List notifications | `MCP_TOOL_READ_ONLY` |
| 1 | `mark_notification_done` | Mark a notification done | `MCP_TOOL_DESTRUCTIVE \| MCP_TOOL_IDEMPOTENT` (6) |

`bind(ctx, env)` zeroes the context, copies `*env` and takes `NOTIFY_SLICE`, `NOTIFY_NOTES_SLICE` and
`CLUB_SLICE_PEOPLE` with `club_slice`. It is false, with the context zeroed, for a NULL `ctx` or `env`, a NULL
`env->call` and any missing slice. "Now" is `env.call->now_utc`, the caller `env.call->person`.

## Limits

| what | value |
|---|---|
| one answer | at most `ALERTTOOL_TEXT_BUDGET` 24,000 bytes; a list stops after a whole line, keeping `ALERTTOOL_NOT_SHOWN_RESERVE` 128 bytes plus the bytes of its warnings |
| ids read per `notify_list` call | `ALERTTOOL_PAGE_LINES` 128 (`ctx.ids`); the list asks again until the budget or the matches end |
| facts read back per command | `ALERTTOOL_FACTS_CAP` 2 (`ctx.facts`) |
| a note | 1 to `NOTIFY_NOTE_MAX` 160 bytes of UTF-8, no byte below 0x20 and no 0x7F; copied to `ctx.note` before sending |
| dates | `YYYY-MM-DD`, 2000-01-01 to 2099-12-31 |
| warnings | below `ALERTTOOL_NEARLY_FULL_PERCENT` 10 % free: `free * 100 < capacity * 10` |

The numbers 2048, 160 and 24000 in the descriptions and schemas are pinned to the constants with `_Static_assert` in
`src/alerttool.c`.

## Text

Every line ends with LF. Times are local `YYYY-MM-DD HH:MM` (`lib/fmt/eutime`, `CLUB_UTC_OFFSET_S`), a night is its
date, money is euro with two decimals, a minus sign when negative and ` EUR`. A person is `people_name`, or
`person <id>` when that is empty.

The notification line:

```
<id> | <open|done> | <kind words> | for <subject> | night <date|-> | amount <amount|-> | <title> | raised <time>[ | done by <person> <time>][ | note: <note>| note incomplete]
```

The subject of the four wave 3 kinds is `<subject words> <n>` (`night <date>` for a card income gap) when bytes
8..15 are zero and bytes 0..3 give n > 0, followed by `, since night <date>` when bytes 4..7 hold a night above 0.
The eight wave 4 kinds (`plan/wave4.md` section 10) read their layout:

| kind | subject bytes | shown |
|---|---|---|
| statement missing | 0 account, 1..4 month | `account 3, 2026-11` |
| fiscal reports missing | 0 device, 1..4 month | `device 2, 2026-11` |
| unmatched money, month not closed, schedule not approved | 0..3 month | `month 2026-11` |
| closed month changed | 0..3 month, 4 close count | `month 2026-11, close 2` |
| labour rule broken | 0..3 person, 4..7 week, 8 rule | `person 7, week of 2026-11-23, rule 3` |
| staffing rule failed | 0..3 night | `night 2026-11-28` |

A month must be the first day of a month and a week a Monday, each from 2000-01-01 to 2099-12-31, a night a day in
that range; the account, device, person, close count and rule must be above 0 and the bytes past the layout zero.
Any other subject is `subject <32 lowercase hex digits>`.

`list_notifications` answers `<n> open notifications` / `<n> done notifications` / `<n> notifications`, the date
range when given, `, newest first.` (`.` for none), the lines, `<k> more notifications not shown; call again with
offset <m> to see them.` when cut, then the warnings: the list full (2048) or room for fewer than a tenth of the
notifications, and room for fewer than a tenth of the note pool. It is never an error.

`mark_notification_done` answers `Done: notification <id>.` (or `...; the note was not saved completely.`),
`Unchanged: notification <id> was already done by <person> <time>.`, a `Refused: ` line or `Not marked: the
change could not be recorded.`; after `Done` and `Unchanged` come the line as the record now is, for `Unchanged`
with a note `The note was not saved: a done notification keeps what it has.`, and `<n> open notifications left.`

## Arguments

Checked in this order, each failure one line with `is_error` true and nothing submitted: `arguments: give a JSON
object.` (absent arguments count as `{}`), `unknown argument: <name>.`, each argument in schema order, then
`notifications are not available.` when the context is not bound. Numbers are read from the number text: digits
only. Unknown keys are refused, so a caller (such as a family layer) must strip keys of its own, like `action`.

## Decisions where the contract is silent

- **Not bound.** "No such record" needs the slice, so an unbound `mark_notification_done` skips that one check and
  answers `notifications are not available.` after the other argument checks.
- **Unknown argument names** are cut to 64 bytes on a character boundary and control bytes are shown as `?`, so the
  answer stays one line.
- **Counted words** follow the number in every counted phrase: `1 more notification not shown`, `room for 1 more
  notification`, `room for 1 more byte of notes`, `1 open notification left`.
- **A command answered with no fact** (`club_submit` OK, no `NOTIFY_DONE` and no `NOTIFY_REJECTED`) is answered
  `Unchanged` as the contract says, with the record as it is; if it is still open the person and time are those of
  an open record (`person 0 1970-01-01 02:00`). The real reactor answers no fact only for a record already done.
- **A subject with no words** (a kind not in `alerts.h`, only possible in a foreign log) is shown in hex.
- **Dates shown** are clamped to 1970-01-01..2199-12-31 so that any stored value prints as a date.
- A note part not answered by `NOTIFY_NOTE_SET`, or a failed submit of one, stops the parts; the record stays done
  and its line shows `note incomplete`.

## Layout

- `alerttool.h`: the public header (fixed). `src/alerttool_internal.h`: what the sources share.
- `src/alerttool.c`: descriptions, schemas, the tool table, `bind` and the toolset.
- `src/alerttool_args.c` (object, keys, numbers, dates, note), `src/alerttool_put.c` (writers, money, local time,
  names), `src/alerttool_subject.c` (the subject of each kind), `src/alerttool_line.c` (the notification line), `src/alerttool_submit.c` (commands and note parts),
  `src/alerttool_list.c`, `src/alerttool_mark.c` (the two tools).
- `tests/atfx.h`, `tests/atfx.c`: a hub of `people_module` and `alerts_module`, invented people, notifications
  replayed as facts, the bound toolset, a sink that can fail the n-th submit, forge a rejection or an empty answer
  and refuse the n-th note part, the facts that reached the log.
- Tests: `alerttool_table_test` (toolset, flags, exact descriptions and schemas, bind with each slice missing),
  `alerttool_args_test` (every argument error in order), `alerttool_examples_test` (the four examples of the
  contract, whole), `alerttool_line_test` (subjects of each kind, since night, hex, `-` fields, negative amounts,
  local time, done and note segments), `alerttool_subject_test` (each wave 4 kind's subject in the list and in the
  `Done` answer, and every layout that falls back to hex), `alerttool_mark_test` (each outcome with the fake sink and the real reactor),
  `alerttool_paging_test` (the budget, offsets, the header), `alerttool_warning_test` (the three warnings at their
  edges). `alerttool_fuzz` (`c_fuzz`): input bytes as the arguments of both tools, raw, as one key's value or in
  templates, over a seeded store; every call returns true with a non-empty answer of valid UTF-8 within 24,000
  bytes that ends with LF.

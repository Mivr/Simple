# sync.view

The view module of Outside's `sync` subsystem (`plan/wave5/port.md` 4.5, 4.7 and ruling D20, `plan/wave5/host.md` 5.2): it turns
the one closing record `sync.answered` into the bytes a client gets, as one `call.reply` of rows (`lib/view/rows`), with every
text of the old `systems/club/root/synctool`.

| Part | Content |
|---|---|
| module name | `sync.view`; descriptor `sync_view_module` (`src/sync_view_glue.c`) |
| handles | `sync.answered` (`SYNC_ANSWERED`, with its tail: the argument error text) |
| emits | `call.reply` (`SYNC_CALL_REPLY`), exactly one per answer, `conn` the answer's `call.ticket.conn` |
| reads | `outside.status` (last success, last failure, outcome, open call, skipped), `outside.venue` (waiting and failed reservation changes, through `outside_venue_counts`), `outside.money` (waiting and failed POS changes and category changes, through `outside_money_change_counts` and `outside_money_category_change_counts`, added saturating) |
| state, selector, scratch | none; the module is pure |

The tool is `call.ticket.tool`: 0 `get_sync_status`, 1 `sync_now` (`SYNC_TOOL_*`).

| Outcome | Text | `is_error` |
|---|---|---|
| `STATUS` (tool 0) | `4 outside systems.\n` and one status line for each of `pos`, `access`, `website`, `viva` (the old registry order) | 0 |
| `REQUESTED` (tool 1, `systems` 1 to 15) | `Requested a sync of <names>; it runs in the background.\n` (names joined by `, `) and the status line of each system in the bits of `systems`, in registry order | 0 |
| `BAD_ARGUMENTS` | the tail as it is | 1 |
| anything else | `Failed: the sync status is not available.` | 1 |

The status line is `<name>: last successful pull <time|never>; last failure <none|<time>: <words>|<words>>; waiting changes <w>;
failed changes <f>[; skipped records <s>]; <idle|a call is running now>.\n`, written as the old one was: time 0 is `never`, a
failure with no time and an outcome other than `not configured` is `none`, times are local time `YYYY-MM-DD HH:MM` (base offset
7,200 s with the European summer rule, `lib/fmt/eutime`) held between 1970-01-01 and 2199-12-31 23:59, the eight outcome words, any
other outcome `unknown outcome <n>`. Waiting and failed changes: `pos` from `outside.money`, `website` from `outside.venue`,
`access` and `viva` 0, as the old adapters reported.

"Broken" (the last row) is what only a stored record can be (ruling T3): a `text_bytes` unlike the tail's length, a tool above 1,
an outcome outside 1 to 3, `STATUS` for tool 1, `REQUESTED` for tool 0 or with `systems` 0 or above 15. A reply is still given so
the call ends. The text is the old tool's own "not available" error. A missing `outside.status` selector prints
`<name>: status unavailable.` as the old line did; it cannot happen in the system.

## Differences from the old text (for the parity cases to accept)

Texts the old tool could print and this view never does (the four systems are fixed, nothing is submitted through a sink): `No
outside systems are connected.`, `Refused: no outside systems are connected.`, `Failed: the sync request for <name> could not be
recorded; nothing more was requested.`, and `Failed: the sync status is not available.` as an unbound error (the same text is used
for a broken stored answer).

The four places where `outside.status` cannot give the old text (T671c); none can be rebuilt from the merged selectors, since each
needs a sync module's own state. Old text and new text of the affected line:

| Place | Old | New |
|---|---|---|
| `website` skipped records | `skipped records <n>` with n the skipped records of the last pull of each stream, summed | `skipped records <n>` with n accumulated over all pages since the last restart |
| Viva `SALES` call ends `TOO_LARGE` while the window can still be halved | no change of the line | `last failure <time>: the answer was too large` |
| iCash re-login past its limit turned `UNAUTHORIZED` | `last failure <time>: the credentials were refused` | the line is unchanged |
| iCash receipt skipped after three failed fetches | `skipped records <n+1>` | `skipped records <n>` |

Also, the waiting and failed counts are read from the copies at the moment of the answer; the old tool read the counts each sync
module had stored at its last tick, so a change made in the same second can show up one tick earlier.

## Files

| File | Content |
|---|---|
| `sync_view.h` | shapes, keys, constants, the descriptor |
| `src/sync_view_on.c` | the handler and the plan (which text, error or not) |
| `src/sync_view_line.c` | the status line, the status and requested answers |
| `src/sync_view_time.c` | the local time text |
| `src/sync_view_text.c` | names, outcome words, the bad-argument and broken texts |
| `src/sync_view_counts.c` | waiting and failed changes of each system |
| `src/sync_view_glue.h`, `src/sync_view_glue.c` | the glue of `runtime.md` 5.2: thunk, emit row, handler row, read rows, descriptor, emit function, read accessors |
| `tests/sync_view_bench.*` | the bench (a test kit): Outside with the four connector catalogs, `outside.foreign`, the three shared modules and this module; a direct harness |
| `tests/sync_view_status_test.c`, `_requested_`, `_counts_`, `_args_`, `_broken_`, `_stored_`, `_text_`, `_reply_` | the cases of the old status and now tests, per rule |
| `tests/sync_view_model*.c`, `sync_view_fuzz.c` | a model in standard C (its own date and summer-time arithmetic) and the fuzz target |

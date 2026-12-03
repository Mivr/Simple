# notify.ask

The argument module of Front's `notify` tools (`plan/wave5/port.md` 4.1, 4.5 and the T631b row of 11.3; `plan/wave5/host.md`
D36 and 5.1 its shape; `plan/wave5/arguments.md` "notifications" its order and texts). It reads the raw arguments of a
`list_notifications` or `mark_notification_done` call with `lib/view/args`, `argday`, `argpick` and `argtext` in the
order and with the texts of the old `alerttool` (`systems/club/notify/alerttool`), looks up what the old tool looked up
before it submitted (that the notification exists), and turns the call into one `notify.mark_done` or the closing
`notify.answered`.

Front's `notify` has no `call.unwrap` and no `declare.rows` (D7, host D36): this module handles `mcp`'s own envelope
kind `call.request_4` (`MCP_CALL_REQUEST_4`, 4108, Front is system 4 by AZ1) directly, in the step in which
`mcpserve.serve` emits it, and checks the address itself.

| Part | Content |
|---|---|
| module name | `notify.ask`; descriptor `notify_ask_module` (`src/notify_ask_glue.c`) |
| handles | `call.request_4` at `mcp`'s kind (`MCP_CALL_REQUEST_4`), the arguments object as its tail |
| emits | `notify.mark_done` (at most 1) or `notify.answered` (at most 1); one record per call that is not dropped |
| reads | `notify.list` (`alerts_list`, `alerts_get`) of `notify.alerts` |
| state | none; scratch `notify_ask_scratch` (arena 262,144 and text 4,096 bytes, 266,240, the size of Venue's asks) |
| tool index | `call.ticket.tool`: 0 `list_notifications` (`NOTIFY_ASK_LIST`), 1 `mark_notification_done` (`NOTIFY_ASK_MARK`) |

## The address and the tool index (decisions where the design was silent)

`mcpserve` copies into the envelope the address of the instance that declared the tool (`endpoints.table` keeps the
`declare.row`'s address). Front's tool rows are in Front's table (host D7, D36), declared by `mcp`'s `declare.rows`,
whose own address is {4, 1} (`front_own_test`). So a notifications call arrives with address {system 4, slot 1}, not
with `notify`'s own slot 2, and the module takes an envelope only when `address.system` is its view's system and
`address.slot` is `NOTIFY_ASK_TABLE_SLOT`, which is `MCP_SCOPE` (1): the slot of the subsystem that declares Front's
table. Every other address (`notify`'s own {4, 2} included) is dropped without an answer, as `call.unwrap` drops one.
The tool index is the row in Front's table's `tools`: T634b must put `list_notifications` at 0 and
`mark_notification_done` at 1 (the golden order, `tools/parity/golden/rows/notifications.txt`).

`starts` is not checked: the envelope is emitted and handled in the same Front step, so it always carries Front's
current start; checking it would need state, and the module has none (D7 gives `notify` no `call.unwrap`).

## Order of checks

1. A `call.request_4` whose ticket is outside the ranges `notify.answered` accepts (`ticket.tool` above 159, a caller
   outside 1..3, a non-zero reserved byte) or whose `args_bytes` is above 65,472 is dropped (ruling AQ1, AF2, as
   `people.ask`); so is one for another address (above). Only a stored record can carry one.
2. No scratch or a smaller one, a tool of 2 or more, a tail not as long as `args_bytes`, or arguments that are not a
   JSON object (not JSON, a duplicate key, invalid UTF-8, another JSON type): `notify.answered {REFUSED, reason 0}`
   with the internal-failure text `notifications are not available.` as its tail. Front sends only objects.
3. The unknown-key check over the whole object, the first unknown key echoed as `unknown argument: <key>.`
   (`ARGS_ECHO_QUESTION`: cut to 64 bytes on a character boundary, bytes below 0x20 and 0x7F as `?`).
4. The arguments in `alerttool`'s order; the first failure is `notify.answered {BAD_ARGUMENTS}` with the text in its
   tail and no newline: the old texts end with `\n`, which the view adds (host 4.9, as `reservations.ask`).

| Tool | Order and texts |
|---|---|
| `list_notifications` | `status` (`argpick_exact_word`: `open`, `done`, `all`, exact bytes; default `open`): `status: give open, done or all.`; `from_date`, then `to_date` (`argday_day_2000`, 2000-01-01 to 2099-12-31): `<name>: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.`; `to_date: must not be before from_date.` (defaults 0 and `INT32_MAX`, so only both given can fail); `offset` (`args_u64` 0..2048): `offset: give a whole number from 0 to 2048.` |
| `mark_notification_done` | `notification_id` (`args_u64` 1..2048): `notification_id: required.`, `notification_id: give a whole number from 1 to 2048.`, then the lookup `notification_id: no notification <n>.` (`alerts_get`: 1 to the listed count and 2048); `note` (`argtext_printable` 1..160 bytes, untrimmed, valid UTF-8, no byte below 0x20, no 0x7F): `note: give 1 to 160 bytes of text without line breaks.` |

5. After the arguments, as the old tool checked its binding (`arguments.md`: availability AFTER the arguments): no
   `notify.list` view is the broken answer of step 2. The lookup of `notification_id` is skipped then, as the old
   unbound tool skipped it.

`args_u64` accepts exactly what `alerttool_whole_number` accepted (an integer literal of at most 9 digits, no sign,
fraction or exponent); a `null` member is given and refused with the field's text, as the old tool refused it.

## Outputs (the contract `notify_view` reads)

Every record starts with the envelope's fixed part `call_request` copied whole.

| Call | Record | Fields |
|---|---|---|
| list, arguments good | `notify.answered {READ}` | `show` 1..3, `from_day` (0 when not given), `to_day` (`INT32_MAX` when not given), `offset` 0..2048; `notification`, `reason`, `note_given`, `text_bytes` 0 |
| mark, arguments good | `notify.mark_done` | `notification` 1..2048, `note_bytes` 0..160, the note as given as the tail; `alerts` answers it (`DONE`, `UNCHANGED` or a refusal) |
| bad arguments | `notify.answered {BAD_ARGUMENTS}` | the text as the tail, no newline |
| broken | `notify.answered {REFUSED, reason 0}` | `notifications are not available.` |

A mark-done of a notification that is already done is sent like any other: `alerts` answers it `UNCHANGED` with the
record as it is (T631a), where the old tool answered `Unchanged` without submitting. The view prints the same text.
The module reads no time: the head time of the envelope, the admission time, passes on in the step (D11).

## Values from state (T1, D41)

The module reads one stored value, through `alerts_get`: the listed count `n_records`, compared with the id, never used
as an index, a size or a count, and never in arithmetic (`alerts_get` bounds the id by 2048 as well, so a stored count
past the cap finds only ids up to 2048: `a_stored_count_past_the_cap_finds_only_ids_up_to_2048`). The fuzz target
folds up to 12 stored `notify.opened`, `notify.done`, `notify.rejected` and `notify.refused` records with extreme
fields into the list through `alerts`' own folds and sometimes presets the count at the edges, and only then delivers.

## The bench (why not the kit)

The kit (`lib/rt/evtest`) holds one subsystem, and this module needs two: it handles a kind of `mcp` (scope 1) and
emits kinds of `notify` (scope 2). `tests/notify_ask_bench.c` therefore builds a one-system application ("front": `mcp`
as a catalog-only subsystem beside `notify` with `alerts` and this module) with `evplan_build` in bench mode, takes the
module's view from the plan (its read resolves to `alerts`' list, its base is `notify`'s) with the system number set
to 4, seeds the list through `alerts`' folds, and calls the handler with an `ev_out` that refuses any kind the handler
row does not declare, records each output and checks it with `evcat_layout` and `evcat_values` against its entry.
`notify_ask_module_test` proves the wiring (the plan routes `call.request_4` to this instance alone).

## Ported cases (D24, BB1)

Every case of the old `alerttool_args_test.c` is in `tests/notify_ask_args_test.c` under its name with its texts (no
`\n`, which the view adds). Changes, each because of the new form:

| Old case | Old | New | Why |
|---|---|---|---|
| `list_refuses_what_is_not_an_object`, the non-object half of `mark_needs_an_object_and_the_id` | `arguments: give a JSON object.` | the broken answer | host 4.9: `args_open` refuses a non-object; Front never sends one (as `people.ask`, `calendar.ask`) |
| `mark_needs_an_object_and_the_id` (`NULL` arguments) | `notification_id: required.` | the same, sent as `{}` | absent arguments are `{}` in the envelope |
| `an_unbound_*_answers_not_available_after_the_argument_checks` | unbound context | no `notify.list` read in the view | the binding is the view the runtime gives |
| `the_note_is_1_to_160_bytes_of_one_line_text`, `the_longest_ascii_note_is_accepted` | `Done: notification 1.` | one `notify.mark_done` with the whole note | the reply is the view's (T631c) |
| `status_must_be_one_of_three_words`, `dates_must_be_real_days_this_century`, `offset_is_a_whole_number_up_to_2048` | the reply's first line | the `READ` fields the view prints it from | the text is the view's and the parity cases' (BB1) |

From the other old files, the request side is here: `marking_done_without_a_note_submits_one_command` and
`a_long_note_goes_in_parts_and_is_shown_whole` (one `notify.mark_done`, the 160-byte note whole: no parts any more)
in `tests/notify_ask_mark_test.c`; `the_header_counts_by_status`, `dates_bound_by_local_midnight_in_winter_and_summer`
and `an_offset_at_or_past_the_end_shows_no_lines` as the `READ` fields in `tests/notify_ask_list_test.c`.
`a_done_notification_answers_unchanged_and_submits_nothing` becomes `a_done_notification_is_still_sent_to_alerts`
(the old tool read the state and submitted nothing; now `alerts` answers `UNCHANGED`, T631a).

Not here: the reply texts of `alerttool_mark_test`, `_examples_test`, `_line_test`, `_subject_test`, `_paging_test`
and `_warning_test` are the view's (T631c) and `alerts`' (T631a); the parts of a note, failed submits and forged
rejections have no counterpart (one request, no submit); the table cases of `alerttool_table_test` are Front's table
(T634b, `rows_equal_golden`); the binding and caller buffer cases (`bind_needs_every_slice_and_a_caller`,
`a_tool_without_text_or_flag_storage_fails`, `a_buffer_too_small_for_the_answer_fails`) have none: the selector is
the view the runtime gives and the text goes into the answer's tail.

## Files

| File | Content |
|---|---|
| `notify_ask.h` | the scratch type, the tool indexes, the table slot and day defaults, the descriptor |
| `src/notify_ask_on.c` | the handler: ticket, address, scratch, tool and tail checks, the reader, the answers |
| `src/notify_ask_tools.c` | the two tools |
| `src/notify_ask_glue.h`, `src/notify_ask_glue.c` | the glue of `runtime.md` 5.2 |
| `tests/notify_ask_bench.c`, `.h` | the plan-built bench and its checked `ev_out` |
| `tests/notify_ask_args_test.c` | every case of the old `alerttool_args_test.c` |
| `tests/notify_ask_call_test.c` | dropped envelopes, the address rule, broken calls, the call prefix, one record per call |
| `tests/notify_ask_mark_test.c`, `tests/notify_ask_list_test.c` | the request and the read fields, stored counts |
| `tests/notify_ask_module_test.c` | the descriptor, the wiring beside `mcp`, the read, the table slot, no time read |
| `tests/notify_ask_model*.c`, `.h`, `tests/notify_ask_fuzz.c` | structured arguments against a model in standard C (byte for byte) and arbitrary fixed parts, addresses, views and tails against the invariants, over a list of stored extremes; every input goes straight to the handler |

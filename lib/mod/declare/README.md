# lib/mod/declare: `declare.rows`

The generic module through which a subsystem declares its tools (and, in Front's table, its families, actions,
server row and endpoints) to the endpoint table. `plan/wave5/host.md` sections 3.3, 3.4, 3.10, 3.11, 4.7, 6.7 and
11.5 and rulings T1, T3, T4, AE1, AE2, AE5 and AF3 are the contract. It sends each row, learns the verdict by a fold,
and sends a row again when no verdict comes in 60 seconds counted by ticks. No writable data, no I/O, no call into
another module, no allocation, no recursion; it uses the pure `lib/view/declare` writer and hash.

| Part | Content |
|---|---|
| module name | `declare.rows`; descriptor `declare_module` (`declare.h`) |
| handles | `clock.tick` (slot 2), `rt.started` |
| emits | `declare.row` (slot 0): at most 8 per `rt.started` step and at most 8 per `clock.tick` step |
| folds | `declare.progress`: its own `declare.row` (slot 0), `endpoints.verdict` (slot 1, fold only), `clock.tick`, `rt.step_refused`, `rt.started` |
| selectors | `declare.table` (constant, `declare_table`, 48 bytes), `declare.progress` (`declare_progress`, 21,568 bytes) |
| reads | both, in that order |
| scratch | `declare_scratch`, 32,768 bytes: one row's wire |
| instance | one per subsystem that declares rows; its `initial` object (`declare_state`) holds the table and `progress.own`, the subsystem's address (system, slot) |

## What it does

A row is the triple (kind, index) of the table: endpoints, the server row (index 0), tools, families and actions, in
that order, each in index order. The table's counts are capped by the endpoint table's caps (160 tools, 24 families,
192 actions, 1 server, 8 endpoints), so no row index is above 191 and every row has one place in `declare.progress`
(385 places).

| Step | Rows it emits |
|---|---|
| `rt.started` | the first 8 rows not accepted |
| `clock.tick` | the first 8 rows not accepted that are (a) not sent in this start, or (b) sent, with no verdict seen for that send, and either marked refused or past their count |

A row is accepted when the last verdict seen for the hash it last sent was `ACCEPTED` and that hash is the hash of
the row the table holds now. A row the writer cannot write (`declare_wire_write` gives 0) is never sent. `own`
outside 1..16 / 1..5 sends nothing at all, so no row that a verdict cannot name is ever sent (3.4 point (b),
`a_row_a_verdict_cannot_name_is_never_sent`). The row carries `own` as its address, never the system number the
module runs in (`declare_rows_writes_its_own_address`).

## What the fold records (`declare_wait`, one per place)

| Field | Meaning |
|---|---|
| `hash`, `seq` | the hash and the record `seq` of the row last sent (`seq` is what a routed `rt.step_refused` names as `origin_seq`) |
| `left_s` | seconds left of the 60, counted down by `1 + missed` at each tick; the tick after a send only starts the count (`fresh`) |
| `sent` | the row was sent at least once (kept over starts) |
| `current` | sent in this start (cleared by `rt.started`) |
| `seen` | a verdict for this send's hash was folded (cleared by a send and by `rt.started`) |
| `accepted` | the last verdict seen for `hash` was `ACCEPTED` (kept over starts; any other value, one it does not know included, is not accepted, T3) |
| `refused` | a routed refusal named this send's `seq` before any verdict was seen |

Only records whose address equals `own` change anything: a routed `declare.row` of another system (Front's kind
receives them all), a verdict for another address, for a row never sent, for a hash that is not the one sent, or for a
place the table cannot hold changes nothing (T4, `a_routed_row_of_another_system_is_not_marked_sent`,
`a_reply_to_a_request_never_asked_is_not_answered`). A verdict is never handled, only folded; nothing is owed in answer
to one.

## Conversation and clock (AE1, AE2, AF3)

A row's conversation is opened by the fold of its own `declare.row` and closed by the fold of the verdict. A refused
step drops its outputs, so the row is not marked sent and the next tick sends it again
(`a_refused_step_leaves_the_conversation_open`); a refused step in Front, routed back as `rt.step_refused`, marks the
row refused and it is sent again at the next tick (`a_refusal_routed_back_is_answered`). A verdict lost in any other
way ends when the 60 seconds, counted by ticks, reach 0 (`a_row_whose_verdict_was_lost_is_sent_again`): the row is
sent again on the 61st tick after the send (the first tick only starts the count). The wall clock is never read
(`a_wall_clock_set_back_does_not_delay_a_deadline`, `a_wall_clock_set_forward_does_not_end_one_early`,
`a_long_stall_ends_every_deadline_at_the_first_tick`). There is no driver wait, so no `rt.started` settlement beyond
sending every not accepted row again.

## Wakes (perf-ticks K, P735)

`declare.progress.wake_s` (the word that was `reserved`) holds the least wake asked since the last tick or start; the
tick and `rt.started` folds clear it and the `clock.wake` fold (`clockwake_fold`) lowers it. After a tick the module
posts one `clock.wake` (`clockwake_after_tick`), after a start one from 0 (`clockwake_after_start`), asking for the
least need over every row of the table on the state as the step leaves it (`src/declare_need.c`):

| Row | Need |
|---|---|
| any row sent in this step, or holding a `fresh` mark | 1 (the next tick only starts its count, M3; a `fresh` mark counts before `seen`, because a verdict answered inside the same step is folded after the send) |
| not sent in this start, refused, or its 60 seconds run out | 1 |
| sent, no verdict yet | `left_s` |
| a verdict seen, or accepted with the hash of the table | none |
| accepted with another hash | 1 |
| a row whose wire cannot be written, or any row when `own` is outside its ranges | none |

A routed `rt.step_refused` naming the `seq` of a row sent in this start and not yet answered is now handled too: it
posts 1 (`clockwake_after_step`, only if no smaller wake is held), so the row is sent at the next asked tick. A table
that owes nothing posts no wake at all. The bench kit judges every step against this need
(`evtest_need_config`, `declare_bench_need`).

## Cost

An accepted row is written into the scratch and hashed at every tick to see that its hash is still the table's (the
table is a constant of the build, so this is the only place a change after an upgrade shows). A table of 100 tools of
about 4 KB is hashed in well under a millisecond. The wake need adds no second pass: when the tick or start sent nothing, the send scan has just
shown that every accepted row still has the table's hash, so the need skips them (`hashes_checked`); the bench's need
hook leaves it off and hashes every row, so the kit checks the shortcut.

## Tests

| File | Proves |
|---|---|
| `tests/declare_send_test.c` | the rows, their wire and hash, the address, 8 per step, the order of kinds (endpoints and the server row first), no early resend, the resend after 60 seconds |
| `tests/declare_verdict_test.c` | accepted, refused and unknown verdicts, sending after every start, a changed hash |
| `tests/declare_stray_test.c` | rows of other systems, verdicts for other addresses, rows never sent and places outside the table change nothing |
| `tests/declare_refused_test.c` | a refused step leaves the conversation open, a refusal routed back, the `seq` book |
| `tests/declare_clock_test.c` | the clock tests of 6.7, the first tick, unknown time, the largest `missed` |
| `tests/declare_never_test.c` | a row a verdict cannot name is never sent: caps, 200 tools and actions, an `own` outside its ranges |
| `tests/declare_stored_test.c` | T1: stored records and a state at every extreme |
| `tests/declare_answer_test.c` | a stand-in table answering inside the step (the cascade), refused rows sent after a start |
| `tests/declare_wake_test.c` | unsent rows post 1, one wake for the least row wait, a wait cut short by missed seconds, a routed refusal posts 1 and a stray one nothing, a start posts its need, an invalid `own` never asks |
| `tests/declare_layout_test.c` | sizes, offsets, the descriptor |
| `tests/declare_fuzz.c` | drives the module through its descriptor with a light host (`tests/declare_lite.c`: no state checks, so 200,000 runs take about 50 seconds); stored verdicts, routed rows and refusals with extreme values folded first, then ticks, starts, refused steps and settled verdicts, at most 24 operations per input; one delivery in two is checked against an independent model of what is sent; every fold is checked against its expected effect and the state flags after every operation; after every handled tick, start and routed refusal the held `wake_s` is checked against an independent need model of the folded state |

`tests/declare_bench.c` is the bench kit (the module, a refuser and a table stand-in on `evtest_kit`);
`tests/declare_fixture.c` holds the tables.

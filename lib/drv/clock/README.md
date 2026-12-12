# clock: the clock driver

`lib/drv/clock` is the one module of the host that reads the monotonic clock for time that modules see (BI1, BI2,
BK6, BQ2; `plan/wave5/perf-ticks.md` revision 4, sections 2.2 and 6). It is a `drv` of `lib/drv/loop`: it takes
`clock.wake` outlets and kind-0 outlets (`rt.step_refused`), and at its turn it pushes `clock.tick`
`{missed, at_s, asked_s, reserved}` into the systems it is bound to. It allocates nothing: the `drvclock` value
(declared `static` by its owner) is all its memory. Until the switch (P751) the applications run it in `dense` mode,
which ticks every binding every second, exactly as the loop's tick part does today. P723 puts it into slot 0 of the
root; P724 removes the loop's tick part.

| File | Concern |
|---|---|
| `drvclock.h` | the config, the state, `drvclock_init`, `drvclock_driver`, the accessors |
| `src/drvclock.c` | init and its checks, the port, the accessors, settling the front inlet, the clamped reading |
| `src/drvclock_take.c` | `take`: wakes (D2) and refusals (D5) |
| `src/drvclock_turn.c` | `turn` (D3, D4) and `idle_ms` |

## Interface

| Call | Does |
|---|---|
| `drvclock_init(driver, config)` | copies the bindings, sets the inlet over the driver's 16-byte buffer; false (driver zeroed, every call answers as uninitialised) for a NULL driver or config, a NULL host, a clock port without `now_ms`, a mode other than `DRVCLOCK_DENSE` (0) or `DRVCLOCK_ASKED` (1), more than `DRVCLOCK_BINDINGS` (16) bindings, a NULL table with a count, a system at or past `EV_MAX_SYSTEMS`, a tick kind below `EV_SCOPE_KINDS` (a runtime kind), a wake kind equal to the tick kind or of another scope (another subsystem), two bindings with one (system, tick kind) or one (system, wake kind) |
| `drvclock_driver(driver)` | the `drv` `{self, take, idle_ms, turn, busy, inlet}`; `inlet` is the driver's own, for slot 0 (P722) |
| `drvclock_due(driver, b)` | `due[b]`, 0 for none, an unknown binding or an uninitialised driver |
| `drvclock_last(driver, b)` | `last[b]`, the `at_s` of its last pushed tick in this process, 0 before the first |
| `drvclock_holding(driver, b)` | true while a tick of `b` is held (added for 5.2's cover, "pushed or held and not yet stepped") |

A binding `drvclock_binding {system, tick_kind, wake_kind}` is one subsystem that lists `clock`: its `clock.tick`
input and its `clock.wake` outlet (0: none yet; until P730 most subsystems have none). The root (P723) binds every
`wake_kind` and every kind-0 outlet of a ticking system to this driver in the loop.

## Rules (design 2.2)

The driver's second: the first `turn` reads the clock and that reading is second 0 (`origin_ms`); a reading is
`max(port, the last reading)` (D6), and the second is `(reading − origin_ms) / 1000`, at most `UINT32_MAX`.
Deliveries before the first turn (the open's start group) are at second 0 and read no clock.

| Rule | Code | Tests (directed, then by the rule's words) |
|---|---|---|
| D1 per binding one due, one last, at most one held tick; nothing survives a restart | `drvclock_state {due_s, last_s, asked_s, holding, ticked}`; a new process inits a new driver | `nothing_survives_a_restart_and_second_0_is_the_first_turn`, `a_start_wake_is_served_by_the_first_tick` |
| D0 in both modes every binding ticks at the first turn: `{missed = N, at_s = N, asked_s = 0 in dense, N asked}` (N is 0 unless held), counting second 0 itself; a wake or refusal taken before it neither delays it nor survives it (`due = 0` after it) (ruling CT1) | `decides`, `tick_of`, `drvclock_went_in` | `a_start_wake_is_served_by_the_first_tick`, `a_refused_start_step_is_served_by_the_first_tick`, `a_defect_beside_a_held_tick_closes_the_host`, every test through `kit_first_ticks_seen` |
| D2 a wake at second N: `due = min(due, (from_s ≠ 0 and from_s ≤ N ? from_s : N) + max(1, after_s))`, saturating; `again` ignored | `take_wake` | `a_wake_from_a_tick_counts_from_that_tick`, `a_tick_step_wake_chains_from_its_at_s`, `the_least_due_wins_and_a_tick_clears_it`, `a_from_s_above_the_second_counts_as_0`, `an_after_s_of_0_counts_as_1_and_sums_saturate`, `again_wakes_and_refusals_are_ignored`, `a_wake_is_due_at_least_1_after_its_from_s_or_its_delivery` |
| D3 at second N, after its first tick, a binding with no held tick, `due ≠ 0`, `due ≤ N`, `N > last`: one tick `{N − last − 1, N, N, 0}`, `last = N`, `due = 0` | `decides`, `offer` | `no_tick_without_a_due`, `no_tick_while_the_clock_has_not_passed_the_last`, `bindings_due_in_one_second_give_one_tick_each`, `a_due_binding_without_a_held_tick_ticks_once_for_its_second` |
| D4 a tick that cannot be pushed is held: nothing else decided, `due` keeps taking wakes by `min`; offered before any other driver's `take`; pushed at M as `{M − last − 1, M, asked, 0}`, `last = M`, `due = 0` | `push_tick`, the front inlet, `drvclock_settle` | `no_second_tick_is_decided_while_one_is_held`, `a_held_tick_absorbs_its_hold_and_keeps_asked_s`, `one_held_tick_does_not_hold_another_binding`, `two_held_ticks_both_go_in_when_space_returns`, `a_held_tick_is_offered_by_the_loop_before_any_take`, `a_tick_that_cannot_be_pushed_is_held_and_offered_first` |
| D5 a kind-0 outlet of S at second N with `cause ≠ 0`, not `again`: `due = min(due, N + 1)` for every binding of S | `take_refusal` | `a_refusal_with_a_cause_ticks_its_system_next_second` (a real refused step), `a_refused_routed_input_ticks_its_system`, `a_refusal_routed_back_without_a_cause_ticks_nothing`, `a_refusal_of_a_system_without_bindings_ticks_nothing`, `a_refused_tick_step_ticks_again_each_second` (BQ1), `a_refused_start_step_is_served_by_the_first_tick`, `a_kind_0_outlet_with_a_cause_ticks_every_binding_of_its_system` |
| D6 only `ports_clock_t`; a backward reading is held at the last | `drvclock_reading` | `a_clock_read_backwards_ticks_nothing`, `the_clock_reads_only_its_port_and_holds_a_backward_reading`, `seconds_stop_at_the_top_of_u32` |

**Dense mode** (`DRVCLOCK_DENSE`, the applications until P751): every binding with no held tick ticks at the first
turn (D0, as in asked mode) and at every later second `N > last`; wakes and refusals are taken as above but add no tick. A tick is
`{missed = N − last − 1, at_s = N, asked_s = 0, reserved = 0}`; the first tick of a binding counts second 0 itself
(`missed = N`), so its `1 + missed` sums equal the loop's: per binding the seconds from the first turn to the last
tick, plus one. A held dense tick absorbs its hold the same way. `asked_s` stays 0 because no wake asked for it.
Tests: `dense_mode_ticks_every_second`, `dense_mode_writes_at_s_and_leaves_asked_s_0`, and the loop's tick
expectations replayed on this driver (`a_fraction_of_a_second_repeatedly_ticks_once_per_whole_second`,
`many_seconds_in_one_turn_are_one_tick` with 2 s, 10 s and an hour, `a_backward_step_ticks_nothing_until_the_next_second`,
`a_held_tick_takes_the_seconds_that_pass_while_it_waits`, `a_held_first_tick_counts_second_0_too`,
`the_seconds_while_the_process_was_down_are_not_ticked`, `wakes_and_refusals_add_no_tick_in_dense_mode`).

**What dense mode costs an idle club** (the figure before P751, ruling CI2, T650c at Money's inbox of five inputs). The
club in `hostsim` on its configured disk (`apps/club/app/tests/club_disk.h`: the push mark plus 16 MiB), started and
quiet, then left alone; measured over 120 s after 80 s of settling (Front's declaration pacing and the start's
notifications done), the same in release and san. Per second: 15 `clock.tick` records, one for each of the 15
bindings (Front 1, Venue 5, Money 5, Outside 4) and nothing else; 960 bytes of records (64 bytes a tick); one group,
hence 2 fsyncs and 4 disk steps. Over a day that is 1,296,000 ticks, 82,944,000 bytes and 172,800 fsyncs of a club
that did nothing. With Money's inbox at four inputs (before CI1) it was 14 ticks a second (Money's `invoices` and
`books` ticked every 2 s with `missed` 1).

## Held ticks and the front inlet

`drv` has one `inlet`, and the loop offers only slot 0's held input before each `take` (P722). The driver keeps one
`drv_inlet` (`inlet`, over `held[16]`) as its **front**: the first tick that is held while the inlet is free is held
there (`front` names its binding) and the loop offers it before every `take`. A tick of another binding that cannot
be pushed while the front is taken is held as state only (`holding`, `asked_s`; its bytes are rebuilt at every
offer) and pushed directly with `evhost_push` at the driver's turn; once the front is free the next one moves into
it. At every turn the front is offered first, then every other binding in index order. When the loop pushed the
front during a run, the driver sees it at its next call (`drvclock_settle`; the accessors read it already): `last`
becomes that tick's `at_s`. A push that is a defect (`NOT_INPUT`, `INVALID`, ...) closes the host, stores its code
in `inlet.last_rc` (for the root's stop line, AX7) and stops the driver (`stopped`): it pushes nothing more.

`turn` ignores `drv_turn`: under low space a decided tick is offered and held like any other (D4), which is the
design's rule for this driver rather than "nothing new while holding" (D22).

`idle_ms`: 0 before the first turn and while a binding has not had its first tick; otherwise the milliseconds until
the least second at which a turn acts (a held tick: the next second; dense: `last + 1`; asked: `max(due, last + 1)`), `UINT32_MAX` when nothing is due, the driver
is stopped or uninitialised. `busy` is always false.

`take` answers false (the host closes, `EVHOST_OUTLET`) for an uninitialised driver, a NULL delivery, a wake kind of
no binding of its system, or a wake whose length is not 8 or whose payload is NULL: a wiring defect. Kind 0 of a
system without bindings, or with `cause` 0, is taken and does nothing.

## Memory

`sizeof(drvclock)`: config 48, bindings 16 × 8, states 16 × 16, inlet 32, buffer 16, origin, reading, second,
front and flags 16: 496 bytes, static, of which **24 bytes per binding** (8 binding + 16 state).

## Limits

| Limit | Value | At the limit | Past it |
|---|---|---|---|
| bindings | 16 (`DRVCLOCK_BINDINGS`) | accepted | `drvclock_init` false |
| seconds | `UINT32_MAX` (136 years) | every reading past it is that second | no further tick: `N > last` never holds again (the loop kept ticking with `missed` at `UINT32_MAX`) |
| `due` | `UINT32_MAX` | wake sums saturate | |
| held ticks | one per binding; one of them in the front inlet | | |

## Tests and fuzz

The kit (`tests/kit.h`, `kit_app.c`, `kit_host.c`) runs the real host over `lib/sim/simfs` and the real loop with this
driver in slot 0 (no loop tick bindings): `band` has two clock subsystems (`beat`, with an ask that posts a wake or
refuses, and `drum`, whose tick handler can post its next wake from `at_s` or refuse), `solo` has one (`horn`) with an
inbox of one input, `calm` has none. Ticks are logged by their folds, once per `seq`.

`drvclock_init_test`, `drvclock_wake_test`, `drvclock_turn_test`, `drvclock_hold_test`, `drvclock_refusal_test`,
`drvclock_dense_test`, `drvclock_rules_test` (one per rule D1 to D6).

`drvclock_fuzz`: a plain-C model of D1 to D6 that never calls the driver (its own due, last, held, asked second,
front and clamped clock per binding) runs beside the real driver in both modes, under low space (free space held
between the step mark and the push mark, so pushes are refused while steps go on), full inboxes, clock jumps forward
(up to about 2^41 ms) and back, wakes with extreme `after_s` and `from_s`, refusals with and without a cause or
`again`, of systems with and without bindings, and at most two restarts an input. After every turn each binding's
new ticks must equal the model's byte for byte (the model predicts from the inbox room and the refused reading which
offered tick goes in and which is held); after every operation `drvclock_due`, `drvclock_last` and
`drvclock_holding` equal the model; per process and binding the sum of `1 + missed` equals the last `at_s` plus one
(both modes count second 0 at the first tick), so every second asked for is ticked once, no earlier, and late only by holds (the m2 sum).

Wakes and refusals arrive two ways. Some reach `take` directly between turns, with any `after_s`, `from_s`, cause or
`again`. The others come from the run itself: asks queued into `band`, `solo` or `calm` that are quiet, post a wake
or refuse, and the drum's tick handler posting its next wake from `at_s`. For these the model replays the host's
groups (round robin from the last system served, at most eight steps, a refused step ending its group) and their
outlets in order. Before each outlet's take, the loop offers the held front tick: the model pushes it when its
inbox has room and space is not low, and then applies the wake or refusal after that tick's settle. When there is no
room, the wake meets the held tick and is taken by min. So wakes arrive both between a held tick's offer and its
take and in the delivery that pushes it. Repeatable run:
`setarch -R <drvclock_fuzz__bin> -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048`.

`tests/mutate.sh`, run from the repository root, applies 15 mutants of `src/` one at a time. Each mutant must fail a
directed test and the repeatable fuzz run. The last line is `SURVIVORS 0`.

# signin

`signin.check` is the generic pure module that stands between every sign-in and the server's decision about it. It
keeps the key store the edge checks tokens against (`signin.keys`), writes the access log line of every checked
request through today's limiter (`signin.limiter`), and asks for keys when a token names none the store holds. The
contract is `plan/wave5/host.md` (D17, D18, D25, D31, 2.6's row of `lib/mod/signin`, 2.7, 3.7 with "The key store's
age", 3.10, 3.11, 4.5, 4.13, 6.7, the T559 row) and rulings T1, U3, AE2 and AF1; the records and both state types are
those of the merged catalog `lib/mod/signin/catalog` (T534c, T534g).

| Part | Content |
|---|---|
| module name | `signin.check`; descriptor `signin_module` |
| handlers | `http.received`, `http.refused`: emit `signin.keys_wanted` (at most 1), `io.line` (at most 1) and `clock.wake` (at most 1); `clock.tick`: emits `clock.wake` (at most 1) |
| folds | `signin.keys` from `signin.issuer`, `signin.keys_fetched`, `clock.tick`, `rt.started`; `signin.limiter` from `http.received`, `http.refused`, `clock.tick`, `rt.started`, `clock.wake` |
| reads | `signin.limiter`, `signin.keys` |
| slots | 0 `http.received`, 1 `http.refused`, 2 `clock.tick`, 3 `signin.issuer`, 4 `signin.keys_fetched`, 5 `signin.keys_wanted`, 6 `io.line`, 7 `clock.wake` |
| state | `signin_state`: `signin_store keys` (2,904 bytes) at 0, `signin_limiter limiter` (24) at 2,904; 2,928 bytes |
| scratch | `signin_scratch {char line[1024];}`, where a line is written before it is emitted |

The module is pure: no writable data, no I/O, no call into another module, no allocation, no recursion. Besides the
catalogs it uses `lib/base/core` (the line buffer), `lib/fmt/keyset` (`keyset_kid_ok`) and `lib/view/caller`
(`caller_verdict_word`, today's verdict words). It waits for no driver and answers no reply: `signin.keys_wanted`
asks nothing back, so it has no conversation (3.11) and no wait (6.7).

## The key store (`signin.keys`)

The edge reads this part between steps and trusts a key only when the store names the configured issuer, its age is
known and below a day (4.5, T544b). So every fold fails closed: a record it cannot read whole changes nothing.

| Record | Rule |
|---|---|
| `signin.issuer` with `host_bytes` 0, above 253, or past the tail | nothing changes |
| `signin.issuer` naming the issuer the store holds (same bytes) | nothing changes: the keys stay |
| `signin.issuer` naming another issuer | the whole store is emptied and the new issuer kept: keys fetched for one issuer never stand for another |
| `signin.keys_fetched` whose `keys_bytes` is above 2,624 or not a multiple of 656, whose two parts exceed the tail, or whose issuer part is not byte-equal to the store's issuer (none held, a store `issuer_bytes` of 0 or above 253, another length, another case) | refused: nothing changes, the age included |
| `signin.keys_fetched` taken | `store` is replaced whole: zeroed, `n_keys` = `keys_bytes / 656`, the records copied as stored; `store.fetched_utc` is the head time in whole seconds (floor), 0 when the time is unknown or not positive (U3, for people; no decision reads it); `age_s` 0 and `age_known` 1 |
| `clock.tick` | when `age_known` is 1, `age_s` grows by `1 + missed`, saturating at `UINT32_MAX`; the first tick after a fetch (`age_s` 0) grows it by the whole seconds from `store.fetched_utc` to its own head time instead, at least 1 and at most `1 + missed`, when both times are known (CS2); a store of unknown age (`age_known` not 1) is left as it is |
| `rt.started` | the whole part is zero: no issuer, no keys, `age_known` 0 |

No mark holds the age back: a fetch taken in any step ages from the next tick, so the age is never below the seconds
since the fetch and at most one above (3.7). Under the asked clock that next tick can come long after the fetch, so
its count would include the stall before the fetch: the first tick after a fetch counts only the seconds since the
fetch's head time, clamped to between 1 and its own `1 + missed` (CS2, M1 amended). Later ticks never read the wall
clock: a tick of any time, unknown included, counts the same, so a clock set back keeps no old key trusted and a clock
set forward ends no trust early; a clock set back between a fetch and its first tick shortens that one count only. After a
long stall the first tick carries the missed seconds and ages the keys at once. After every start the store is
empty and of unknown age until the root's `signin.issuer` and the fetch it starts have both been folded (J5).

## The access log line (`io.line`)

A request whose `check.present` and `check.checked` are both 1, in `http.received` or `http.refused` (reasons 3, 4
and 5 carry the check; framing and unsynced refusals do not), gets one line on the error stream (`stream` 2, `starts`
0) when the limiter lets it through. The text is today's (`systems/club/root/app/src/accesslog.c`):

`clubd: access <mode> verdict=<word> kid=<kid> exp_in=<seconds> <identity> suppressed=<count>`

| Field | Rule |
|---|---|
| mode | `log` when `check.mode` is 2, else `enforce` (the edge's rule) |
| word | `caller_verdict_word(check.verdict)`: today's words, `unknown` above 15 |
| kid | the `kid` part when it is 1 to 128 bytes, inside the tail and a valid key id (`keyset_kid_ok`); else `-` |
| exp_in | `check.exp_utc` minus the step's time in whole seconds, when `times` has bit 1, `exp_utc` lies within half the `int64_t` range and the step's time is known; else `-` |
| identity | verdict not `ok`: `email=no`; identity 2 or 3: `email=no service=yes`; identity 1: `email=yes`; else `email=no` |
| count | the lines suppressed since the last line written, then set back to 0 |

No token, email or claim is ever printed: the email and claim parts are not read.


## The limiter (`signin.limiter`)

Ten lines per 60-second window, the rest counted in `suppressed`, as today's `may_log`; the window is a count of
seconds left, counted down by ticks (D18, AE2). The handler and the fold of the request run one function
(`signin_limiter_take`) on the same part and record, so the line the handler writes and the state the fold leaves
always agree:

1. When `lines` is 0 or `window_left_s` is 0, the window starts again: 60 seconds left, `lines` 0, `fresh` 1.
2. With `lines` at 10 or more, `suppressed` grows by one (saturating at `UINT32_MAX`) and no line is written.
3. Otherwise `lines` grows by one, the line shows `suppressed`, and `suppressed` becomes 0.

The fold of `clock.tick` first holds `window_left_s` to at most 60 (a stored window never outlasts a minute of
ticks), then clears `fresh` and lowers nothing when the mark was set (the window was opened outside this tick), or
lowers it by `1 + missed`, flooring at 0. So a window ends at most one second late and never early, whatever the
wall clock does, and a long stall ends it at the first tick after the stall. `rt.started` zeroes the part: a restart
opens a new window, as a restart of today's process did.

## The wake (P751)

`signin_need` is the least of two waits. The first is the access-log window: when `lines` and `window_left_s` are
above 0, it is 1 while the window is `fresh` and `window_left_s` (at most 60) after that. The second is the key age:
while the age is known and below `SIGNIN_KEYS_MAX_AGE_S` (86,400, the edge's day), it is the seconds left. The key age
has no mark (BL10): a fetch taken in any step counts from the next tick, from the fetch's own second (CS2).
- A checked `http.received` or `http.refused` posts 1 when the need exists and the pending `wake_s` is 0 or above it
  (M9). A new window posts 1.
- The new `clock.tick` handler posts the need counted from the tick's `at_s`, computed on copies of both parts after
  the tick's folds.
- `signin.keys_fetched` is a fold here. Its step carries the wake of `signin.fetch` (P737), and the bench folds a wake
  of 1 behind it.
- `rt.started` empties both parts, `wake_s` included, so there is no need and no wake.
- The tick fold sets `wake_s` to 0, and the fold of `clock.wake` keeps the least.
## Asking for keys (`signin.keys_wanted`)

A checked request (`check.checked` 1) whose verdict is 5 (`no_keys`) emits `signin.keys_wanted {NO_KEYS 4}`; verdict
7 (`kid_unknown`) emits `{UNKNOWN_KEY 3}`. It is emitted before the line and whether or not the limiter writes the
line, as today's `trigger` ran before the log. `signin.fetch` (T566) paces the fetches it starts.

## Values from records (ruling T1, D31)

Every size and index read from a record or from state is checked before use: the tail parts (`path_bytes` and
`kid_bytes` of both requests, `host_bytes`, `issuer_bytes`, `keys_bytes`) against the tail and their maxima, the
store's own `issuer_bytes` against 253. Every sum is taken in 64 bits, every count saturates, and `exp_in` is
computed only for an `exp_utc` within half the `int64_t` range, so no signed operation can overflow.

## Tests

| File | What it proves |
|---|---|
| `signin_keys_test.c` | `keys_take_the_fetch_records_time`, `keys_of_another_issuer_change_nothing`, `refuses_keys_not_whole_records` (1, 655, 657, 2,623 bytes, 5 whole records, half a record past the cap), the store replaced whole, the issuer rules, `rt.started` |
| `signin_age_test.c` | `the_key_age_counts_ticks`, `the_key_age_ignores_the_wall_clock` (set back and forward, unknown, extremes), `keys_after_a_start_are_of_unknown_age`, `a_refused_part_leaves_the_age`, `a_fetch_during_a_stall_counts_its_age_from_the_fetch`, `the_first_tick_after_a_fetch_never_counts_more_than_its_seconds` (CS2), `a_long_stall_ages_the_keys_at_the_first_tick`, saturation, a store of unknown age |
| `signin_limiter_test.c` | `the_limiter_window_counts_ticks`, today's ten lines a window, the three clock tests of 6.7 (`a_wall_clock_set_back_does_not_delay_a_deadline`, `a_wall_clock_set_forward_does_not_end_one_early`, `a_long_stall_ends_every_deadline_at_the_first_tick`), stored windows past their length, saturation, a start, handler and fold agreeing after a refold |
| `signin_line_test.c` | today's lines word for word, both modes, `exp_in`, service tokens, refused requests, kids that are not kids, unknown time, an `exp` past half the range, unknown verdicts, no email or claim |
| `signin_wanted_test.c` | the two reasons, every other verdict, unchecked and refused requests, keys asked for while lines are suppressed, the order of the two records |
| `signin_model_test.c` | a model in standard C agrees with the module over a scripted hour and after stored extreme records; the model (`signin_model_wake.c`) computes its own need and checks every wake |
| `signin_wake_test.c` | `a_new_window_posts_1_then_60`, `the_key_age_posts_its_rest_without_a_mark`, `the_key_expires_at_86400_counted_by_ticks` (AF1; `edgetoken_numbers_test` checks the day is the edge's), `started_posts_nothing` |
| `signin_keys_fetched_fuzz.c` | folds stored `signin.issuer`, `signin.keys_fetched`, `clock.tick` and request records with extreme values first, then steps and folds every record with out-of-range fixed parts, and compares state, outputs and the shown count with the model |

The bench kit (`tests/signin_bench.c`, `runtime.md` 3.12b) runs the module alone in a subsystem catalog that lists
the `clock`, `io`, `http` and `signin` libraries; `signin.keys_fetched` is folded as the record `signin.fetch` emits, with a wake of 1 behind it. The kit judges every
step against `signin_need`, and the fuzz target folds a wake of 1 behind each stored record (D5).

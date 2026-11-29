# keysync: when the access adapter fetches the proxy's keys

`keysync` is the sync state module of the adapter `access` (`plan/wave2/access.md` section 2). It decides when
`root` fetches the sign-in proxy's key document: at the first tick with a synced clock, every hour, at once when
asked, and soon after a token names an unknown key. It never has more than one call in flight, spaces the calls
that tokens trigger to one a minute, and backs off after failures, honouring `Retry-After` up to an hour. The keys
themselves live in the adapter session (`keywire`); `keysync` holds no key and no secret.

It has **no facts**. Its bookkeeping travels as three signals that only its own fold consumes, so nothing of
`access` is ever appended to the log, a replay gives a zeroed slice, and a zeroed slice is the state every process
starts from: the first tick after a restart starts a fetch. `access_adapter` (`keywire_build`, `keywire_parse`,
`keysync_status`) is exported next to `keysync_module`.

Dependencies: `kit`, `ev`, `rxwire` (exported), `keywire` (its op, fetch argument and done argument).

## Events

All rows are `EV_EPHEMERAL`, version 1. Payloads are little-endian, with no implicit padding, pinned in the header.

| Id | Name | Kind | Payload | Emitted by | Consumed by |
|---|---|---|---|---|---|
| `0x0A00` | `access.keys_wanted` | command | `keysync_wanted_t` (16): `now_utc` 0, `reason` 8 | root, through `keysync_make_wanted` | reactor |
| `0x0A80` | `access.fetch_asked` | signal | `keysync_asked_t` (8): `reason` 0 | reactor on `CLUB_SYNC_NOW` | fold |
| `0x0A81` | `access.fetch_started` | signal | `keysync_started_t` (16): `call` 0, `reason` 4, `started_utc` 8 | reactor | fold |
| `0x0A82` | `access.fetch_ended` | signal | `keysync_ended_t` (24): `call` 0, `outcome` 4, `n_keys` 5, `n_skipped` 6, `n_dropped` 7, `http_status` 8, `doc_rc` 10, `retry_after_s` 12, `ended_utc` 16 | reactor on `CLUB_NET_DONE` | fold |

Reasons: `SCHEDULE` 1, `START` 2, `UNKNOWN_KEY` 3, `NO_KEYS` 4, `MANUAL` 5. The reactor (rank `CLUB_RANK_SYNC`,
`max_emit` 2, reads `CLUB_SLICE_ACCESS`) also consumes `CLUB_TICK`, `CLUB_SYNC_NOW` and `CLUB_NET_DONE` and emits
`CLUB_NET_WANTED`. One tick produces at most 2 events. Events the reactor emits carry the input's `corr` and
`mono_ms`. An input whose row version is not 1 gives nothing.

`keysync_make_wanted(command, now_utc, reason)` builds the command; it returns false and writes nothing for NULL,
`now_utc <= 0`, or a reason other than `START`, `UNKNOWN_KEY`, `NO_KEYS`. A refused, malformed or rate-limited
command gives no event at all: there is no rejection fact.

## Slice

`keysync_slice_t`, slice `CLUB_SLICE_ACCESS`, 56 bytes, no capacity. Offsets: `last_call` 0, `in_flight` 4,
`started_utc` 8, `last_ok_utc` 16, `last_failure_utc` 24, `fetches` 32, `failed_fetches` 36, `last_http_status` 40,
`last_outcome` 42, `failures` 43, `asked` 44, `reason` 45, `n_keys` 46, `n_skipped` 47, `retry_after_s` 48,
`reserved` 50..55. Calls are numbered from 1; after `0xFFFFFFFF` comes 1. `failures` saturates at 255; `fetches`
and `failed_fetches` wrap at 2^32.

| Signal | Fold |
|---|---|
| `ASKED` | `asked = 1` |
| `STARTED` | `last_call = in_flight = call`, `reason`, `started_utc`, `asked = 0` |
| `ENDED`, no call in flight or `call != in_flight` | nothing |
| `ENDED`, `call == in_flight` | `in_flight = 0`, `fetches++`; `t = ended_utc`, or `started_utc` when `ended_utc` is 0; `CLUB_NET_OK`: `last_ok_utc = t`, `failures = 0`, `n_keys`, `n_skipped`; any other outcome: `last_failure_utc = t`, `last_outcome`, `last_http_status`, `retry_after_s`, `failures + 1`, `failed_fetches++` |

## Pacing

- `keysync_backoff_s(f)`: 0 for 0, else `min(60 * 2^(f-1), 900)`: 60, 120, 240, 480, 900, 900, ...
- `keysync_wait_s(s)`: 0 without failures (or NULL), else `max(backoff(failures), min(retry_after_s, 3600))`.
- `keysync_due(s, now)`: `now > 0` and (`asked`; or no failures and (never fetched, or `last_ok_utc` at least 3600 s
  ago, or in the future); or failures and (`started_utc` at least `wait_s` ago, or in the future)).
- `keysync_may_trigger(s, now)`: `now > 0` and (`started_utc` 0, or at least `max(60, wait_s)` ago, or in the
  future). A clock moved back therefore never blocks a fetch. Differences are computed without overflow.

## Reactor

*Busy* is `in_flight != 0`. Start(r, now) emits `STARTED {call = last_call + 1, r, now}` then `CLUB_NET_WANTED
{call, op KEYWIRE_OP_FETCH, adapter 3, deadline_ms 10000, arg = keywire_fetch_arg_t {started_utc = now}}`.

| Input | Condition | Output |
|---|---|---|
| `CLUB_TICK {now}` | not busy and due | Start(`MANUAL` if asked, else `SCHEDULE`, now) |
| `CLUB_SYNC_NOW {adapter}` | adapter 3, not busy, not asked | `ASKED {MANUAL}` |
| `access.keys_wanted {now, START}` | `now > 0`, not busy | Start(`START`, now) |
| `access.keys_wanted {now, UNKNOWN_KEY or NO_KEYS}` | `now > 0`, not busy, may trigger | Start(reason, now) |
| `CLUB_NET_DONE` | adapter 3, `call == in_flight != 0` | `ENDED` from the done payload and its `keywire_done_t` argument, `ended_utc = now_utc` |
| any other case | | nothing |

Every `CLUB_NET_DONE` outcome, `CLUB_NET_NOT_CONFIGURED` included, is folded as a failure unless it is
`CLUB_NET_OK`.

## Status

`keysync_status(slice, out)`: false for NULL; otherwise `out` is zeroed, then `last_ok_utc`, `last_failure_utc`,
`last_outcome` (of the last failed call) and `in_flight` (0 or 1) are copied; true. `waiting_changes`,
`failed_changes` and `skipped_records` are 0.

## Layout

- `keysync.h`: the public header.
- `src/keysync_module.c`: the type rows, `keysync_module`, `access_adapter`, the row lookups.
- `src/keysync_fold.c`: the fold. `src/keysync_pace.c`: backoff, wait, due, may-trigger, status, the command
  builder. `src/keysync_react.c`: the reactor. `src/keysync_internal.h`: what those files share.
- `tests/ksfx.c`: a hub over `keysync_module` with an in-memory log, event builders and a second-by-second
  simulation in which `root` answers every fetch at once with a given outcome.
- `tests/keysync_layout_test.c` (sizes, offsets, rows, module, adapter), `keysync_fold_test.c` (each fold row),
  `keysync_pace_test.c` (the helpers, the command builder, status), `keysync_react_test.c` (every state x input
  cell, emitted fields, call numbering), `keysync_hub_test.c` and `keysync_storm_test.c` (through `hub`: hours of
  ticks, outcomes, `CLUB_SYNC_NOW`, restart, idempotence, no facts, a forged-key storm, backoff, `Retry-After`).

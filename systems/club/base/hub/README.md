# hub: club modules composed into one runtime

`hub` builds one validated `lib/rt/rx` runtime from a list of `club_module_t`, owns the slice memory (carved from
caller storage), runs one input to completion and hands its facts and signals to the caller, replays stored facts
with every output discarded, and gives tools a `club_slices_t` and a `club_sink_t` over itself. It is pure: no I/O,
no allocation, no recursion. The contract is `plan/wave2/platform.md` section 1 with the rulings of
`plan/wave2.md` section 11; this file states the details the tests pin.

## Limits

| Constant | Value | Meaning |
|---|---|---|
| `HUB_MAX_MODULES` | 24 | modules in one hub |
| `HUB_MAX_TYPES` | 256 | rows of the composed type table, the 5 root rows included (also `RXW_MAX_TYPES`) |
| `HUB_MAX_FOLDS` | 40 | module folds, one per module slice |
| `HUB_MAX_SLICES` | 41 | runtime slices: module slices plus the hub's outbox slice |
| `HUB_MAX_REACTORS` | 40 | module reactors |
| `HUB_MAX_READS` | 320 | `reads` entries over all reactors; one reactor at most `RX_MAX_READS` (16) |
| `HUB_MAX_OUTPUTS` | 16 | distinct output types (see Outbox) |
| `HUB_SLICE_MAX_BYTES` | 8,388,608 | one slice |
| `HUB_SLICE_ALIGN` | 64 | every slice starts at a multiple of 64 |
| `HUB_INDEX_BYTES` | 8192 | dispatch index: `round8(16 + 10 x types + 2 x in-entries)`, in-entries counting every fold and reactor `in` entry and the outbox's |
| `HUB_QUEUE_CAP`, `HUB_LOG_CAP` | 1, 1 | one input per call; the durable log is the caller's |

## Composition (`hub_open`)

- Type table: `club_root_types` first, then each module's `types` in module order.
- Folds in module order, then fold order. The k-th fold writes runtime slice k; its sparse id (`CLUB_SLICE_*`,
  0..59) maps to k. Each reactor's `reads` are copied into the hub translated to those dense numbers; `in` and
  `emits` lists stay in the modules' const tables.
- Outbox: an output is a type some reactor emits, of class `EV_EPHEMERAL`, that no module fold or reactor lists in
  `in` (`CLUB_NET_WANTED`, a module's signal for the root). The hub adds one fold of its own, last, on an 8-byte
  slice inside `hub_t`, consuming the outputs and changing nothing, so `rxwire` sees a consumer. The outbox slice
  has no sparse id.
- Memory: module slice k sits at offset sum of `round64(bytes)` of the slices before it and is zeroed; nothing
  else in `mem` is written. `hub_memory_bytes` is that sum, or 0 when the input fails check 1 (module shape), 3 or
  5 below.
- Runtime: `rx_init` with `RX_VERSIONS_BY_CALL` (no scratch, no slice copies).
- Opening a ready hub again starts over with zeroed slices. After any failure the hub is not ready.

### Checks, in order; the first failure is returned

`report` may be NULL. Otherwise `rc` is the result, `module` the index in `modules` named below or `HUB_NO_MODULE`,
and `wiring` is the `rxwire_validate` report for `HUB_E_WIRING`. For every other result `wiring.err` is `RXW_OK` and
its seven `uint16_t` fields are `RXW_NONE`, except `wiring.type` for `HUB_E_FANOUT`.

| # | Code | When | `module` |
|---|---|---|---|
| 1 | `HUB_E_ARG` | `h` NULL; `modules` NULL with `n > 0`; `n > 24`; a module NULL; a table NULL with a count; a fold or reactor without `fn` or `name`, or a list NULL with a count | the module, else none |
| 1 | `HUB_E_ARG` | some module has a fold and `mem` is NULL or not 64-aligned | none |
| 2 | `HUB_E_ROOT` | a type id in `0x0F00..0x0FFF`; `CLUB_CALLED` in a fold or reactor `in`; a root id other than `CLUB_NET_WANTED` in `emits`; a fold slice or read in 60..63 | the module |
| 3 | `HUB_E_SLICE_ID` | a fold slice or read of 64 or more | the module |
| 4 | `HUB_E_TOO_MANY` | types, folds, reactors, reads in total: the running total over modules passes its limit | the module where it passes |
| 4 | `HUB_E_TOO_MANY` | one reactor with more than 16 reads | its module |
| 4 | `HUB_E_TOO_MANY` | a 17th distinct output | the module of the reactor emitting it |
| 4 | `HUB_E_TOO_MANY` | index bytes above 8192 | none |
| 5 | `HUB_E_SLICE_BYTES` | a fold with `bytes` 0 or above `HUB_SLICE_MAX_BYTES` | the module |
| 6 | `HUB_E_TYPE_TWICE` | a type id declared twice, in one module or two | the later declarer |
| 7 | `HUB_E_SLICE_TWICE` | two folds on one sparse slice | owner of the later fold |
| 8 | `HUB_E_NO_SLICE` | a read of a sparse id no fold writes | the reader's module |
| 9 | `HUB_E_FACT_FROM_FACT` | a reactor with a durable type in `in` and a durable type in `emits` | its module |
| 10 | `HUB_E_WIRING` | `rxwire_validate` refuses (rank cycle, a fact nobody folds, an undeclared type, `max_emit` above 8, depth, id 0) | owner of the report's `fold`, else of its `reactor`, else none |
| 11 | `HUB_E_FANOUT` | W(t) > 16 for a row t (below); `wiring.type` = the first such id in table order | the module declaring t; none for a root type |
| 12 | `HUB_E_MEMORY` | `cap < hub_memory_bytes` | none |
| 13 | `HUB_E_RUNTIME` | `rx_init` refused: a defect, unreachable after checks 1..12 | none |

W(t) = sum over reactors r listing t in `in` (once each) of `r.max_emit x (1 + max over u in r.emits of W(u))`,
0 when no reactor consumes t. It bounds the internal events of one instant that starts with t, so the runtime's
cascade and effects buffers (16 each) never overflow. Two reactors of `max_emit` 8 on one command give 16 and open;
three of 6 give 18 and are refused.

## Running one input (`hub_run`)

| Result | When | Effect |
|---|---|---|
| `HUB_E_NOT_READY` | `h` NULL or not opened | nothing |
| `HUB_E_ARG` | `input`, `out`, `out->facts` or `out->signal` NULL | nothing |
| `HUB_E_TYPE` | the input's type is not a row | nothing |
| `HUB_E_KIND` | the input's row is `EV_DURABLE` | nothing |
| `HUB_E_SINK` | `out->facts` returned false | the slices include the facts; no signal delivered |
| `HUB_E_FAULT` | the instant had runtime fault flags | kept facts and signals delivered; `ran->flags` holds them |
| `HUB_OK` | done | as below |
| `HUB_E_RUNTIME` | the runtime refused the push or the step: a defect, not reachable | nothing delivered |

The version of the input is not checked (ruling 19). After the instant, if it produced facts, `out->facts` is
called once with all of them in emission order; then `out->signal` once per non-durable effect, in emission order.
So facts always come before signals, even a signal emitted earlier. The events are copies valid during the call;
their `seq` and `corr` are the runtime's and must be overwritten before storing. `ran` (may be NULL) is zeroed
first, then holds the facts handed over, the signals delivered and the fault flags. A command that changes nothing
calls neither callback.

## Replay (`hub_replay`)

One stored fact is pushed as an input and its instant runs with every output discarded: no callback, signals
emitted by reactors of facts are dropped, fault flags are ignored, no fact is produced (check 9 forbids a reactor
that turns a fact into a fact). Results: `HUB_E_NOT_READY`, `HUB_E_ARG` (NULL), `HUB_E_TYPE`, `HUB_E_KIND` (the row is
not `EV_DURABLE`), else `HUB_OK`. `CLUB_CALLED` replays as a fact without consumers.

Running inputs live and replaying the facts they produced into a fresh hub gives byte-identical slices, provided
modules follow the rules below.

## Rules for module designers

- A zeroed slice is the empty state.
- Folds and reactors read only `h.type` and the payload. `h.seq`, `h.corr` and `h.mono_ms` differ between the live
  run and the replay.
- A fact carries everything its fold needs; nothing depends on the order of effects inside an instant beyond
  emission order.

## Access

- `hub_type(h, id)`: the composed row, or NULL (not ready, unknown id).
- `hub_slice(h, slice)`, `hub_slice_bytes(h, slice)`: by sparse id; NULL / 0 for an id no fold writes, an id of 60
  or more, or a hub that is not ready.
- `hub_slices(h)`: `club_slices_t` whose `slice` is `hub_slice`.

## Sink (`hub_sink`)

`hub_sink(s)` gives a `club_sink_t` over `s->hub` and `s->out`. Its `submit(ctx, command, facts, cap, n_facts)` sets
`*n_facts` to 0 first, then checks in this order:

| Result | When |
|---|---|
| `CLUB_SUBMIT_FAILED` | `n_facts` NULL; `facts` NULL with `cap > 0`; (nothing run) |
| `CLUB_SUBMIT_BAD_COMMAND` | `command` NULL (nothing run) |
| `CLUB_SUBMIT_FAILED` | `s` NULL or `s->out` without a callback (nothing run) |
| `CLUB_SUBMIT_BAD_COMMAND` | `hub_run` gave `HUB_E_TYPE` or `HUB_E_KIND` (nothing run) |
| `CLUB_SUBMIT_FAILED` | `hub_run` gave `HUB_E_NOT_READY`, `HUB_E_ARG`, `HUB_E_SINK`, `HUB_E_FAULT` or `HUB_E_RUNTIME` |
| `CLUB_SUBMIT_TOO_MANY_FACTS` | more facts than `cap`: all went to `s->out`, the first `cap` are copied |
| `CLUB_SUBMIT_OK` | all facts went to `s->out` and are copied |

Whenever the command ran, `*n_facts` is the number of facts it produced (also on `HUB_E_SINK` and `HUB_E_FAULT`).
Copies carry the payloads exactly; their `seq` and `corr` are unspecified. Signals go to `s->out.signal`. Any
non-durable type may be submitted, root commands included.

## In-memory fact list for tests (`hub_memlog_t`)

`hub_memlog_out(m)`: `facts` appends the whole batch to `m->facts[n_facts..]` with each copy's `h.seq` set to its
1-based position, or stores none of it and returns false when it does not fit `facts_cap` (or `m` or `m->facts` is
NULL); `signal` stores into `m->signals`, or counts `signals_lost` when the list is full or absent.
`hub_memlog_replay(h, m)` replays `m->facts[0 .. n_facts)` in order and returns the first result other than
`HUB_OK`: `HUB_E_NOT_READY` first, then `HUB_E_ARG` for NULL `m` or NULL `facts` with `n_facts > 0`.

## Layout

`src/hub_open.c` (composition, memory, runtime start), `src/hub_check.c` (checks 1, 2, 3, 5), `src/hub_count.c`
(check 4, type table, outputs), `src/hub_meaning.c` (checks 6..9, row lookup), `src/hub_fanout.c` (check 11),
`src/hub_run.c` (run, replay, access), `src/hub_sink.c` (sink, memlog). Tests use invented modules in
`tests/hubfx.c` (ledger, tally, clock, greedy) and generated ones in `tests/hubgen.c`.

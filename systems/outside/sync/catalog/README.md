# outside.sync catalog

The subsystem catalog of the `sync` subsystem of the `outside` system of the club application (Outside, system 3, the
fourth subsystem: scope 4, kinds from 16384; `plan/wave5/port.md` sections 2.1, 4.5 and 4.7 and ruling D20 are the
contract). `sync` has the two tools of the old `synctool` (`get_sync_status`, `sync_now`), no state and no domain
module: its `sync_ask` (T675a) answers a status read and a "sync now" in the step of the call, and its `sync_view`
(T675b) writes the reply from `sync.answered` and the shared `outside.status` selector. The catalog lists the libraries
`clock`, `call`, `declare` and `signin`, so the entries it uses have kinds in this subsystem. Its `call.request_3` and
`endpoints.verdict` are in `systems/outside/foreign` (T676a).

| Index | Kind | Entry | Border | Fixed part | Tail (most) |
|---|---|---|---|---|---|
| 0 | `SYNC_RUN_WANTED` 16384 | `sync.run_wanted` | external | 8 (`sync_run_wanted`) | none |
| 1 | `SYNC_ANSWERED` 16385 | `sync.answered` | internal | 40 (`sync_answered`) | text: 256 |
| 2 | `SYNC_CLOCK_TICK` 16386 | `clock.tick` | library | | |
| 3 | `SYNC_CALL_ASKED` 16387 | `call.asked` | library | | |
| 4 | `SYNC_CALL_REPLY` 16388 | `call.reply` | library | | |
| 5 | `SYNC_DECLARE_ROW` 16389 | `declare.row` | library | | |
| 6 | `SYNC_SIGNIN_FETCH_NOW` 16390 | `signin.fetch_now` | library | | |
| 7 | `SYNC_SIGNIN_FETCH_STATUS` 16391 | `signin.fetch_status` | library | | |

Of `signin` only `fetch_now` (emitted by `sync_ask` for the key fetch, routed to Front's `mcp`) and `fetch_status`
(routed from Front, folded by `outside.status`) are listed; the other three entries belong to Front. `sync` holds no
connector record: each connector's `started` and `ended` are in its own catalog and are folded by `outside.status`
(T671c). It has no `imported_call`: the converter writes one only in the systems whose facts stand in the group
(port 7.2: Venue, Money, Front).

## Own records

`sync.run_wanted` (external, port 4.5 and D20): emitted once per chosen connector by `sync_ask`; folded by the sync
module of the connector it names (`icash_sync`, `d1_sync`, `viva_sync`), each through a fold-only bind to this kind,
to mark its next pull and push wanted. It has the shape of the old `club_sync_now_t`.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `adapter` | u8, 1..3 | the connector's subsystem slot: `SYNC_ADAPTER_ICASH` 1, `SYNC_ADAPTER_D1` 2, `SYNC_ADAPTER_VIVA` 3 |
| 1 | `reserved` | u8[7] | zero |

`sync.answered` (internal): the one answer of both tools, handled by `sync_view`. It starts with the 32-byte
`call_request` (nine rows, ranges as the other catalogs').

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `call` | `call_request` | the ticket, the start mark and the address of the call |
| 32 | `text_bytes` | u16, 0..256 | tail part: the argument error text |
| 34 | `outcome` | u8, 1..3 | `SYNC_OUTCOME_STATUS` 1 (a status read), `REQUESTED` 2, `BAD_ARGUMENTS` 3 |
| 35 | `systems` | u8, 0..15 | the systems asked, as bits in the old registry order: `SYNC_SYSTEM_POS` 1, `ACCESS` 2, `D1` 4, `VIVA` 8 (0 unless `REQUESTED`) |
| 36 | `reserved` | u32 | zero |

The tail holds the text of a bad argument, as `sync_ask` writes it from the old texts (`Bad argument <key>:
get_sync_status takes no arguments.`, `... sync_now takes only system.`, `... it must be a string.`, and the unknown
name with the names of the four systems); the longest is about 150 bytes, and 256 leaves room. The view prints it as
carried.

## Tool rows

`sync_table` holds the two rows of `tools/parity/golden/rows/sync.txt` byte for byte (name, title, description, schema,
flags: `DECLARE_READ_ONLY` for `get_sync_status`, `DECLARE_IDEMPOTENT` for `sync_now`); the row index is the call
ticket's `tool` (`SYNC_TOOL_STATUS` 0, `SYNC_TOOL_NOW` 1). The array is `extern` with the count `SYNC_TOOLS` (ruling
AT1). The table has no family, action or endpoint row: Front's table has them (T676d).

## Choices where the design is silent

- **Two own entries only.** 4.5 says "none (the tool answers 'asked')" for the conversation and names `sync_ask`
  (120 lines) and `sync_view` (240) as the whole subsystem, so there is no typed request: `sync_ask` emits
  `sync.run_wanted`, `signin.fetch_now` and `sync.answered` itself, and `sync.answered` stands for "answers" in the row.
- **One `run_wanted` per connector**, as the old code sent one `CLUB_SYNC_NOW` per adapter, in registry order. The
  key fetch is the old adapter `access`: it is asked by `signin.fetch_now`, not by `run_wanted`, so `adapter` has three
  values and `systems` has four bits.
- **The two numberings differ on purpose.** `adapter` is the subsystem slot (what a connector compares with its own);
  `systems` is the old registry order (pos, access, d1, viva), in which the status lines and the "Requested a sync of"
  line are written.
- **Texts not carried.** `the sync status is not available`, `no outside systems are connected` and `the sync request
  could not be recorded` cannot occur in the new system (the four systems are fixed, nothing is submitted through a
  sink that can fail); the view does not print them and the catalog has no outcome for them.

## `clock.wake`

`clock.wake` (`SYNC_CLOCK_WAKE` 16392, index 8) is appended after the last entry, so no kind listed before it moves;
`clock.tick` is now 16 bytes (`at_s`, `asked_s`), so its line and the head of `sync.lock` changed and the lock was
produced again with `tools/evlock.py write`. `tests/sync_wake_test.c` checks both against `tests/sync_before_wake.lock`,
this catalog's lock before the wake (`no_listed_kind_moves`, `every_listing_lock_is_produced_again`). No module emits or
folds the wake yet.

## Files

| File | Content |
|---|---|
| `sync_catalog.h`, `sync_catalog.c` | kinds, constants, structs, field rows, entries and the catalog |
| `sync_table.c` | the two tool rows |
| `sync.lock` | produced by `python3 -I -B tools/evlock.py write systems/outside/sync/catalog` |
| `tests/sync_lock_test.c` | layout and the lock against the catalog through `lib/rt/evcat` |
| `tests/sync_catalog_test.c` | name, scope, kind numbers, libraries, no collision, lock lines and head |
| `tests/sync_rows_test.c` | every own entry's rows against its struct, borders, tails |
| `tests/sync_payload_test.c` | every range at its edge and one past, reserved bytes, short and long parts |
| `tests/sync_table_test.c` | the tool rows against the golden file and `declare_table_check` |
| `tests/sync_values_fuzz.c` | layout and value check of both own entries against a model in standard C |

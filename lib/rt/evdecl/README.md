# evdecl

The declaration types of the event runtime: entries and fields, handlers, reads, selectors, modules, instances,
subsystems, systems, routes and applications, the kind scheme, the limits, the refusal reasons, and the runtime's
own catalog `rt` with its lock file. `evdecl.h` is a byte-for-byte copy of section 3.2 of `plan/wave5/runtime.md`,
and `runtime.lock` is the lock block of that section (its `reason` range line is `1 10` since T517c; no entry hash covers a range). Other modules are written against both; neither changes
without a change of the plan.

The header is declarations. The only data is the runtime catalog, `src/evdecl_runtime.c`: constant rows, no
writable data, no I/O, no calls. It depends on `lib/rt/evcontract` only.

## The kind scheme

A kind is `scope × 4096 + index` in the owning system's numbering. A catalog has at most 4,095 entries, so the
largest kind of any scope is one below `EV_SCOPE_KINDS` entries and `EV_NO_KIND` (`0xFFFF`) is never formed.

| Scope | Constant | Meaning |
|---|---|---|
| 0 | `EV_SCOPE_RUNTIME` | the runtime catalog `rt` |
| 1 to 5 | `EV_SCOPE_FIRST_SUBSYSTEM` to `EV_SCOPE_LAST_SUBSYSTEM` | the subsystems of a system, by slot |
| 14 | `EV_SCOPE_SLOT` (evcontract) | a module's slots; never stored |
| 15 | `EV_SCOPE_FOREIGN` | the system's foreign catalog |
| 16 | `EV_SCOPE_LIBRARY` | a library catalog's own scope marker; never part of a kind |

`EV_SCOPE_COUNT` is 16, the number of scopes a kind can carry.

## Limits

| Constant | Value | Constant | Value |
|---|---|---|---|
| `EV_MAX_SYSTEMS` | 16 | `EV_MAX_ROUTES` | 256 |
| `EV_MAX_SUBSYSTEMS` | 5 | `EV_MAX_INPUTS` | 256 |
| `EV_MAX_INSTANCES` | 20 | `EV_MAX_OUTLETS` | 256 |
| `EV_MAX_SHARED` | 8 | `EV_MAX_NAME_BYTES` | 47 |
| `EV_MAX_ENTRIES` | 4,095 | `EV_MAX_STEP_BYTES` | 16,777,216 |
| `EV_MAX_LIBRARIES` | 16 | `EV_MAX_INBOX_BYTES` | 67,108,864 |
| `EV_MAX_HANDLERS` | 64 | `EV_MAX_INBOX_INPUTS` | 65,536 |
| `EV_MAX_EMITS` | 16 | `EV_MAX_STATE_BYTES` | 67,108,864 |
| `EV_MAX_MOST` | 64 | `EV_MAX_SCRATCH_BYTES` | 16,777,216 |
| `EV_MAX_READS` | 16 | `EV_MAX_SELECTORS` | 8 |
| `EV_MAX_FOLDS` | 64 | `EV_MAX_SLOTS` | 64 |
| `EV_MAX_BINDS` | 64 | `EV_MAX_FIELDS` | 64 |

## Emit groups

An `ev_emit` row names `kind`, `most` and `entry`, and may name `group` and `group_most` after them (P766, ruling
CV). Rows of one handler row that share a `group` above 0 emit at most `group_most` records together in one call,
besides each row's own `most`; `group` 0 is no group and needs `group_most` 0. A group belongs to one handler row,
its rows agree on `group_most`, which is 1 to 64 like `most` (`evwire` findings 1 and 2); `evplan` bounds a group by
`group_most` times its largest record cascade, and `evstep` refuses the emit past `group_most` as
`EV_REFUSED_TOO_MANY_EMITS`. The two fields sit after `entry`, so a row written `{kind, most, entry}` keeps its
meaning; the build's `-Wmissing-field-initializers` asks such rows to name all five, so tables use designators.

## Record overheads

| Constant | Bytes | Meaning |
|---|---|---|
| `EV_RECORD_EVENT_OVERHEAD` | 48 | an EVENT record is 48 + round8(len): 16-byte frame, 32-byte head |
| `EV_RECORD_RECEIVED_OVERHEAD` | 64 | a RECEIVED record is 64 + round8(len): adds origin sequence and offset |
| `EV_STEP_REFUSAL_BYTES` | 80 | one refusal record: 48 + the 32-byte `rt.step_refused` |
| `EV_INBOX_ENTRY_OVERHEAD` | 8 | an inbox entry is 8 + round8(len) |

## Refusal reasons

`EV_REFUSED_NONE` 0, `UNDECLARED_EMIT` 1, `TOO_MANY_EMITS` 2, `BAD_LENGTH` 3, `INVALID_EMIT` 4,
`OPEN_RESERVATION` 5, `COMMIT_WITHOUT_RESERVE` 6, `OVER_BUDGET` 7, `STATE_CHANGED` 8, `SEAL_BROKEN` 9,
`BLOB_WINDOWS` 10 (a handler call asked for a third blob window, `plan/wave5/runtime.md` 3.8 "Blob windows"; ruling AC3, T517c).

## The runtime catalog

`ev_rt_catalog`: name `rt`, scope 0, no libraries. Both entries are external and recorded only.

| Index | Entry | Fixed part (offset) | Tail |
|---|---|---|---|
| 0 | `rt.step_refused` | `at_seq u64` (0), `origin_seq u64` (8), `reason u16` (16) bounded 1..10, `module u16` (18), `kind u16` (20), `emit_kind u16` (22), `origin_system u16` (24), `reserved u8[6]` (26) | none |
| 1 | `rt.started` | `starts u64` (0) | none |

`runtime.lock` is a plain data file next to the header; no build rule carries it. The code that checks it against
`ev_rt_catalog` is `lib/rt/evcat`, which owns the lock test.

## Tests

| File | Proves |
|---|---|
| `tests/evdecl_runtime_rows_test.c` | both rows field by field against the structs, `reason` bounded 1..10 and nothing else bounded, border and use, the catalog |
| `tests/evdecl_layout_test.c` | sizes and offsets of `ev_step_refused` and `ev_started`, an emit row's group fields after its entry and 0 when not named (P766), no padding, reasons numbered, `EV_REFUSED_SEAL_BROKEN` still 9 and `EV_REFUSED_BLOB_WINDOWS` 10, the last reason, enum values |
| `tests/evdecl_limits_test.c` | `inbox_inputs` and `EV_MAX_INBOX_INPUTS`, every formable kind below `EV_NO_KIND`, the scopes, record overheads against section 8.2, the limits |

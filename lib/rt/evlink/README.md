# evlink: links between systems, OPEN and IMPORT records, the model cursor

`evlink` keeps, for one raw event file, the routes between the systems of an application, one link cursor per target
system, the import state and the outlet sets the file stored. A host (`evhost`) feeds it every visited record during
recovery (`replay` false), then calls `evlink_begin`, writes the OPEN body of `evlink_body`, and peeks and takes
routed records as link inputs. A verification replay (`evreplay`) feeds it the same records with `replay` true; it
then builds its routes from the OPEN records alone and checks every RECEIVED record against a model cursor. It does
no I/O of its own beyond `rawfile_next` on the file it is given, allocates nothing and has no writable data outside
the `evlink` value. `evlink.h` is section 3.9 of `plan/wave5/runtime.md` with the two additions of the T518b row of section 13 (`EVLINK_DROPPED` and `evlink_dropped_at`).

Source files, by concern: `src/evlink_bytes.c` (little-endian loads, bounds-checked body reader and writer),
`src/evlink_decl.c` (systems, routes, catalogs and outlets of the build), `src/evlink_body.c` (`evlink_body`),
`src/evlink_open.c` (OPEN body walk and checks), `src/evlink_identity.c` (names and catalog heads, section 8.5),
`src/evlink_adopt.c` (taking a checked OPEN), `src/evlink_routes.c` (route tables, `evlink_begin` placement,
`evlink_routed`), `src/evlink_dropped.c` (the removed-route search of `evlink_begin`, `evlink_dropped_at`), `src/evlink_cursor.c` (`evlink_peek`, `evlink_take`, `evlink_pending`), `src/evlink_model.c`
(RECEIVED in both modes), `src/evlink_import.c` (IMPORT marks), `src/evlink_links.c` (`evlink_init`,
`evlink_apply`, `evlink_begin`, accessors, `evlink_prior_outlet`).

Routes are kept as indices: `from` and `into` of `evlink_route` are system indices (0-based, as in `evplan`); the
body stores system numbers (index + 1). A `since` of `UINT64_MAX` means not placed yet.

## OPEN body

All fields little-endian; the reader checks every length in 64 bits before it reads.

| Offset | Bytes | Field |
|---|---|---|
| 0 | 2 | system count `n`, 0 to 16 |
| 2 | 2 | route count `r`, 0 to 256 |
| 4 | 4 | zero |
| 8 | 8 | start number: the count of OPEN records in the file, this one included |
| 16 | 64 + 40c + round8(2o) per system | the systems, in index order (below) |
| after the systems | 16 per route | the routes, in this build's declaration order (below) |

One system:

| Offset | Bytes | Field |
|---|---|---|
| 0 | 48 | name, zero-padded, at most 47 bytes |
| 48 | 8 | link position: the offset its cursor examines next |
| 56 | 2 | catalog count `c` |
| 58 | 2 | outlet count `o` |
| 60 | 4 | zero |
| 64 | 40 per catalog | `u16` scope, 2 zero, `u32` entry count, 32 bytes chain head (`evcat_head`); scopes in order 0, subsystems, 15 |
| 64 + 40c | round8(2o) | `o` outlet kinds (`u16`, declaration order, `rt.step_refused` not listed), zero-padded to 8 |

One route: `u16` from system number, `u16` from kind, `u16` to system number, `u16` to kind, `u64` since.

Sizes, pinned by `evlink_body_test`: no systems and no routes is 16 bytes; the demo shape (kiosk with three
catalogs and four outlets, tally with two catalogs, four routes) is `16 + 192 + 144 + 64 = 416`, a record of 432;
the largest (16 systems with 47-byte names, 7 catalogs and 256 outlets each, 256 routes) is
`16 + 16 × 856 + 4,096 = 17,808`. A body above `cap` or above `RAWFILE_MAX_BODY_BYTES` writes nothing and returns 0.

## IMPORT body

| Offset | Bytes | Field |
|---|---|---|
| 0 | 2 | system count `n`: 0 for a begun mark, at most 16 for an ended one |
| 2 | 2 | state: 1 begun, 2 ended |
| 4 | 4 | zero |
| 8 | 8n | ended mark: last imported `seq` of each system |

| Record | Accepted when | Else |
|---|---|---|
| begun | `n` 0, body exactly 8 bytes, record at byte 64 in the group at 64, no IMPORT or OPEN before | `CORRUPT` for the body, `ORDER` for the place |
| ended | body exactly `8 + 8n`, a begun mark before, no OPEN since, first record of its group | `CORRUPT`, `ORDER` |
| any record after an ended mark in its group | never | `ORDER` |

The ended mark sets `import_end = offset + size + 40`, the end of its group after the COMMIT. The `seq` values are
not checked here (recovery and replay check them against the stored records). A state other than 1 or 2 is `CORRUPT`.

## Checks of an OPEN record (`evlink_apply`)

In order; nothing changes unless every check passes.

1. Walk: counts within the caps, zero fields zero, scopes strictly rising and below 16, system numbers of routes in
   `1..n` with from ≠ to, no bytes after the last route (`CORRUPT`).
2. Head: `n` above the build's system count, or below the count an earlier OPEN listed (`SYSTEMS`); start number
   other than the previous one plus 1 (`CORRUPT`).
3. Each system: its name is the build's name of that index (`SYSTEMS`); each listed catalog exists in the build,
   is at least as long, and `evcat_head` of the stored length equals the stored head (`CATALOG`); the position is
   8-aligned and in `[max(64, import_end), record group]` (`CORRUPT`).
4. Each route: `since` in the same bounds (`CORRUPT`).
5. Replay only: for every target the model knows, no routed record lies between its model position and the stored
   position (`SKIPPED`).
6. Adopt: start number, positions (recovery: the stored one; replay: the model's own, never moved back), routes
   (recovery: matched to this build's routes by the tuple, unmatched ones stay unknown; replay: the stored table),
   outlet sets (`latest` copied to `prior` first when a step group came since the previous OPEN).

## Where a route and a target start (`evlink_begin`)

`E` is the synced end before the OPEN group is written. Routes are placed first, then targets.

| Case | Route `since` | Target position |
|---|---|---|
| route listed in the last OPEN (same tuple) | kept | kept, moved past the origin of every later RECEIVED |
| new route into a target the last OPEN listed | `E` | kept |
| new route into a target the last OPEN did not list | `E` | `E` |
| backfill route into a target the last OPEN did not list | `max(64, import_end)` | smallest `since` of its backfill routes |
| backfill route into a target the last OPEN listed, route not listed | refused, `EVLINK_BACKFILL` | |
| backfill route listed in the last OPEN | kept, like any listed route | kept |
| first OPEN of a converted file | every route and target is new, so `E` (after the ended mark) | `E`, or `import_end` for backfill |
| begun mark without an ended mark | refused, `EVLINK_IMPORT`, nothing changes | |

`evlink_begin` in replay mode is `EVLINK_ARG`, as before. It grows `starts` by 1; `evlink_body` writes that number.

## A removed route with undelivered records (`EVLINK_DROPPED`)

A route the last OPEN listed and this build lacks (no route of this build has its `from`, `from_kind`, `into` and
`into_kind`) would, once the build drops it, leave the records of its `from_kind` that its target had not taken
unrouted: the target's position passes over them and nothing reports it. `evlink_begin` in live mode therefore
looks first, before it places any route or target. For each such route, in the order the last OPEN lists them, it
reads the file from the larger of the route's `since` and its target's position (the position already moved past the
origin of every later RECEIVED) up to the synced end, and looks for an EVENT of the route's `from_kind` in the
route's source system. If there is one, `evlink_begin` returns `EVLINK_DROPPED` and changes nothing else: `starts`,
routes and targets stay as recovery left them, so a second call answers the same. `evlink_dropped_at(links, &route,
&offset)` then gives the route's index in the last OPEN (0-based, in the order of the stored table) and the offset of
the first such record; it is false after any `evlink_begin` that found nothing (and stays true after a drop until the next `evlink_begin`), for NULL pointers, and before the
first `evlink_begin`.

- The rule judges each removed route alone: a new route of the same kinds into another target starts at the end of
  the file, so it never carries the old records; the removed route's undelivered records still count.
- A record before the larger of `since` and the position does not count (the route never carried it, or its target
  took it). A record in a torn or unsynced tail does not count, because the read stops at the synced end.
- Cost: one read of the file from the start point to the synced end per removed route, through the windows of `evlink`
  (the OPEN record is read through the window of system 0, the search through the window of the route's target, or of
  its source when the target is system 0); at most 256 routes. Every value taken from the stored table is checked
  against the build's system count before it indexes anything; a read failure is `EVLINK_IO` or `EVLINK_CORRUPT`.
- An OPEN that lies at or past the synced end (a caller applied a record that the file does not hold) has no
  records after it to lose, so the search is skipped.
- The result lives in the handle's own fields `dropped_offset`, `dropped_route` and `dropped`, cleared at the start of
  every `evlink_begin`; `evlink_dropped_at` answers from them until the next `evlink_begin`, whatever is peeked,
  taken or read in between. The search clobbers the windows, so `evlink_begin` also forgets every cursor cache.
- Replay mode is unchanged: `evlink_begin` is `EVLINK_ARG`, and the model routes of `evlink_apply` still come from
  the stored OPEN records, so `evreplay` agrees with the file as before.

What the operator does when the host refuses with `EVLINK_DROPPED` (`EVHOST_LINKS`, the file untouched): bring the
route back in the build, so the records are delivered, or deliver and remove in two builds: run a build that still
has the route until the target has taken everything the route carries (`evlink_pending` 0), then the build without it.

## Delivery of one routed record, step by step

1. System A commits a group holding EVENT `e` (kind `k`, offset `p`). The synced end moves past it.
2. The host calls `evlink_peek(links, B)`. The cursor of B, started lazily at B's position in B's window, reads the
   committed records from its position; each record not routed into B moves the position past it.
3. `e` is routed into B when it is an EVENT of a system other than B, and either it is `rt.step_refused` whose
   payload's `origin_system` is B's number, or a route A → B with from kind `k` has `since <= p`. Its kind for B is
   `rt.step_refused` or the route's `into_kind`. `peek` returns it, holds it, and sets the position to `p`.
4. `evstep_run` writes a RECEIVED record in B: origin (A's number, `e.seq`, `p`), `len`, `time_us` and payload of
   `e`, kind the mapped kind. The host calls `evlink_take`: B's position moves to `p + 48 + round8(len)`.
5. The group holding the RECEIVED commits (two syncs). Recovery later reads that RECEIVED and moves B's position to
   at least the end of `e`; the next OPEN stores that position.

## Records of the group being written (`evlink_area`, P762)

When the host sets `evhost_config.links_in_group`, it hands the links its group area before each turn
(`evlink_area(links, area, base, used)`: the area's bytes, the file offset of its first byte, and the bytes its finished
steps hold) and clears it when the group stops filling. A cursor that reaches the synced end then reads on into the
area: each record is copied into the target's window and parsed at its file offset, so the payload a step reads is never
inside the area, and the cursor's window is marked stale (it is read again from the file at the next turn). A record
larger than the window is left for after the COMMIT. So a reply routed back in the same group is taken in that group:
the club's call is one group of two syncs instead of three groups. A torn group loses the origin and its copies
together, and recovery and replay accept an origin earlier in the same group (above). Tests:
`evhost_link`'s `link_reply_comes_back_in_the_same_group_with_links_in_group`, `evhost_replay`'s
`a_file_with_links_in_group_replays_same`, `evhost_crash_point`'s two `with_links_in_group_*` sweeps,
`evlink_model`'s `model_takes_an_origin_earlier_in_the_same_group`, `model_reports_an_origin_after_its_copy_in_the_same_group`
and `model_reports_an_origin_in_a_later_group`.

## The model cursor (replay mode)

Replay keeps its own position per target, starting at the first OPEN that lists the target, and its routes from the
OPEN in force. For each RECEIVED in B, `evlink_apply` requires all of:

- B is listed by an OPEN so far, and some record is routed into B at or after the model position (`MISMATCH`);
- that record's system, `seq` and offset equal the RECEIVED origin's (a duplicate or a skipped record fails here);
- the RECEIVED kind is the mapped kind; `len`, `time_us` and every payload byte equal the origin's;
- the origin record ends at or before the RECEIVED record itself: in an earlier group or earlier in the same group
  (P762, amending C9 and BY1; an origin after its copy or in a later group is `MISMATCH`, and a reader that sees only
  synced bytes never sees an origin in a torn or uncommitted group).

Then the model takes the record. At an OPEN, step 5 above checks that the stored position did not jump over a routed
record; a stored position behind the model is accepted and the model keeps its own. `evlink_pending` counts what is
routed and not yet delivered.

## Why delivery is exactly once across a crash

A RECEIVED is written only inside a committed group, and B's position at open is the last OPEN's stored position
moved past the origin of every later RECEIVED in B. Each crash point:

| Crash | What the file holds | Next open |
|---|---|---|
| after `peek`, before the group with the RECEIVED is synced | the group's bytes, if any, have no COMMIT: `rawfile` cuts them | position from the last OPEN and earlier RECEIVEDs, still before `e`: `e` is delivered once, later |
| after the records' sync, before the COMMIT | same: no COMMIT frame, torn tail cut | same |
| after the COMMIT is synced | the RECEIVED is committed | recovery moves the position past `e`: never delivered again |
| while the OPEN group is written | torn OPEN cut, or the OPEN committed with the positions recovery computed | the same positions either way; an OPEN never moves a position past an undelivered record (the model checks it) |
| inside the imported range | links never start before `import_end` | nothing of the range is delivered or redelivered |

Order is file order: a cursor only moves forward and each RECEIVED must be the model's next routed record.
`evlink_crash_test` runs a 14-delivery scenario of three systems, kills the file system at every one of its steps,
revives, reopens, drains, and checks with a second, independent oracle over the records that every routed record has
exactly one RECEIVED, and that replay is clean with nothing pending.

## Choices where the contract is silent

- `evlink_init` also refuses a `window_bytes` that is not a multiple of 8, so each target's window stays 8-aligned.
- A stored position or `since` must be 8-aligned and in `[max(64, import_end), OPEN group]`; outside is `CORRUPT`.
- An OPEN listing fewer systems than an earlier OPEN is `SYSTEMS` (systems only grow).
- The start number must be exactly the previous one plus 1 (`CORRUPT`).
- Recovery: a RECEIVED whose origin lies before `max(64, import_end)` or ends after the record's group is `CORRUPT`;
  a RECEIVED of a system outside the build is `SYSTEMS`.
- Records inside the imported range are not looked at: no position moves and no step group.
- `evlink_prior_outlet` is false when no OPEN came before the last step group; `rt.step_refused` is true otherwise.
- `evlink_peek` before the target is placed, or for a target outside the build, is `EVLINK_ARG`.
- `evlink_pending` stops counting at a cursor error and keeps the position it had.

## Tests

`evlink_body_test` (sizes 16, 416 / 432, 17,808, byte pins, round trip), `evlink_identity_test` (section 8.5 and
every OPEN refusal), `evlink_begin_test` (route and target placement, backfill, `init`), `evlink_import_test`
(marks, order, `import_end`), `evlink_outlets_test` (prior outlets, last step group), `evlink_cursor_test` (peek,
take, many-to-one, two routes out, refusals routed back, pending), `evlink_model_test` (duplicate, skip, changed
byte, kind, time, length, origin, stored positions), `evlink_crash_test` (exactly once at every crash step, new
route, backfill into a new system, imported range, unfinished import), `evlink_dropped_test` (the removed-route
search: nothing pending, one pending record with route and offset and the file unchanged, records before the position,
a new route beside a removed one, a gone system, replay mode, several removed routes, a record exactly at `since` and
at the target's position, before `since`, in the last group, in a torn tail, of another system, 256 routes). Fuzz targets: `evlink_open_fuzz` (OPEN and
IMPORT bodies, random and mutated, both modes, round trip of accepted bodies; `EVLINK_DROPPED` from `evlink_begin` is a defined outcome there, though the
fuzzed OPEN is never in the file, so the search is skipped) and `evlink_model_fuzz` (random
host runs with at most one injected delivery fault; replay must report it, and only it).

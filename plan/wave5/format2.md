# P710: file format 2, a RECEIVED record by reference (B2, ruling BX1): the design

*2026-12-06 · read-only design · code at `wave5` 838159d6 (`/data/simple-wt/W5`) · BX1 read from the lead's draft
(`ruling_BX.md`; not yet on wave5) · nothing in any worktree changed · one measurement with P716's and P714's built
`parity_new` (section 7)*

Read for this design: BX1, BV, BW; `perf-review.md` 4 and 8 to 10; `perf.md` 2 and 6; `runtime.md` 3.4, 3.8, 3.9,
3.10, 3.11, 8, 10; `lib/rt/rawfile` (README, `rawfile.h`, every source file), `lib/rt/evlink` (model, links, cursor,
routes), `lib/rt/evstep` (input, run, loop, guard, refuse, seal, checks), `lib/rt/evreplay` (step, walk, fold, run,
link), `lib/rt/evhost` (run, recover, finish, start, memory, group), `lib/rt/evtest` (src and the tests that read
host files), `lib/sim/hostsim/src/hostsim_file.c`, `tools/convert/frame` (`convert_group.c`, README), the two Python
readers and their tests, `apps/club/app/club_host.c`, `apps/demo/app/demo_served_host.c` and their tests, and every
test that reads or writes a RECEIVED record (list in 2.4).

Sections 1 to 7 answer items 1 to 7 of the brief. Section 8 lists what does not hold, or holds only with a ruling.
The build should not start before the lead has ruled on 8.1 and 8.2.

---

## 1. The record

### 1.1 Bytes of a RECEIVED record in format 2 (always 72 bytes)

There is no full RECEIVED record in format 2. Type 2 always means a reference to an origin in the same file, and the
record is always 72 bytes. A reader cannot tell a reference from a full copy by its size: a format 1 RECEIVED with
a payload of 1 to 8 bytes is also 72 bytes (`wide_before.raw` holds two such records). So the reader tells them apart
by the header version only, and format 2 code refuses any other version. Little-endian everywhere, as now.

| Offset | Bytes | Field | Value and rule |
|---|---|---|---|
| 0 | 4 | frame CRC | CRC-32C of bytes `[4, 72)` |
| 4 | 4 | `size` | 72 (`RAWFILE_REFERENCE_BYTES`); any other size of a type 2 record is invalid |
| 8 | 2 | system | the receiving system's number (index + 1), not 0 |
| 10 | 1 | type | 2 (RECEIVED) |
| 11 | 1 | zero | 0 |
| 12 | 4 | detail | the origin's system number, 1 to 65,535, not the record's own system |
| 16 | 8 | `origin_seq` | the origin EVENT's `seq` |
| 24 | 8 | `origin_offset` | the file offset of the origin EVENT record: 8-aligned and at least 64 |
| 32 | 4 | `len` | the origin's payload length, at most `EV_MAX_PAYLOAD_BYTES` (65,504) |
| 36 | 2 | `kind` | the receiving kind: the route's `into_kind`, or 0 for a routed refusal |
| 38 | 2 | `reserved` | 0 |
| 40 | 8 | `seq` | the receiving system's next `seq` |
| 48 | 8 | `cause` | 0. Every writer stores 0 (`evhost_run.c:51-52`, `convert_group.c:121`). Parse does not check it, as in format 1 |
| 56 | 8 | `time_us` | the origin's `time_us` (decision 10) |
| 64 | 4 | `origin_crc` | the origin record's own frame CRC: the 4 bytes at the origin's offset 0 |
| 68 | 4 | zero | 0 |

**The CRC.** The algorithm is CRC-32C (Castagnoli), the file's own `rawfile_crc32c`: reflected polynomial
`0x82F63B78`, initial value `0xFFFFFFFF`, final XOR `0xFFFFFFFF`, and `"123456789"` gives `0xE3069283`.

`origin_crc` covers the origin record's bytes `[4, size)`: its size, system, type, detail, the whole head (`len`,
`kind`, `seq`, `cause`, `time_us`), the payload and its zero padding. So it is a CRC of the payload, and it also binds
the head. That is a refinement of BX1's words "the payload's CRC" (section 8.2).

- **Write.** The writer copies 4 bytes it already holds, because the origin it references was just parsed and
  checked. So it computes no CRC.
- **Read.** The reader parses the origin, which checks the origin's CRC once, and compares 4 bytes.

The other design would be a CRC-32C of the payload bytes `[0, len)` only. It costs one more pass over every routed
payload when a reference is written and again when it is resolved. It also needs a CRC-32C in the Python readers,
which have none, and it binds less.

### 1.2 Parsing (`rawfile_parse`, `rawfile_decode` of `rawfile_parse.c:39-46`)

A RECEIVED record parses when all of the following hold:

- the frame passes the checks that apply today;
- `size` is 72 and the CRC matches;
- detail is 1 to 65,535 and is not its own system;
- `reserved` is 0 and `len` is at most 65,504;
- `origin_offset` is 8-aligned and at least 64;
- bytes 68 to 71 are zero.

Parsing then sets:

- `record.origin = {system, seq, offset, crc}`;
- `record.crc` to the frame CRC (bytes 0 to 3; a new field, set for every record type);
- `record.payload = NULL`.

The rule "size equals the formula" of format 1 goes for RECEIVED. Parsing cannot check where the origin lies, because
`offset` is an area offset in `evstep`. Section 1.4 does that check, and the commit does it again.

`rawfile_put_event` with an origin writes these 72 bytes: frame, origin, head, `origin->crc` at 64 and zeros at 68.
It returns 72, and as today it does not seal. `rawfile_event_bytes(RAWFILE_RECEIVED, len)` is 72 for every
`len <= 65,504`, else 0.

### 1.3 The header

The header keeps its 64 bytes, magic, sizes, `group_max`, frame bytes, file value and CRC. Only the version changes:
offset 8 is **2** (`RAWFILE_VERSION = 2`). `rawfile_header_check` (`rawfile_header.c:20-26`) refuses any other
version as a bad header, `RAWFILE_CORRUPT`. So a version 1 file is never misread as version 2.

### 1.4 Resolving a reference: `rawfile_resolve` (new, `lib/rt/rawfile`)

```c
rawfile_rc rawfile_resolve(const rawfile *file, rawfile_record *record, unsigned char *window, uint32_t window_cap);
```

`record` is a RECEIVED record read from `file` (by a visit, a cursor or a parse of a committed group), and
`record->group` is the offset of its group's first record. The function reads exactly `48 + round8(len)` bytes at
`origin_offset` with one `read_at` into `window`, checks them, and on `RAWFILE_OK` sets `record->payload` to the
origin's payload in `window`. That pointer is valid until the window is used again. Nothing else changes, and
`record` changes only on OK.

| Case | Result |
|---|---|
| NULL pointer; a record that is not RECEIVED; `window` not 8-aligned, or `window_cap` below `RAWFILE_ORIGIN_WINDOW_BYTES` (65,552) | `RAWFILE_ARG` |
| closed file | `RAWFILE_CLOSED` |
| **missing**: `origin_offset` below 64 or unaligned; the origin does not end at or before `record->group` (it lies in, or after, the reference's own group, or past the synced end) | `RAWFILE_CORRUPT` |
| **short or damaged**: the bytes there do not parse as one record of exactly `48 + round8(len)` bytes (another size, a bad CRC) | `RAWFILE_CORRUPT` |
| **another kind**: not an EVENT; or the EVENT is of another system, `seq`, `len` or `time_us` than the reference names | `RAWFILE_CORRUPT` |
| **CRC differs**: the origin's frame CRC is not `record->origin.crc` | `RAWFILE_CORRUPT` |
| a port failure, or a read shorter than asked | `RAWFILE_IO` |

Every `RAWFILE_CORRUPT` above is damage. The test name `a_reference_to_a_missing_origin_is_damage` covers the first
row, and sibling tests cover the others (5.1). The callers map it to `EVHOST_CORRUPT` and `EVREPLAY_CORRUPT`, with
the reference's offset in the report. An origin is always an EVENT, because `evlink_routed` routes only EVENT
records (`evlink_routes.c:116`). So references never chain.

The route is not checked here. The kind mapping is `evlink`'s check in replay (2.2). Recovery checks no route today
either (`runtime.md` 10.1).

### 1.5 The LINK rule, now enforced at three places

The design allows an origin **in an earlier committed group only**, never in the same group. It is enforced at three
places:

1. the cursors, which read only committed bytes;
2. `rawfile_commit`, which gains one check without I/O: a RECEIVED whose origin does not end at or before the synced
   end is `RAWFILE_DAMAGED`, and nothing is written;
3. `rawfile_resolve`.

S1 (P711) would have to change all three together.

### 1.6 What of format 1 goes, and what is rewritten

**Format 1 goes.** These parts are removed:

- version 1 headers;
- the full RECEIVED form (`64 + round8(len)`, payload at 64);
- `rawfile_event_bytes(RECEIVED) = 64 + round8(len)`;
- the payload `memcmp` of `evlink`'s model (`evlink_model.c:31-38`);
- the converter's staged full copies (`convert_group.c:25-32, 117-127`);
- every test writer that copies a payload at `RAWFILE_RECEIVED_HEAD_AT + 32`.

No decoder of version 1 stays in any reader, C or Python.

**Constants that stay.** `RAWFILE_ORIGIN_BYTES` (16) and `RAWFILE_RECEIVED_HEAD_AT` (32) stay. So does
`RAWFILE_MAX_RECORD_BYTES` at 65,568: the largest record is now an EVENT of 65,552 bytes, but the constant keeps its
value so that `RAWFILE_MIN_GROUP_BYTES`, `RAWFILE_MIN_WINDOW_BYTES` and their pins (the host test pair's 65,568) do
not move. `EV_RECORD_RECEIVED_OVERHEAD` keeps 64 with a new meaning (4.5).

**Committed raw files** (`git ls-files '*.raw'`):

| File | Its tool | Format 2 |
|---|---|---|
| `tools/bench/phase3/tests/data/small.raw` | `parity_new sim tools/bench/phase3/tests/data/small.case - <transcript> small.raw` (decisions.md "Regenerating after a later catalog merge") | regenerated. 131,392 → **88,088 bytes** (computed: −38,936 for Front's 38 `declare.row`, −3,560 for 89 `endpoints.verdict`, −808 others); still 450 records |
| `lib/rt/evhost/tests/data/wide_before.raw` | none any more: "written by the host before P714" | **cannot be regenerated by its tool** (section 8.1) |

**Pinned sizes** rewritten in the same change:

- `phase3_new_program_test.c:52` and `phase3_replay_test.c:31, 61`: `bytes 131392` becomes 88,088.
- `SMALL_RECORDS 450` and `SMALL_FOLDED 449` stay. `DAMAGE_AT 20000` stays inside the file, but which record it hits
  changes, so the expected result is checked again.
- `wide_before.raw` keeps 3,152 bytes and `BEFORE_GROUPS = 14` under the mechanical rewrite of 8.1.
- The converter's pinned group counts (`convert_groups_test.c`, the venue, front, money and books kits) move: a
  delivery now stages 72 bytes, so groups are cut later.

No other committed file holds format bytes. The `tools/dump/new/golden` files are old dlog files.

---

## 2. Every reader and writer of RECEIVED payloads

### 2.1 The engine's input path (`lib/rt/evstep`): **copy the origin into the area**

**What changes.** Today `evstep_put_input` (`evstep_input.c:8-20`) writes the full input record, payload included,
into the area. Every handler and fold runs on that copy (`evstep_loop.c:34-46`), and the area is what `rawfile_commit`
writes.

**Option rejected: run from an outside pointer, as `evstep_call` does.** This would run the step on the link window or
the origin window, guarded like `call->payload` (`evstep_guard.c:34-38` chains the outside payload's digest). It
loses two things the area gives today, with no reliability gained back:

- **Reads past the record.** A read past the payload sees zeros, both live and in replay (rule C8 of 8.7). With an
  outside pointer it would see the next file records live (in the link window) and other bytes in replay (in the
  origin window), so a live run and its replay could diverge.
- **Overruns.** A write past the payload into its padding or into the next record is found by the step's region
  digest and seals today. In a link window it is found by nothing: at best the next peek reports a CRC failure
  (`EVLINK_CORRUPT`), and nothing names the module.

**The chosen design: a running form, then compaction.**

- **Start of a routed step** (`start_input`, `evstep_run.c:83-93`). The engine writes the input's *running form* at
  `work->start`. It is the byte image of format 1: the 64-byte prefix (frame of type 2, origin, head), then a copy of
  `input->payload`, zero-padded. Its size is `max(64 + round8(len), 72)`, and it is sealed: the CRC covers
  `[4, running size)`, and the frame's size field holds the running size. `input->payload` must still lie outside
  the area (`evstep_checks.c:35-40`, unchanged).
- **During the step.** Handlers and folds get `head` and `start + 64`. Process (`evstep_loop.c:34-46`) and
  `evstep_verify_seals` (`evstep_loop.c:55-66`) treat the first record of a routed step by its running form: they
  check its seal with `rawfile_crc32c`, not with `rawfile_parse`, which refuses a type 2 record that is not 72 bytes.
  The guard is unchanged: its region digest from `base` covers the running form, as it covers the full input today.
- **End of a step that was not refused** (new, in `evstep_run.c` after `evstep_process`):
  1. Check the running form's seal again. A write into the input refuses the step with `EV_REFUSED_SEAL_BROKEN`,
     naming no module, and the step goes on to the refusal path. Today a host without `check_states` would find
     the same write at `rawfile_commit` as `RAWFILE_DAMAGED` and fail. With `check_states` it is the same refusal
     as today.
  2. Write the 72-byte reference at `start` with `rawfile_put_event` and seal it.
  3. Move the step's outputs (`[start + running, end)`) with `memmove` to `start + 72`. That is down by
     `round8(len) − 8` bytes, or up by 8 when `len` is 0.
  4. Zero the bytes it freed and set `end`. `evstep_result.bytes` is the stored size.
- **Refusal** (`evstep_refuse.c:69-78`). The step is zeroed as today. Then it is the reference (72 bytes, from the
  input's `origin` and the CRC) followed by the refusal record. No copy is written.

**What the area holds.** During a routed step, it holds the running form (`max(64 + round8(len), 72)` bytes) and then
the outputs. After the step, done or refused, it holds the 72-byte reference and then the outputs or the refusal.
`rawfile_commit` parses every record. A running form that somehow survived into a commit is not 72 bytes, so the
commit is `RAWFILE_DAMAGED` and the host stops.

**Room.** A step's room is unchanged: the running form is today's full record. The one exception is a routed kind
whose largest payload is 0, where the running form is 72 bytes, not 64. `evplan`'s routed input room
(`evplan_budget.c:8-16`) becomes `max(64 + round8(max len), 72) − 48` over the EVENT row's bound. That is the same
16 bytes as today unless a routed kind has an empty payload: 0-byte entries are allowed (evcat README, `EVCAT_PADDING`
row), and the build lists any that are routed.

Without that change the refusal path of such a kind would need 152 bytes against a reservation of 144. Reservations,
`evhost_group_fits` and `evhost_same_test` do not move otherwise.

**Callers' duty.** `rawfile_origin` gains `crc`: the origin record's frame CRC.

- The host's `link_step` (`evhost_run.c:45-58`) sets it from `delivery->record.crc`, a record the link cursor parsed
  out of committed bytes. The payload comes from the link window, as today, and needs no resolving.
- Replay sets it from the stored reference, after `rawfile_resolve` has checked it against the origin (2.3).

**Costs.** CRC passes over a routed payload: a seal, the check in process, the check at compaction, and the check in
`verify_seals` with `check_states`. Today: a seal, the parse in process, `verify_seals`, and the parse in
`rawfile_commit`. That is the same count, and the commit now parses 72 bytes. Compaction adds one `memmove` of the
outputs, 1 to 12 KB a call.

### 2.2 Table of readers and writers

The "origin window" is 65,552 bytes (`RAWFILE_ORIGIN_WINDOW_BYTES` = 16 + `EV_MAX_EVENT_BYTES`): the largest EVENT,
so it holds any origin. "Damage" means `rawfile_resolve`'s `RAWFILE_CORRUPT` (1.4). Missing, short, another kind and
a differing CRC all get the same answer, named by the result and the offset.

| Reader or writer | Where | How it gets the payload in format 2 | Window: size, owner, pinned memory | Missing, short, other kind, CRC differs |
|---|---|---|---|---|
| Engine, routed input (writer) | `evstep_input.c:8-20`, `evstep_run.c:24-27, 83-111`, `evstep_loop.c:12-17, 34-46, 55-66`, `evstep_refuse.c:69-78` | its caller gives the payload. It runs on a copy (2.1) and writes the reference with `origin->crc` | none of its own: the copy lives in the step's reservation | not its business: the caller resolved the payload, or took it from committed bytes |
| Host live link step (writer) | `evhost_run.c:45-58` | the origin from `evlink_peek` (the link window, committed bytes). `origin.crc = record.crc` | the per-system link window (unchanged) | n/a: the cursor parsed the origin (`EVLINK_CORRUPT` → `EVHOST_CORRUPT`, as today) |
| Host recovery | `evhost_recover.c:46-79` (`check_event`, `recover_event`, `visit`) | `visit` copies the record, calls `rawfile_resolve` into the origin window, then checks the layout, applies the link and folds the resolved copy | **host origin window**: 65,552 bytes, owned by `evhost`, after the spare window in `config.memory` (accessor inside `evhost`, no header field) | `EVHOST_CORRUPT`, with `report.offset` the reference's and `report.system` and `report.seq`. The file is unchanged, because the walk stops before any tail is judged; the lock is released |
| Host refold after a refusal | `evhost_finish.c:28-55` | the cursor stays on the spare window. A RECEIVED of the refused system is resolved into the origin window before `evcat_layout` and `evstep_fold` | host origin window | `EVHOST_CORRUPT`. The host closes (`evhost_group_finish`, `evhost_finish.c:90-102`) |
| Host outlet delivery | `evhost_finish.c:57-70`, `evhost_deliver_record` `17-26` | a RECEIVED outlet parsed from the area gets `record.group = group->base`, is resolved into the origin window, then delivered. `delivery.payload` is valid during `deliver` only, as today | host origin window | `EVHOST_CORRUPT` (`evhost_group_finish` closes). The group is committed, so recovery then refuses the file at that reference |
| Host redelivery at open | `evhost_start.c:24-49` | the cursor stays on the spare window. A redeliverable RECEIVED is resolved into the origin window, then delivered with `again` | host origin window | `EVHOST_CORRUPT`, not open, lock released |
| Which RECEIVED kinds are outlets | `evhost_finish.c:9-15` | kind 0 (a routed refusal, always an outlet: `evlink_prior_outlet`, `evlink_links.c:84-89`) and any declared outlet kind routed in. Front's routed refusals reach the socket and the clock driver (BL6, D5) resolved | | |
| Replay walk | `evreplay_walk.c:56-67` (`take_record`) | before `evreplay_check_stored`, `evreplay_link` and `evreplay_start`, a RECEIVED is copied and resolved into the replay origin window. Every later use gets the resolved copy: `input_of` (`evreplay_step.c:13-21`), `fold_stored` and `fold_unrouted` (`evreplay_fold.c:7-22`), the imported range. `evreplay_compare` still compares the stored 72 bytes with the compacted step | **replay origin window**: 65,552 bytes, owned by `evreplay`, after the spare window in `config.memory` (`evreplay_run.c:43-55`) | `EVREPLAY_CORRUPT` at the reference's offset. A reference that resolves but names an origin the model did not route there is `EVREPLAY_LINK` (`EVLINK_MISMATCH`) |
| Replay refold | `evreplay_fold.c:30-54` | the cursor stays on the spare window; a RECEIVED is resolved into the origin window | replay origin window | `EVREPLAY_CORRUPT` |
| `evlink` recovery mode | `evlink_model.c:7-23` | reads no payload: `origin_end` uses `origin_offset` and `len`, unchanged | none | `EVLINK_CORRUPT` as today when the origin does not end before the group |
| `evlink` model (replay) | `evlink_model.c:25-50` | the model cursor holds the origin. `same_content` compares kind, `len` and `time_us` as today, and `record->origin.crc == origin->crc` in place of the payload `memcmp` | the model's per-system windows (unchanged) | `EVLINK_MISMATCH`, as today |
| `evlink` live peeks, dropped-route search | `evlink_cursor.c`, `evlink_dropped.c` | read only EVENT records. A RECEIVED is never an origin | unchanged | n/a |
| `evtest` | `src`: none. `evtest_kit_step.c:35` and `tests/chain_twin.c:109` pass `origin = NULL`; the kit never makes a routed input, and `evtest_output.c` and `evtest_place.c` parse EVENT outputs only | tests that read host files resolve with a 65,552-byte static window: `evtest_kit_host_test.c:29`, `rest_host.c:151-161`, `rest_compare.c:28-33` | test-owned static window | the test fails (the walk stops `RAWFILE_REFUSED`) |
| `hostsim` | `hostsim_file.c:81-106` (`records_args`, `hostsim_records`) | `hostsim_records` resolves every RECEIVED before calling the caller's visit, so `newkit_records` (`tools/parity/new/tests/newkit.c:127-147`) and the demo root kit (`apps/demo/root/tests/kit_file.c:19-31`) see payloads. `hostsim_replay` goes through `evreplay` | the last 65,552 bytes of the template's memory. The walk buffer becomes `memory.size − 65,552`, and the template holds at least a group plus 40 | `RAWFILE_CORRUPT` from `hostsim_records` (the visit returns false; a dangling reference is damage) |
| Converter (writer) | `convert_group.c:13-19, 25-32, 46-81, 117-127, 134-147` | `write_event` seals the origin. `stage_routes` stages 72-byte references with `origin.crc` read from the sealed origin (bytes 0 to 3 at its place). `deliver_one` puts the reference, with no payload copy. `staged_need` is 72 a route. The delivery is still checked against the target kind's entry with the item's payload. The origin group is committed (`convert_commit`) before the references are written (`convert_close_group`, `77-81`) | the staged area, now 72 bytes a route | n/a: it writes |
| Python `eventfile.py` | `tools/bench/phase3/eventfile.py:28-51` | reads no payload. It checks the magic and version 2 (else `ValueError`) and refuses a RECEIVED of size other than 72 | none | it never resolves |
| Python `attribute.py` | `tools/bench/perf/attribute.py:18-71` (and `tables.py:8` `PARTS`) | a RECEIVED becomes frame 16 + origin 16 + head 32 + a new part `reference` 8, with `fixed`, `tail` and `padding` 0 (the payload is counted once, at its origin). Version check as above | none | it never resolves |
| `tools/clockcheck` (P728, planned, not on wave5) | `perf-ticks.md` 5.3: reads a raw file through `lib/rt/evreplay` | L5 and L6 count "a kind-0 record with a cause". Routed refusals are RECEIVED with `cause` 0, so they never need a payload. Any RECEIVED payload it reads comes resolved from `evreplay` or from `rawfile_resolve` with its own 65,552-byte window | its own, or `evreplay`'s | fails closed (damage) |
| Test writers of RECEIVED bytes | `apps/demo/exit/tests/exit_convert.c:43-50`, `exit_damage.c`, `exit_damage_cases.c:188`, `lib/rt/rawfile/tests/*`, `lib/rt/evreplay/tests/replay_conv.c`, `lib/rt/evlink/tests/link_kit.c`, `link_group.c`, `tools/convert/*/tests` | write references with `rawfile_put_event` and an origin CRC | | |
| Test readers of RECEIVED payloads | `apps/demo/exit/tests/exit_walk.c:47, 90, 109-118`, `exit_links.c:19, 45`; `lib/rt/evhost/tests/kit_file.c`, `kit_crash.c`, `fuzz_fill.c`; `lib/rt/evreplay/tests/replay_files.c`, `replay_check.c`; `tools/convert/front/tests/front_delivery_test.c` and the convert kits; `lib/sim/hostsim/tests/fixture_run.c:115`, `j1_run.c:116` (counts only, no change) | each resolves with a test-owned 65,552-byte window | | |

### 2.3 Memory pinned per application (the second window)

`evhost_memory_bytes` (`evhost_memory.c:72-83`) and `evreplay_memory_bytes` (`evreplay_run.c:32-41`) each grow by
65,552 bytes. The applications size their templates with the same formulas:

| Template | Where | Today | Format 2 |
|---|---|---|---|
| `club_host` | `apps/club/app/club_host.c:14-24`: `CLUB_HOST_BYTES` and `CLUB_REPLAY_BYTES` each `+ RAWFILE_ORIGIN_WINDOW_BYTES` | 8,757,328 (the replay's, pinned at `club_host_test.c:158`, README 54-56) | **8,822,880** (+0.75%) |
| `demo_served_host` | `apps/demo/app/demo_served_host.c:12-23`, same change | 4,489,296 (replay; host 2,535,464) | **4,554,848** (no exact pin; `served_wiring_test.c:96, 110` check `<=`) |

Static memories sized by the formula grow too. Before writing anything, the build task lists them with
`git grep -n "evhost_memory_bytes\|evreplay_memory_bytes\|_WINDOWS \*\|KIT_MEMORY_BYTES"`. Known so far:

- `lib/rt/evreplay/tests/evreplay_run_test.c:81, 97` (`KIT_MEMORY_BYTES`, `2 × (group + 48) + 3 × window`);
- the `lib/drv/blobs`, `socket` and `https` test fixtures (`fixture_host.c`), which size by the function;
- `lib/sim/hostsim/tests/fixture_run.c:67` and `j1_run.c:79` (`sizeof room.memory`);
- `tools/bench/perf/src/perf_wide.c:16`.

`tools/convert/frame/src/convert_setup.c:51` sizes by the function at run time.

---

## 3. Crash points

Every write of a referencing record, and of its origin:

| # | Write | Origin is | A crash anywhere in it leaves |
|---|---|---|---|
| W1 | the host's group commit (`evhost_finish.c:72-82` → `rawfile_commit`: records `append_sync`, then COMMIT `append_sync`) | in an earlier group, committed and synced before this group was built: `evlink_peek` reads only below the synced end (`rawfile_cursor.c` `rawfile_next`), and `rawfile_commit` refuses a reference past it (1.5) | the group whole or cut whole (8.8). Cut references take nothing else with them; their origins are older and durable |
| W2 | a refused routed step's reference and refusal (`evstep_refuse.c:69-78`) | as W1 | as W1 (same group) |
| W3 | compaction (2.1) | — | memory only; nothing reaches the disk before W1 |
| W4 | the OPEN group, the start group | — | no references (`rt.started` and OPEN only) |
| W5 | the converter's delivery group (`convert_group.c:77-81`: `convert_commit` of the origins' group, then `write_deliveries` and its commit) | the group committed just before | a begun mark without an ended mark: `EVHOST_LINKS` (`EVLINK_IMPORT`), and the conversion runs again on a new file (8.8 row "a converter between its begun and ended marks") |
| W6 | the cut at open (`rawfile_cut.c`) | — | it removes only bytes after the last COMMIT. Every reference in a kept group points before its own group, never into the cut |
| W7 | the truncate after a failed commit | — | only the group that was not acknowledged |
| W8 | "damaged last COMMIT" (the known limit of 8.4) | — | the last group is cut although acknowledged. References *into* it can only stand in later groups, and there are none: a later group's COMMIT would make the damage `RAWFILE_CORRUPT`, not a cut |
| W9 | an operator putting a cut group back (8.4b) | — | the bytes return to the same offsets, and its references still point earlier |
| W10 | test kits that `replace` whole files (`kit_write_file`) | — | all or nothing |

So no crash leaves a reference to a lost origin. The origin's group is durable before the referencing group exists,
and a group is kept or cut whole. The design allows the **earlier group only**. The same group would be crash-safe as
well, since a group is atomic, but it breaks the cursors' rule and P711 must rule on it (1.5).

Tests:

- `rawfile`: `a_reference_is_never_committed_before_its_origin` (simfs `DIE` at every step of committing an origin
  group and then a referencing group; after each revive, reopen and resolve every visited reference: all OK);
  `a_reference_into_its_own_group_is_not_committed` (`RAWFILE_DAMAGED`).
- `evhost`: `evhost_crash_point_test` and `evhost_crash_die_test` extended so that after every crash point, recovery
  resolves every reference (it does, inside `visit`); `a_crash_between_origin_and_reference_groups_loses_only_the_reference_group`.
- `convert`: `convert_crash_test` at every step: never a reference without its origin, and the file is refused or
  converted again as today.

---

## 4. The frozen contracts it changes: text for the lead to rule on

### 4.1 `rawfile.h` (runtime.md 3.4): the diff

```c
enum {
    RAWFILE_VERSION = 2,
    RAWFILE_HEADER_BYTES = 64,
    RAWFILE_FRAME_BYTES = 16,
    RAWFILE_ORIGIN_BYTES = 16,
    RAWFILE_COMMIT_BYTES = 40,
    RAWFILE_EVENT_HEAD_AT = RAWFILE_FRAME_BYTES,
    RAWFILE_RECEIVED_HEAD_AT = RAWFILE_FRAME_BYTES + RAWFILE_ORIGIN_BYTES,
    RAWFILE_REFERENCE_BYTES = RAWFILE_RECEIVED_HEAD_AT + EV_HEAD_BYTES + 8,
    RAWFILE_ORIGIN_WINDOW_BYTES = RAWFILE_EVENT_HEAD_AT + EV_MAX_EVENT_BYTES,
    RAWFILE_MAX_RECORD_BYTES = RAWFILE_RECEIVED_HEAD_AT + EV_MAX_EVENT_BYTES,
    /* the rest unchanged */
};

typedef struct {
    uint16_t system;
    uint64_t seq;
    uint64_t offset;
    uint32_t crc;
} rawfile_origin;

typedef struct {
    rawfile_type type;
    uint16_t system;
    uint32_t size;
    uint32_t crc;
    uint64_t offset;
    uint64_t group;
    rawfile_origin origin;
    ev_head head;
    const unsigned char *payload;
    const unsigned char *body;
    uint32_t body_bytes;
    const unsigned char *bytes;
} rawfile_record;

rawfile_rc rawfile_resolve(const rawfile *file, rawfile_record *record, unsigned char *window, uint32_t window_cap);
```

(The comment marks the diff only. The header itself has no comments.)

Rows of the function table of 3.4, new or replaced:

| Function | Contract |
|---|---|
| `rawfile_commit` | (add after "verifies its CRC, always (decision 48)") ... and that every RECEIVED record's origin ends at or before the synced end, the group's start (the LINK rule, 8.2b); a record that fails either is `RAWFILE_DAMAGED`, nothing written, the file closed, the guard untouched |
| `rawfile_event_bytes` | `48 + round8(len)` for EVENT, 72 (`RAWFILE_REFERENCE_BYTES`) for RECEIVED, 0 for other types or `len > EV_MAX_PAYLOAD_BYTES` |
| `rawfile_put_event` | writes the frame, the head as given, and for EVENT zeroes payload and padding; with `event->origin` not NULL, a RECEIVED reference of 72 bytes: the origin's system, `seq` and offset, the head, `origin->crc` at 64 and zeros at 68. Returns the size, or 0 for a NULL pointer, a bad `len`, a RECEIVED whose origin offset is below 64 or not 8-aligned, or a size above `cap`. Does not seal |
| `rawfile_parse` | (RECEIVED) size 72, bytes 68 to 71 zero, `origin_offset` 8-aligned and at least 64; `record.origin.crc` from bytes 64 to 67; `record.payload` is NULL (8.2). For every type, `record.crc` is bytes 0 to 3 |
| `rawfile_resolve` | 1.4 above, word for word |
| `rawfile_record.crc` | the record's stored frame CRC; the writer of a reference copies an origin's `crc` into `rawfile_origin.crc` |

The README's sentence "Do not change it" becomes: "Changed once, by ruling BX1 (format 2, P710); do not change it
again without a ruling."

### 4.2 runtime.md 3.8 (`evstep`): new paragraph after the `evstep_run` contract

> **A routed input (`origin` not NULL) runs on a copy in the area.** The engine writes the input's running form at
> the end of the area: the 64-byte prefix of a RECEIVED record (frame, origin, head), then a copy of `payload`,
> zero-padded, `max(64 + round8(len), 72)` bytes, sealed over that size; handlers and folds get the copy. When the
> step ends without a refusal, the running form's seal is checked (a write into it refuses the step,
> `EV_REFUSED_SEAL_BROKEN`, naming no module), the input is rewritten as its 72-byte reference with `origin->crc`,
> the step's outputs move to follow it, and the freed bytes are zeroed; `result.bytes` is the stored size. A refused
> routed step is its reference and the refusal record. `payload` lies outside the area and is the origin's payload;
> `origin->crc` is the origin record's frame CRC. The room a routed input takes is its running form.

### 4.3 runtime.md 3.9 (`evlink`): replace in the `evlink_apply` row

Old: "in replay mode the model cursor's next routed record into T must have the origin's system, `seq` and offset,
the record's kind must be its mapped kind, its `len`, `time_us` and payload must equal the origin's, and the origin's
offset must lie before the record's group (`EVLINK_MISMATCH`)"

New: "in replay mode the model cursor's next routed record into T must have the origin's system, `seq` and offset,
the record's kind must be its mapped kind, its `len` and `time_us` must equal the origin's, its `origin.crc` must
equal the origin's `crc`, and the origin's offset must lie before the record's group (`EVLINK_MISMATCH`). A RECEIVED
record carries no payload (8.2); `evlink` never reads one."

### 4.4 runtime.md 8

**8.1.** Replace "| 8 | 4 | format version, 1 |" by "| 8 | 4 | format version, 2 |". Replace the last sentence,
"The format version stays 1: phase 1 has written no file yet.", by:

> The format version is 2 (ruling BX1, P710): a RECEIVED record is a reference to its origin in the same file (8.2).
> Version 2 is the only format. `rawfile_open` refuses any other version as a bad header (`RAWFILE_CORRUPT`), and no
> reader, C or Python, keeps a decoder of version 1, which was never deployed. A version 1 RECEIVED of 1 to 8 payload
> bytes has the same size as a reference, so the version is the only thing that tells the two apart.

**8.2.** The RECEIVED row of the record table:

> | RECEIVED | a reference to its origin, an EVENT of another system in an earlier group of this file: `origin_seq u64` at 16, `origin_offset u64` at 24, the head at 32 (`len` is the origin's payload length, `time_us` the origin's, decision 10; `cause` 0), `origin_crc u32` at 64 (the origin record's frame CRC: CRC-32C of its bytes `[4, size)`, which covers its head and payload), 4 zero bytes at 68; no payload | 72 |

In the validity paragraph, replace "for EVENT and RECEIVED the head's `reserved` is 0, `len` at most
`EV_MAX_PAYLOAD_BYTES`, `size` equals the formula and padding is zero; for RECEIVED the origin system is not 0 and not
its own system" by:

> for EVENT and RECEIVED the head's `reserved` is 0 and `len` at most `EV_MAX_PAYLOAD_BYTES`; for EVENT `size`
> equals the formula and padding is zero; for RECEIVED `size` is 72, bytes 68 to 71 are zero, the origin system is
> not 0 and not its own system, and `origin_offset` is 8-aligned and at least 64

**8.2b (new). Resolving a reference, and the LINK rule.**

> A RECEIVED record's payload is its origin's. A reader that needs it calls `rawfile_resolve` (3.4) with a window of
> `RAWFILE_ORIGIN_WINDOW_BYTES` (65,552) bytes: one read of `48 + round8(len)` bytes at `origin_offset`. The origin
> must end at or before the reference's own group, parse as one record of that size, be an EVENT of the named system,
> `seq`, `len` and `time_us`, and carry `origin_crc` as its frame CRC; anything else is damage (`RAWFILE_CORRUPT`;
> `EVHOST_CORRUPT`, `EVREPLAY_CORRUPT`, with the reference's offset). An origin always lies in an earlier committed
> group: cursors read committed bytes only, `rawfile_commit` refuses a reference whose origin does not end before
> the group, and `rawfile_resolve` refuses it too. Readers: `evhost` recovery, refold, outlet delivery and
> redelivery (one origin window each host, 3.10); `evreplay`'s walk and refold (one origin window, 3.11);
> `hostsim_records`; tools and tests with their own window. The live link step never resolves: its origin is the
> record the link cursor just read.

**8.8.** Add a row:

> | a group holding references | as for any group | as for any group: a reference and its group are kept or cut together; every origin lies in an earlier, durable group, so no crash leaves a reference to a lost origin |

**8.10.** Replace the two rows:

> | links between machines | a RECEIVED record references an origin in this file; a record copied from another host's file needs a record type of its own and a new format version. OPEN records carry catalog identities for the prefix check of architecture §6.2 |
> | splitting the file, archive | `origin_offset` (of every reference), link positions and route start offsets are byte offsets in this file; a split must keep every origin in the part of every reference to it, or rewrite the references. Nothing else depends on one file |

### 4.5 Changes outside the three listed contracts, which the lead also rules on

- **3.2, `evdecl.h` and its README.** `EV_RECORD_RECEIVED_OVERHEAD` keeps the value 64. Its README line becomes "a
  routed input takes 64 + round8(len) bytes of its step while it runs, at least 72, and is stored as a 72-byte
  reference". `evplan`'s routed input room becomes `max(64 + round8(len), 72)` (2.1). The header text is unchanged.
- **3.10, `evhost`.** In the memory paragraph, "one spare window for refolds and redelivery (`window_bytes` each)"
  becomes "...(`window_bytes` each), one origin window of 65,552 bytes for resolving references (recovery, refold,
  outlet delivery, redelivery)". `evhost.h` is unchanged: the window is placed from `config.memory` inside the
  module. `evhost_delivery.payload` of a RECEIVED outlet points into the origin window, valid during `deliver` only.
- **3.11, `evreplay`.** `evreplay_memory_bytes` is two group slots, a window per system, a spare window and the
  origin window (65,552). `evreplay.h` is unchanged.
- **10.1** (recovery), in the EVENT and RECEIVED row: "for RECEIVED, the record is resolved first (8.2b); its
  checks and its fold use the origin's payload". **10.2** (replay), before step 1: "Every RECEIVED is resolved first
  (8.2b); a reference that does not resolve is `EVREPLAY_CORRUPT`."
- **READMEs** of `lib/rt/rawfile` (format, cases), `lib/rt/evstep`, `lib/rt/evhost`, `lib/rt/evreplay`,
  `lib/rt/evlink`, `lib/sim/hostsim`, and `tools/convert/frame` (README 79-81: "the same payload" becomes "a
  reference with the origin's CRC").

---

## 5. Tests per package, mutation targets, fuzz models

### 5.1 `lib/rt/rawfile`

- `a_received_record_is_a_72_byte_reference`: every byte of the layout in 1.1 (`rawfile_layout_test`), for `len` 0,
  1, 8, 9 and 65,504.
- `the_header_says_version_2`; `a_version_1_header_is_refused_as_corrupt`: also a version 1 file whose RECEIVED has
  an 8-byte payload, the size of a reference.
- Parse: `a_reference_of_another_size_is_invalid`, `a_reference_with_a_nonzero_tail_is_invalid` (bytes 68 to 71),
  `a_reference_to_an_unaligned_or_header_origin_is_invalid`, `a_reference_to_its_own_system_is_invalid` (kept),
  `parse_gives_every_record_its_crc`.
- Resolve:
  - `a_reference_resolves_to_its_origin_payload`;
  - `a_reference_to_a_missing_origin_is_damage`: offsets inside, at and after its own group, and past the synced
    end;
  - `a_reference_to_a_short_origin_is_damage`: the record at the offset is of another size;
  - `a_reference_to_another_kind_of_record_is_damage`: a COMMIT, an OPEN, a RECEIVED, an offset in the middle of a
    record, and an EVENT of another system, `seq`, `len` or `time_us`;
  - `a_reference_whose_crc_differs_is_damage`;
  - `resolve_reads_exactly_the_origin`: one `read_at` of `48 + round8(len)` bytes, counted through a counting port;
  - `a_port_failure_while_resolving_is_io`;
  - `resolve_refuses_a_small_or_unaligned_window`;
  - `resolve_on_a_closed_file_is_closed`;
  - `resolve_inside_a_visit_reads_an_earlier_group`.
- Commit: `a_reference_into_its_own_group_is_not_committed` (`RAWFILE_DAMAGED`, `simfs_steps` unchanged).
- Crash: `a_reference_is_never_committed_before_its_origin` (3).
- Mutation targets in `rawfile_resolve`, each killed by a directed test:
  - the range check (`<=` against `<`, `group` against the synced end);
  - the type, system, `seq`, `len` and `time_us` checks;
  - the CRC compare;
  - the read size.
  In `rawfile_parse`: `size == 72`, the zero tail, the alignment of `origin_offset`.
- Fuzz:
  - `rawfile_parse_fuzz`: a parsed reference rebuilds byte for byte with `rawfile_put_event` and `rawfile_seal`.
  - `rawfile_open_fuzz`: generated files with references. After the open, the fuzz resolves every visited
    reference with its own CRC-32C model (`rawfile_side.c` already has one): OK exactly when the model's origin
    matches, otherwise `RAWFILE_CORRUPT`, never a crash.

### 5.2 `lib/rt/evstep`

- `a_routed_input_runs_on_a_copy_in_the_area`: handlers get a pointer inside the area at `start + 64`.
- `a_routed_step_is_stored_as_its_reference_and_outputs`: byte for byte, the freed bytes are zero, and
  `result.bytes` is the stored size.
- `a_write_into_the_input_copy_is_refused_as_a_broken_seal`: with and without `check_states`.
- `a_read_past_the_input_copy_sees_its_padding_then_the_outputs` (C8, the same live and in replay).
- `a_refused_routed_step_is_its_reference_and_the_refusal`.
- `a_routed_input_without_payload_moves_its_outputs_up_8_within_the_reservation`.
- `the_reservation_of_a_routed_kind_is_unchanged`.
- `the_reference_carries_the_origins_crc`.
- Unchanged: `a_change_of_any_bit_of_any_state_is_found`, every `evstep_call_guard_test` cheat, and
  `t_byte_past_the_budget_is_refused_naming_no_instance`.
- Mutation targets in compaction:
  - the move's source, destination and length;
  - the zeroing of the freed bytes;
  - the seal check of the running form;
  - the up-move when `len` is 0;
  - `max(…, 72)`.
- Fuzz: `evstep_input_fuzz` gains routed inputs. The stored step must equal the format 1 step with its payload
  removed: the same outputs, byte for byte, after the 72-byte reference.

### 5.3 `lib/rt/evplan`

- `a_routed_kind_without_payload_reserves_a_whole_reference`.
- `every_other_routed_bound_is_unchanged`: the existing pins of the venue, front, outside and money plan tests do
  not move.

### 5.4 `lib/rt/evlink`

- `the_model_compares_the_reference_crc_with_its_origin` (`EVLINK_MISMATCH`).
- `recovery_places_a_target_past_a_referenced_origin` (unchanged behaviour, references as input).
- Fuzz: `evlink_model_fuzz` and `evlink_open_fuzz` models write references.
- Mutation target: the CRC compare.

### 5.5 `lib/rt/evhost`

- `recovery_folds_a_reference_from_its_origin`.
- `a_reference_to_a_missing_origin_is_damage`: `EVHOST_CORRUPT`, `report.offset` is the reference's, the file
  unchanged, the lock released.
- `a_refold_after_a_refusal_resolves_every_reference` (review 4.5).
- `a_routed_refusal_outlet_is_delivered_resolved` (review 4.5): the payload equals the origin's.
- `a_redelivered_received_outlet_is_resolved`.
- `the_origin_window_is_in_the_memory_bytes`.
- The crash point tests of section 3.
- Fuzz: `fuzz_model` checks that every delivered RECEIVED payload equals its origin's, and that recovery at every
  crash point resolves every reference.
- Mutation targets:
  - `record.group = group->base` before a resolve in delivery;
  - the resolve calls in recovery, refold and redelivery;
  - the origin window's offset in the layout.

### 5.6 `lib/rt/evreplay`

- `a_file_of_references_replays_same`.
- `a_reference_whose_crc_differs_is_corrupt_at_its_offset`.
- `a_reference_pointed_at_another_routed_origin_is_link` (CRC recomputed, the model mismatches).
- `refold_in_replay_resolves_references`.
- `imported_references_fold_from_their_origins`.
- The `evreplay_flip_*` tests take their new expectations from the bytes of a reference: frame and CRC bytes give
  `CORRUPT`; origin fields give `CORRUPT` or `LINK`.
- Memory pin: `+65,552`.
- Fuzz: `evreplay_replay_fuzz`.
- Mutation target: resolving before `evreplay_check_stored`.

### 5.7 `lib/sim/hostsim`

- `hostsim_records_visits_received_records_resolved`.
- `a_dangling_reference_stops_the_walk_as_corrupt`.

### 5.8 `tools/convert/frame`

- `a_delivery_is_a_reference_to_its_origin_in_an_earlier_group`.
- `a_delivery_stages_72_bytes`.
- `convert_crash_test` at every step (section 3).
- Fuzz: `convert_fuzz`, whose model resolves every delivery.
- Changed expectations: the group pins.

### 5.9 Python (`tools/bench/phase3/tests/test_eventfile.py`, `tools/bench/perf/tests/test_attribute.py`)

- `test_a_version_1_file_is_refused`.
- `test_a_received_record_of_another_size_is_refused`.
- `test_a_reference_is_frame_origin_head_and_8_reference_bytes`.
- The fixtures write a real header with version 2. Today they write `bytes(64)`.

### 5.10 Applications and tools

- `the_template_memory_fits_a_replay`, with 8,822,880 (club).
- The demo's `served_wiring_test` checks unchanged.
- `phase3_replay_test` and `phase3_new_program_test` with `small.raw` at 88,088 bytes.
- `evhost_replay_test`'s two "before" tests per ruling 8.1.
- The demo exit damage cases (`exit_damage_cases.c:188`): a flipped and resealed reference CRC is now
  `EVREPLAY_CORRUPT` and `EVHOST_CORRUPT`. Today a flipped and resealed payload is `EVREPLAY_LINK`, and the host
  opens. Detection is stronger: the host refuses the file at once.

---

## 6. The build split

The format must switch atomically. The writer (`evstep`, the converter) and every parser change in the same merge,
or the tree breaks (BL8). So the work is split into additive tasks first, each one module where possible, then one
switch task, and the transitional code it removes is named in advance.

| Id | Paths | Content | Depends on | Beside the tick tasks? | Model |
|---|---|---|---|---|---|
| P710a | `lib/rt/rawfile/` | additive: `rawfile_origin.crc`, `rawfile_record.crc`, `RAWFILE_REFERENCE_BYTES`, `RAWFILE_ORIGIN_WINDOW_BYTES`, `rawfile_resolve`, the commit's LINK check. In format 1 the resolve compares the RECEIVED's own payload with the origin's (a transitional branch, removed by P710h). Tests of 5.1 except the layout and version tests | the lead's ruling on 8.2 | yes (no tick task touches `lib/rt/rawfile`) | Opus |
| P710b | `lib/rt/evplan/` | routed input room `max(64 + round8(len), 72)` | — | yes | Sonnet |
| P710c | `lib/rt/evhost/`, `lib/rt/evreplay/` memory only; `apps/club/app/`, `apps/demo/app/` templates and pins; every static memory of 2.3 | the origin window in both memory formulas, still unused. Mechanical: a formula and its pins must move together (BL8), so this is an H3 exception | P710a | **after P723 merges** (it edits `club_host_test.c`); not beside P730, P731 or P751 (apps), nor beside P725 (`hostsim` tests) | Sonnet |
| P710d | `lib/rt/evhost/` | recovery, refold, outlet delivery and redelivery resolve through the origin window (format 1: payload from the origin, checked). Tests 5.5, crash points | P710a, P710c | yes | Opus |
| P710e | `lib/rt/evreplay/` | the walk and refold resolve. Tests 5.6 | P710a, P710c | yes | Opus |
| P710f | `lib/rt/evstep/` | running form, compaction, the seal check at the step's end. In format 1 the stored form is the running form (a transitional branch, removed by P710h). Tests 5.2 | P710a, P710b | yes, but **not beside P709b** (V3b, the same guard files); before or after it | Opus |
| P710g | `lib/sim/hostsim/`; the test readers of 2.2 (`apps/demo/exit`, `apps/demo/root`, `lib/rt/evtest/tests`, `tools/convert/*/tests`, `lib/rt/evhost/tests`, `lib/rt/evreplay/tests`) | `hostsim_records` resolves; every test reader of a RECEIVED payload calls `rawfile_resolve` | P710a, P710c | not beside P725 (`hostsim`) or P751 | Sonnet |
| P710h | **the switch**: `lib/rt/rawfile/` (version 2, the reference form, the transitional branch gone), `lib/rt/evstep/` (branch gone), `lib/rt/evlink/` (CRC compare), `tools/convert/frame/` (references), test writers of 2.2, flip and damage expectations, `small.raw` and its pins, `wide_before.raw` per ruling 8.1 | the format switches in one merge; H3 cannot split it | P710a to P710g; ruling 8.1 | **no**: raw-fixture changes never run beside the tick tasks' (BL8: P732, P751), nor beside any task that regenerates `small.raw` under BF2 (any task changing `apps/club/app` or a system's subsystems). It runs in a window with none of them open, or the lead regenerates `small.raw` at the second merge | Opus |
| P710i | `tools/bench/phase3/eventfile.py`, `tools/bench/perf/attribute.py`, `tables.py` and their tests | version 2, the `reference` part; then the P bytes and P replay proof of section 7 | P710h | yes | Sonnet |

**Order:**

1. P710a and P710b, beside anything.
2. P710c, once P723 has merged.
3. P710d, P710e, P710f and P710g in parallel, with P710f not beside P709b, and P710g not beside P725.
4. P710h alone, with respect to raw fixtures.
5. P710i.

**Other tasks.**

- P728 (`tools/clockcheck`) is told the rule of 2.2. If it merges before P710h, P710h updates any RECEIVED payload
  read it makes; it is expected to make none.
- P711 (S1) and P706 (B3) are not affected. P711 would move the LINK rule in three places (1.5).

---

## 7. The saving, recomputed (P bytes)

### 7.1 Method

**Files.** Each file was written by P716's `parity_new` (`/data/simple-cache/P716/bin-after`, built on 2026-12-06,
`wave5` after P716 and P727), in format 1:

- each action's 1,000-call sample case of `cases.sample_cases(action, 0)`, with P714's seed (`work-after/seed/club.dlog`);
- P716's W1 file (`/data/simple-cache/P716/w1/w1.raw`);
- P714's idle hour (`work-after/perf/out/idle.raw` beyond `idle-base.raw`);
- `small.raw`.

**Rule.** Calls are attributed as `attribute.calls_of` does, and actions are read from `http.received`. The saving is
the sum of `size − 72` over a call's RECEIVED records. Total COMMIT bytes do not change (the same groups), so this is
the saving of the call's stored bytes. Each script run took under 2 minutes and under 1 GB.

### 7.2 Per call

| Call | Bytes now (with COMMIT share and close) | Saving | Share | Review (perf-review 4.3) | From |
|---|---|---|---|---|---|
| `people.update` | 2,212.0 | **−220.0** | 9.9% | −205 | `call.reply` 116, `call.request_1` 68, routed facts into Front 36 |
| `reservations.book` | 4,486.7 | **−968.0** | 21.6% | −993 | `call.reply` 816, `call.request_1` 152 |
| `people.list` | 32,449.6 (record bytes, 736 calls) | **−11,568.0** | 35.6% | −11,591 | `call.reply` 11,536, `call.request_1` 32 |
| `reservations.update` (W1) | 3,841.9 (record bytes) | −848.0 | 22% | — | |

The W1 file of 9,024 records shrinks by **−184,168 of 1,453,160 bytes (−12.7%)**.

The people.list sample stopped after 736 of 1,000 calls with both P714's and P716's `parity_new` ("the new host did
not come to rest"). The 48 MiB simulated disk is near the club's step mark at about 25 MB of file, so this is
probably space, not a defect. The figure is the mean of those 736 calls.

### 7.3 Per start and per idle day

- **Per start.** Front's 38 RECEIVED `declare.row` save **−38,936 bytes**, and 89 `endpoints.verdict` save −3,560.
  The review did not compute these. They are most of `small.raw`'s −33%.
- **Per idle day.** One simulated idle hour holds 3 RECEIVED records (Venue's `endpoints.verdict`, 40 bytes saved
  each), and ticks are never routed. So an idle day saves about −2.9 KB (computed: 120 × 24) of the 2.52 MB of BM3,
  about 0.1%. B2 does nothing for idle.

### 7.4 Memory and CPU

| Cost | Figure |
|---|---|
| Memory, second window | +65,552 bytes per host and per replay. Club template 8,757,328 → 8,822,880 (+0.75%); demo template 4,489,296 → 4,554,848 |
| CPU, live host | no more CRC passes than today, and one fewer over each routed payload at commit; plus one `memmove` of a routed step's outputs |
| CPU, recovery, refold, delivery and replay | one `read_at` and one CRC pass over the origin per resolved RECEIVED. That pass replaces the pass over the full copy that today's walk makes. Replay's model reads the origin as today |

The P replay figure is to be measured by P710i. No change to the guard's 77.7% is expected.

---

## 8. What does not hold, or holds only with a ruling (STOP points)

**8.1. STOP: `wide_before.raw` cannot be "regenerated by its tool" (BX1, BF2).**

The file (`lib/rt/evhost/tests/data/wide_before.raw`, 3,152 bytes, 14 groups, from P714) was written by the host as
it stood **before** P714. Its tests `a_file_written_before_replays_same` and `..._and_continued_replays_same`
(`evhost_replay_test.c:120-141`) exist to replay groups cut by the old reservation rule.

- No tool writes such a file any more.
- Regenerating it with today's host would make it a copy of `a_file_written_after`, and the test would lose its
  point.
- Format 2 keeps no decoder of format 1, so the file as it is cannot be read.

Its two RECEIVED records have 8-byte payloads, so each is 72 bytes in both formats. A mechanical rewrite therefore
changes only:

- the header's version and CRC;
- bytes 64 to 71 of those two records: the origin's frame CRC and 4 zero bytes;
- their frame CRCs.

No size, group or COMMIT changes, and `BEFORE_GROUPS` stays 14. The lead rules on one of these:

- **(a)** The rewrite is done once with a throwaway script, not committed (no decoder is kept), and the procedure is
  recorded in `lib/rt/evhost/README.md`. Correctness is proved by the replay test itself, which a wrong rewrite fails.
  *Recommended.*
- **(b)** The two tests and the file are deleted. Without format 1, no file written before P714 exists anywhere.
- **(c)** The rewriting script is committed under `tests/data/` as the file's tool. That keeps a format 1 decoder
  in the tree, against BX1.

**8.2. A refinement for the lead to confirm: the CRC.**

BX1 says "the payload's CRC". The design stores the origin record's frame CRC (1.1), which covers the payload and
also its head. It costs no CRC pass when written and one pass fewer when read, and the Python readers need no
CRC-32C. If the lead or the owner wants a CRC of the payload bytes only, the record layout is unchanged; only what
offset 64 covers changes, and the costs are those of 1.1.

**8.3. The review's first option for the engine would lower reliability.**

perf-review 4.1 offers to "run the input from an outside pointer and guard it (as `evstep_call` guards
`call->payload`)". That loses rule C8 (zeros past a record, the same live and in replay) and the detection of an
overrun past the payload (2.1). The design takes the other option, which BX1 also names: a copy inside the area.
BX1 holds.

**8.4. More frozen text changes than the brief lists.**

Besides `rawfile.h` and runtime.md 3.4, 3.9 and 8, the design changes the text of 3.2 (the meaning of
`EV_RECORD_RECEIVED_OVERHEAD`, not its value), 3.8, 3.10, 3.11, 10.1 and 10.2 (4.5). No other public header
changes: `evhost.h`, `evreplay.h`, `evstep.h` and `evdecl.h` keep their declarations.

**8.5. Behaviour that changes (stronger, but different).**

- A reference whose CRC was changed and resealed is refused by the host at open (`EVHOST_CORRUPT`). Today a resealed
  payload change opens and is found only by replay (`EVREPLAY_LINK`). The demo's exit damage cases change their
  expectations.
- A write into a routed input in a host without `check_states` now refuses the step, as a host with `check_states`
  does today. Before, it was found at the commit (`EVHOST_DAMAGED`, the host stops).

**8.6. What holds as written.**

- 72 bytes (16 + 16 + 32 + 4 + 4).
- A RECEIVED payload equals its origin's byte for byte (`evlink_model.c:31-38`; converter README 79-81).
- `origin_seq` and `origin_offset` already exist.
- The origin always lies in an earlier committed group, so a crash cannot leave a reference to a lost origin
  (section 3).
- Replay `SAME`.
- The saving: −220, −968 and −11,568 bytes against −205, −993 and −11,591.
- The review's 4.4 list of packages, plus `lib/rt/evplan` for the edge case of 2.1.

### What I could not check

- Whether any routed kind has an empty payload, which is the only case where `evplan`'s bounds move. P710b lists
  them.
- The P replay figure after the change. P710i measures it.
- Front's reservations, which S1 needs. They are not this task's.

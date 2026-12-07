# Wave 5: where the new code spends bytes and time (P701)

*2026-12-05 · task P701 · measured on `wave5` d3ae680 (eabb51f changes no figure here) · release builds, one core
each (`taskset`), best of five where timed, while other contributors built on the machine (load 13 to 50 for most runs, written
beside every timed figure in `<work>/load.txt` and `<work>/perf/perf-load.txt`; the load rose to 537 during W1
sweeps 4 and 5, whose results the best of five did not take)*

The owner, 2026-12-05: "we seem a bit too slow and disk heavy than we should. I think we can have the same reliability
for less resources". This file measures where the bytes and the time go, attributes every figure to its parts (each
table sums to its total), and proposes changes ranked by saving per unit of risk, each as a follow-up task. Nothing
in the product changed in this task.

## 0. How every figure is reproduced

Binaries: release builds of `//tools/bench/perf:perf_bench`, `//tools/parity/new:parity_new`,
`//tools/parity/old:parity_old`, `//tools/bench/phase3:phase3_new` and `:phase3_old`, copied to `<bin>`;
`<work>` = `/data/simple-cache/P701/work`; the seed is `parity_old seed <work>/seed`.

| Figures | Command |
|---|---|
| R: the phase 3 bench again (section 1) | `python3 -I -B tools/bench/phase3/bench.py --work <work> --core 11 --parity-old <bin>/parity_old --parity-new <bin>/parity_new --phase3-old <bin>/phase3_old --phase3-new <bin>/phase3_new --report <work>/phase3-measure.md` (W1 steps; W2 ran beside it in `<work>2` on core 13 with `--only plan --only w2_sim`, its `speed.w2_sim` copied into `<work>/measures.json`, then `--only report`) |
| P: bytes by part, role and kind; idle ticks; drives without rest; replay timing and profile; digest speed; instruction counts | `python3 -I -B tools/bench/perf/perf.py --work <work> --core 15 --bin <bin>` (steps `entries bytes drive idle replay digest callgrind`; measures in `<work>/perf/perf.json`) |
| the tables of sections 2 to 5 | `python3 -I -B tools/bench/perf/tables.py <work>/perf/perf.json` |
| state sizes, fixed parts, folds and handlers per kind | `perf_bench entries` |
| one drive by hand | `perf_bench drive <case> <directory holding events.raw> [<calls together 1-4> [<group MiB 2-16>]]`, `perf_bench sim <case> <events.raw or -> ...` |

`perf_bench drive` (new in `tools/bench/perf`) runs the club application in `hostsim` on a real directory exactly as
`parity_new run` does, but it does not rest after a call: it posts the call (or up to four at once) and turns the
host until the answer is closed, so no stored tick of a rest is counted. It counts every `fsync` and `write` the
real-file port makes (a counting copy of `posix_fs`'s system table). `attribute.py` splits every stored byte of a
call into frame (16), RECEIVED origin (16), event head (32), fixed part, tail, padding and its share of the group's
COMMIT (40); a call runs from its `http.received` through every step its records caused in another system, plus
its `http.closed` (which phase 3's M3 left out: 104 bytes a call, the only difference to M3's figures).

## 1. The headline figures, measured again

| Figure | Old server | Phase 3 (T609a) | Now (P701) | Source |
|---|---|---|---|---|
| bytes per `people.update` (with its `http.closed`) | 208 | 2,050 (without) | 2,154 | P bytes |
| bytes per `reservations.book` | 312 | 4,394 | 4,497 | P bytes |
| bytes per `people.list` (a read) | 0 | 32,566 | 32,670 | P bytes |
| stored records per W1 call | 2.0 | 18.8 (rest ticks included) | 12.5 without rest ticks (R: 18.8 with) | P drive file (`attribute.records`), R |
| syncs per W1 call | about 1 (computed: `dlog` writes a call's records with one `append_sync`; 331 calls a second at 2.6 ms a sync) | not measured | **8.50** | P drive |
| W1 calls a second, real file, without rest | 331 (R; 347 in T609a) | not measured | **45.2** | P drive |
| W1 calls a second, real file, with the runner's rest | 331 | 22 | 25 | R |
| W1 calls a second, simulated, without rest | — | — | 4,544 | P drive |
| W1 calls a second, simulated, with rest | 6,764 | 2,506 | 2,501 | R |
| W2 reads a second, simulated | 5,921 | 1,572 | 1,552 | R |
| verifying replay, records a second | 70,596 (`hub_replay`, which re-runs nothing) | 117 | 118 (R: 116) | P replay, R |
| `fold_only` replay, records a second | — | 103,465 | 101,966 | P replay |
| idle bytes a day, phase 3 (3 tick bindings) | 0 | 18,024,384 (751,016 an hour) | 18,024,384 | P idle |
| idle bytes a day, whole application (15 bindings) | 0 | 90,121,920 (scaled) | 76,032,000 (computed: one group a second, section 4) | P idle |

Reading: the real-file rate is set by syncs, not by computing. A W1 call costs 8.50 syncs of 2.60 ms each (5.525 s
for 2,126 syncs, of which 0.055 s is the simulated rate's CPU time): 22.1 ms a call, 45 calls a second. Without the
rest the new server is 7.3 times slower than the old one on a real file (331 against 45), not 13 (331 against 25).

## 2. Bytes of a call

### 2.1 By part (P bytes; sums to the bytes of a call)

| Action | Calls | Bytes a call | Records | Groups | frame | origin | head | fixed | tail | padding | commit |
|---|---|---|---|---|---|---|---|---|---|---|---|
| people.add | 125 | 1,856 | 12.4 | 4.0 | 198 | 32 | 396 | 366 | 668 | 38 | 157 |
| people.update | 1,000 | 2,154 | 13.3 | 4.5 | 213 | 40 | 426 | 389 | 874 | 35 | 176 |
| people.remove | 100 | 2,060 | 14.4 | 5.0 | 230 | 48 | 460 | 382 | 712 | 32 | 196 |
| people.list | 1,000 | 32,670 | 10.3 | 4.0 | 165 | 32 | 330 | 317 | 31,624 | 45 | 156 |
| reservations.book | 48 | 4,497 | 12.4 | 4.0 | 199 | 32 | 397 | 535 | 3,134 | 43 | 157 |
| reservations.update | 250 | 4,063 | 12.3 | 4.0 | 197 | 32 | 394 | 525 | 2,732 | 25 | 157 |
| reservations.cancel | 250 | 4,159 | 12.3 | 4.0 | 197 | 32 | 394 | 509 | 2,828 | 40 | 157 |
| reservations.reinstate | 125 | 4,262 | 12.3 | 4.0 | 197 | 32 | 394 | 501 | 2,937 | 44 | 157 |
| reservations.get | 1,000 | 3,278 | 10.3 | 4.0 | 165 | 32 | 330 | 373 | 2,176 | 45 | 157 |
| reservations.list | 1,000 | 29,022 | 10.3 | 4.0 | 165 | 32 | 330 | 373 | 27,927 | 38 | 157 |

Framing (frame, origin, head, padding, COMMIT) is 890 bytes of a `people.update` (41%) and about 820 of every call:
48 to 64 bytes for each of 10 to 14 records, and 40 for each of 4 to 5 groups.

### 2.2 By role (P bytes; `tables.py` `role_of`; sums to the bytes of a call)

- **request**: the request as received and every copy of it: Front's `http.received` and `call.request_1`, Venue's
  RECEIVED `call.request_1`, `call.asked` and the typed request (`people.update`, `reservations.book`, ...).
- **reply**: Venue's `call.reply`, Front's RECEIVED `call.reply`, Front's `http.send` (the body again, as HTTP).
- **answer**: the subsystem's `*.answered`, which the view turns into the reply.
- **facts**: what folds keep: `people.named`, `reservations.requested`, `caller.known` and its RECEIVED copy, ...
- **connection**: `mcpserve.pending`, `io.line` (the access line), `http.closed`.

| Action | Bytes | request | reply | answer | facts | connection | Front | Venue |
|---|---|---|---|---|---|---|---|---|
| people.add | 1,856 | 744 | 665 | 102 | 77 | 268 | 1,186 | 670 |
| people.update | 2,154 | 843 | 745 | 101 | 198 | 267 | 1,346 | 808 |
| people.remove | 2,060 | 699 | 754 | 102 | 231 | 275 | 1,340 | 720 |
| people.list | 32,670 | 562 | 31,743 | 96 | 0 | 268 | 20,750 | 11,920 |
| reservations.book | 4,497 | 1,209 | 2,708 | 156 | 146 | 279 | 2,717 | 1,781 |
| reservations.update | 4,063 | 960 | 2,549 | 156 | 131 | 266 | 2,495 | 1,568 |
| reservations.cancel | 4,159 | 984 | 2,613 | 156 | 140 | 266 | 2,551 | 1,608 |
| reservations.reinstate | 4,262 | 902 | 2,807 | 156 | 131 | 267 | 2,638 | 1,624 |
| reservations.get | 3,278 | 799 | 2,055 | 158 | 0 | 267 | 2,158 | 1,120 |
| reservations.list | 29,022 | 765 | 27,838 | 153 | 0 | 267 | 18,270 | 10,752 |

What a fold or an audit needs is the facts and one copy each of request and reply. The facts are 2% to 9% of a
write; the request is stored five times (as bytes received, as Front's routed record, as Venue's RECEIVED copy, as
`call.asked`, as the typed request), the reply three times.

### 2.3 Records of three calls (P bytes, mean bytes a call, COMMIT share included)

| Record | `people.update` | `reservations.book` | `people.list` | Folds of the kind | Role |
|---|---|---|---|---|---|
| front `http.send` | 361 | 908 | 8,481 | 1 | reply |
| front RECEIVED `call.reply` | 202 | 908 | 11,631 | 1 handler | reply |
| venue `call.reply` | 181 | 892 | 11,631 | 0 | reply |
| front `http.received` | 311 | 403 | 275 | 2 | request |
| venue RECEIVED `call.request_1` | 147 | 229 | 104 | 1 handler | request |
| front `call.request_1` | 132 | 218 | 95 | 1 | request |
| venue `call.asked` | 131 | 213 | 88 | 0 (1 handler) | request |
| venue typed request | 122 | 146 | — | 0 (1 handler) | request |
| front `mcpserve.pending` | 111 | 109 | 112 | 1 | connection |
| front `http.closed` | 104 | 104 | 104 | 1 | connection |
| venue `*.answered` | 101 | 156 | 96 | 0 (1 handler) | answer |
| front RECEIVED `caller.known` | 72 | — | — | | facts |
| front `io.line` | 53 | 66 | 53 | 0 | connection |
| venue `caller.known` | 46 | — | — | | facts |
| venue `people.email_set`, `people.named`, `reservations.requested` | 80 | 146 | — | 1 | facts |
| **sum** | **2,154** | **4,497** | **32,670** | | |

(`entries` prints for each kind its fixed bytes, tail maximum, folds and handlers; "1 handler" means a module
reacts to it and no fold keeps it.)

## 3. Syncs and the real-file rate

### 3.1 Groups of one call (P drive file; `people.update`, sequential calls)

| Group | System | Records | Why a group of its own |
|---|---|---|---|
| 1 | Front | `http.received`, `call.request_1`, `mcpserve.pending`, `io.line` | the driver input |
| 2 | Venue | RECEIVED `call.request_1`, `call.asked`, `people.update`, `people.named`, `people.answered`, `call.reply` | a routed record is delivered only after its origin's group is committed (replay's LINK rule: origin not in its own group) |
| 3 | Front | RECEIVED `call.reply`, `http.send` | as 2 |
| 4 | Front | `http.closed` | a driver input that comes after the send's outlet, which is delivered after the COMMIT of group 3 |
| (5) | Front | RECEIVED `caller.known` | half the W1 `people.update` calls change an email; Venue tells Front's caller directory |

Two syncs per group (ruling C1): 4.25 groups, **8.50 syncs a W1 call**; at 2.60 ms a sync that is 22.1 ms of a
22.1 ms call. The old server syncs about once.

### 3.2 Drives (P drive; W1, 250 calls; best of five, base case subtracted)

| Drive | Calls a second, real file | Syncs a call | Bytes written a call | Calls a second, simulated | Host turns |
|---|---|---|---|---|---|
| one call at a time, group 2 MiB (today) | 45.2 | 8.50 | 3,067 | 4,544 | 500 |
| four calls posted together, group 2 MiB | 45.0 | 8.49 | 3,067 | 4,879 | 127 |
| four calls together, group 16 MiB (a copy of `club_host` with `group_bytes` 16 MiB) | 46.3 | 8.49 | 3,067 | 5,387 | 127 |

Why concurrency does not help today: (a) a group closes when the next ready system's `step_bytes` does not fit what
is left, and Front's `step_bytes` (2 MiB) is the whole 2 MiB group, so a group holds one Front step; (b) with a
16 MiB group Front and Venue steps do share groups (seen in the file), but the socket driver hands the host one
request per loop turn and a routed record waits for its origin's COMMIT, so a group still holds about one step of
each call; (c) `http.closed` always arrives after a COMMIT. The CPU is not the limit: 4,544 calls a second
simulated against 45 on a real file.

## 4. Idle ticks (P idle; one simulated hour after the seed, phase 3's 3 bindings)

| System | Tick records an hour | Groups | Bytes an hour | frame | head | fixed | commit | Bytes a day |
|---|---|---|---|---|---|---|---|---|
| Front (`mcp`) | 3,600 | 3,600 | 249,591 | 57,600 | 115,200 | 28,800 | 47,991 | 5,990,186 |
| Venue (`people`, `reservations`) | 7,200 | 3,601 | 499,164 | 115,200 | 230,400 | 57,600 | 95,964 | 11,979,924 |
| all (also 2,261 bytes of the case's end) | 10,800 | 3,601 | 751,016 | | | | | 18,024,384 |

A tick record is 56 bytes for an 8-byte payload (`missed`); the 3 ticks of a second share one group (40 bytes). The
whole application's 15 bindings, one group a second: 15 × 56 + 40 = 880 bytes a second, **76.0 MB a day**
(phase 3 scaled the COMMIT with the bindings and wrote 90.1 MB). Ticks are not free to drop: `clock.tick` has folds
in Venue (1 per scope) and Front (6), so each tick changes state. Connector polls (about 57 MB a day predicted, M3b)
are not measurable before Outside exists.

## 5. Verifying replay

### 5.1 Speed (P replay; the W1 file of phase 3's `files` step, 7,267 records)

| Pass | Records | Seconds | Records a second |
|---|---|---|---|
| verify (`evreplay_run`) | 7,267 | 61.55 | 118 |
| `fold_only` | 7,267 | 0.0713 | 101,966 |

### 5.2 Where the time goes

Cycles (`perf record -F 2000`, W1 file, verify): `rawfile_crc32c` 98.27%, `evstep_area_clear` 0.50%,
`evstep_guard_after` 0.43%, `evstep_check_rest` 0.29%, `memset` 0.25%, nothing else above 0.1%. Instructions
(`callgrind` on `tools/bench/phase3/tests/data/small.raw`, 178 records; P callgrind):

| Where (exclusive; sums to the total) | Instructions | Share |
|---|---|---|
| `rawfile_crc32c` over states, step regions and the plan | 8,124,420,554 | 94.49% |
| scans of the 2 MiB step area (`evstep_area_clear`, `evstep_check_rest`, `evstep_guard_after` itself) | 422,177,434 | 4.91% |
| everything else: reading the file, re-running handlers and folds, linking, comparing records | 51,595,962 | 0.60% |
| total | 8,598,193,950 | 100% |

| Who asks for the digests (inclusive) | Instructions | Share |
|---|---|---|
| guards around each fold (`evstep_guard_fold_before`, `_after`) | 4,890,431,410 | 56.88% |
| guards around each handler call (`evstep_guard_before`, `_after`) | 3,340,458,103 | 38.85% |
| the plan digest (`evstep_plan_digest`) | 133,293,854 | 1.55% |

The guard of ruling AW4 digests **every state of every system** (1,474,072 bytes: Venue 614,768, Front 859,304;
`entries`) with a bytewise table CRC-32C before and after every handler call and every fold: about six digests a
record. `rawfile_crc32c` runs at 652 MB a second (2.26 ms for the states); a 64-bit word digest in standard C
(`perf_digest_words`, xor then multiply by an odd constant per 8 bytes, so any change of one word always changes
the result) at 10.3 GB a second (0.143 ms), 15.8 times faster (P digest).

### 5.3 The state guard after P752

P716 left one pass over every state after every guarded call and fold, and that pass cannot go without changing an
outcome: a write that a later call undoes is visible only between them (`lib/rt/evstep` README, "Lifted terms and zero
pages", which also judges a group digest, kept per-instance digests and `mprotect`). P752 makes the pass cheap where
the states are zero: the guard sums `f(w + k_i) - f(k_i)`, so a zero word adds 0, and zero pages (`memcmp` with a
constant zero page), zero 32-byte blocks and zero words are skipped; every comparison is between sums over the same
positions, so each lifted comparison answers exactly as the old one (an identity, not a probability).

| Run (release, `taskset -c 11`, load 4 to 6) | Before | After | Faster |
|---|---|---|---|
| W1 verify replay, 9,024 records | 10.75 to 10.82 s | 2.84 to 2.90 s | 3.8 times |
| 60 steps on a synthetic 21 MB plan (`evstep_bulk_steps_test`) | 8.8 ms a step | 1.6 ms a step | 5.5 times |
| demo replays (`crash_points_1`, `crash_points_2`) | 0.187, 0.259 s | 0.125, 0.170 s | 1.5 times |
| `new_program_test` alone | 0.99 to 1.04 s | 1.00 to 1.03 s | none: its wall time is syncs |

Cost: a non-zero word now costs two terms, so a state with every page non-zero would be about twice as slow per pass
as before; W1's states are 90.6% zero 64-byte blocks. The club with Money (T650c) was not merged at aae6b143.

P752b (d) (`lib/rt/evstep` README, "The plan digest from sums"): the plan digest before a call is the last full digest
moved by the engine's view writes instead of a new pass; the digest after every call stays full, so every outcome is
the same. W1, `taskset -c 11`, three interleaved runs, medians: 2.898 s before, 2.842 s after.

P752b page cache (ruling CF; README "Page copies of the state pass"): an optional buffer of the engine config, given by
`evreplay` (256 pages, 1,056,768 bytes) and the test kits, not by the live host. A non-zero 4,096-byte page of a state
that equals, by `memcmp`, the copy kept from the last pass reuses that pass's sum; any difference recomputes it, and
a page past a full buffer is summed as before. Every value the guard compares is the one it compared before; the one
gap (a state page that comes to equal a copy written by a stray write) is the class of a stray write into the
guard's stored digest. W1, same runs: 1.835 s with (d) and the cache, under the 2.16 s goal.

## 6. Proposal, ranked by saving per unit of risk

Guarantees (owner): every event stored, reads included; host time stamps; one plain raw file without secrets; a
group durable once its COMMIT is (two syncs, C1), torn tail told from damage; state only from folds of stored
records, full replay reproduces and verifies; catalogs locked by hash; BF2. Each option says which one it comes
near and why it holds. Savings marked "computed" follow from sections 2 to 5; "measured" were run.

| Rank | Option | Saving | Guarantee near it, and why it holds | Risk |
|---|---|---|---|---|
| 1 | **V1. Word digest for the replay guard** instead of the bytewise CRC-32C of every state | verify replay 9 to 13 times faster (computed: 94.5% to 98.3% of the time is CRC, the word digest is 15.8 times faster, measured): 118 → about 1,000 to 1,500 records a second | full replay verifies: the guard still reads every state byte before and after every call and fold; the word digest keeps 64 bits (CRC-32C 32) and always finds a change inside one 8-byte word (`perf_digest_test`, every bit), as CRC-32C always finds a burst of up to 32 bits; a change across words is missed only by a collision, which P702 measures with a fuzz of random multi-word changes against both | low: a private function of `evstep`; no file, catalog or event changes |
| 2 | **B4. `http.closed` rides in the next group**: the host does not close a group for a lone close; the close waits in Front's inbox for the next group written anyway (the next request, the next second's ticks) | −2 syncs and −40 bytes a call (computed): 8.50 → 6.50 syncs, 45 → about 58 calls a second, real file | every event stored: the close is stored, at most one second later; a crash before that loses a close of a connection the crash closes anyway (recovery treats every open connection as closed) | low-medium: the group cut of `lib/rt/evhost` (an input kind marked "may wait"), `lib/drv/socket` |
| 3 | **T2. Ticks only while a module waits on time, plus a heartbeat**: a system asks for its next second (a deadline, a poll period) and gets a tick then and at most once a minute otherwise; the tick carries the seconds passed (`missed` exists) | idle 76.0 MB a day → about 1.3 MB (computed: 15 × 56 + 40 bytes a minute) for the whole application; phase 3: 18.0 MB → 0.3 MB | host stamps time; replay reproduces: the ticks stored are the ticks the steps saw; every tick fold and handler (Front 6 and 5, each Venue scope 1 and 2; `entries`) still sees its deadline second | medium: overturns lead ruling G10/AH3; every tick fold must accept gaps (they take `missed` today); clock binding in `lib/drv/root`, `lib/mod/clock` |
| 3a | **T1. One tick record per system and second** (if G10 stands): the clock binding stores one `clock.tick` per system that the host delivers to every bound scope, as a RECEIVED copy is delivered today | whole application 15 → 4 records a second: 76.0 → 22.8 MB a day (computed: 4 × 56 + 40 bytes a second); phase 3: 208 → 152 bytes a second | host stamps time, every event stored: one stored tick is what every scope folds, replay delivers it the same way | low-medium: `lib/drv/root` clock binding, evplan delivery of one input to several scopes |
| 4 | **B1. Store a reply once in Front**: `http.send` names the RECEIVED `call.reply` it renders (its `seq`) instead of carrying the body; the host hands the driver the body from the same committed group | −289 bytes `people.update`, −836 `reservations.book`, −8,409 `people.list` (computed from 2.3, keeping a 72-byte record) | every event stored: the body is stored once in Front (and once in Venue); the driver still acts only on committed records | medium: `lib/mod/mcpserve` (send), the host outlet, `lib/drv/socket`; the lake reader resolves the reference |
| 5 | **B3. No `call.asked`**: the routed request enters the subsystem's scope under its own kind; the subsystem's ask module reads it directly | −131 / −213 / −88 bytes and one record a call (computed) | state from folds: `call.asked` has no fold (0) | medium: `lib/mod/call` unwrap, evplan scope routing, every subsystem's ask glue |
| 6 | **B5. `mcpserve.pending` folded from Front's `call.request_1`**, written in the same step and already folded once | about −100 bytes and one record a call (computed) | state from folds: the same fact folded from another stored record | low-medium: `lib/mod/mcpserve` fold and catalog (a new entry; old stays) |
| 7 | **V2. One guard per step, not per call and per fold**, digesting before the step and after it, excluding only the regions the step's folds own; on a refused comparison re-run the step with today's per-call guard to name the module | digests a record about 6 → 2 (computed): with V1, verify about 2.5 times faster again | full replay verifies: any byte changed outside an owned region during the step is still found; only the naming of the guilty call moves to the re-run | low-medium: `lib/rt/evstep` guard |
| 8 | **V3. Guard the stepping system's states only**, plus one full digest per group | a Venue step digests 615 KB instead of 1,474 KB, a Front step 859 KB (−42% to −58% of digest bytes, computed) | a stray write into another system's state is still caught at the group's end, one group later | low-medium: `lib/rt/evstep`, `lib/rt/evreplay` |
| 9 | **V4. Clear and check only the used part of the step area** (plus a guard word after it) instead of 2 MiB per step | 4.9% now; after V1–V3 about half of what is left (computed) | none: the check of untouched area moves to a canary | low: `lib/rt/evstep` |
| 10 | **B2. RECEIVED by reference inside one host**: a RECEIVED record stores origin `(system, seq, offset)` and the payload's CRC, not the payload, when the origin is in the same file | −205 / −993 / −11,591 bytes a call (computed: RECEIVED `call.request_1`, `call.reply` down to 72 bytes) | raw log one plain file: the payload is in it once; replay's LINK check compares the referenced payload; a RECEIVED from another host (links, later) keeps the full form | medium-high: a new record type in `lib/rt/rawfile` (format version 2), `evlink`, `evreplay`, `evhost` recovery, `tools/lake`, `tools/convert`; every committed `.raw` fixture regenerated |
| 11 | **S1. Deliver a routed record inside the group that wrote it**: the host runs Front → Venue → Front of one call in one group and commits once | syncs a call 8.50 → about 2 with B4, real file about 190 calls a second (computed: 2 × 2.6 ms) | a group durable once its COMMIT is: all steps of the call commit together, a torn group is cut whole; no reply leaves before the COMMIT | high: overturns the LINK rule "origin not in its own group" in `evlink`/`evreplay`; cursors must read the group area; crash points of `evhost` |
| 12 | **S2. Group commit under load**: a group budget from `evplan`'s static bound (Front 1,185,992) instead of `step_bytes` 2 MiB, and the driver loop moving every ready request into the inboxes before the host runs | with k calls in flight, 2 syncs per group shared by k (computed; today measured 8.49 with 4 together, section 3.2) | durability: unchanged per group | medium: `apps/club/app` budgets, `lib/drv/loop`, `lib/drv/socket` |
| 13 | **B6. A compact head on disk**: per group one stamp of `time_us`, `seq` implied (replay already demands "next"), `cause` as a back-distance, `len` from size and a pad count | about 24 of 48 framing bytes per record: −240 to −320 bytes a write (computed, 10 to 13 records) | none of the owner's: the in-memory `ev_head` stays 32 bytes; only the file encoding changes | high: `lib/rt/rawfile` format version 2, every reader, CRC per record, every crash test |

Not proposed: dropping replies or reads from the log (owner: every event stored); one sync per group (C1); verifying
every Nth step (a full replay must verify); dropping `io.line` (watchers read it); an incremental digest over the
regions a step wrote (a write outside its regions is what the guard is for, so it cannot trust them; V3 is the safe
part of it).

### 6.1 What the ranked options give together (computed from sections 2 to 5)

| Figure | Old | Now | After 1–6 | After 1–13 |
|---|---|---|---|---|
| bytes per `people.update` | 208 | 2,154 | about 1,580 | about 1,000 |
| bytes per `reservations.book` | 312 | 4,497 | about 3,300 | about 1,960 |
| bytes per `people.list` | 0 | 32,670 | about 24,000 | about 12,140 |
| syncs per writing call | about 1 | 8.50 | 6.50 | about 2 (sequential), 2/k under load |
| calls a second, real file, sequential | 331 | 45 | about 58 | about 190 |
| verify replay, records a second | — | 118 | about 9 times today | about 25 to 50 times today (V1–V4) |
| idle bytes a day, whole application | 0 | 76,000,000 | about 1,300,000 | about 1,300,000 |

## 7. Targets the owner can hold the design to

| Figure | Old | Now | Target | Reached by |
|---|---|---|---|---|
| bytes per small write (`people.update`) | 208 | 2,154 | at most 1,200 (6 × old) | B1–B6 and B2 |
| bytes per large write (`reservations.book`) | 312 | 4,497 | at most 2,200 | as above |
| bytes per read (`people.list`, a 11.6 KB reply) | 0 | 32,670 | at most the reply plus 1,000 (12,700) | B1, B2 |
| bytes per idle day, whole application, polls excluded | 0 | 76 MB | at most 2 MB | T2 |
| syncs per writing call, sequential | about 1 | 8.5 | at most 2 | B4, S1 |
| calls a second, real file, sequential (W1) | 331 | 45 | at least 150 | B4, S1 |
| verifying replay, records a second | 70,596 (old replay, which re-runs nothing; R) | 118 | at least 3,000 (25 times today) | V1–V4 |

## 8. Follow-up tasks

Paths name every module a row touches; under H3 a row of several modules becomes one task per module, in the order
listed. Each proves its saving with the P command of section 0 and keeps every existing test.

| Id | Paths | Depends on | Proof | Model |
|---|---|---|---|---|
| P702 | `lib/rt/evstep/` (`evstep_states.c`, `evstep_guard.c`: the word digest of V1) | — | `a_change_of_any_bit_of_any_state_is_found` (every bit of a small plan's states, handler and fold guards); every `evstep_call_guard_test` cheat still refused; `evreplay` and `evhost` suites unchanged; phase 3 W1 file replays `SAME`; P replay figure | Opus |
| P703 | `lib/rt/evhost/` (B4: an input that may wait for the next group), then `lib/drv/socket/` | — | `a_close_waits_for_the_next_group`; `a_waiting_close_is_written_within_a_second`; `a_crash_before_the_close_is_written_recovers_the_connection_as_closed`; crash points on `simfs`; replay `SAME`; parity cases unchanged; P drive: 6.5 syncs a call | Opus |
| P704 | `lib/mod/clock/`, `lib/drv/root/` (T2, or T1 if G10 stands), then one row per system for its tick folds | owner ruling on G10/AH3 | `no_tick_while_nothing_waits` beyond the heartbeat; `a_deadline_gets_its_second`; `missed_counts_the_gap`; every tick fold and handler case at its deadline; a replay of an idle day `SAME`; P idle | Opus |
| P705 | WITHDRAWN (ruling BV1; the saving goes to P710) `lib/mod/mcpserve/` (B1; the outlet hand-over in `lib/rt/evhost/`) | P703 | `the_body_is_sent_from_the_received_reply`; `a_send_naming_a_missing_reply_is_refused`; crash points between the two groups; lake output unchanged after resolving; P bytes | Opus |
| P706 | `lib/mod/call/` and the ask glue of each subsystem (B3) | — | `the_request_reaches_the_subsystem_once`; every subsystem's ask tests; parity cases; P bytes | Sonnet |
| P707 | WITHDRAWN (ruling BV3) `lib/mod/mcpserve/` (B5, a new catalog entry, lock regenerated) | — (ruling BV2) | `pending_follows_from_the_request`; lock grows only; P bytes | Sonnet |
| P708 | WITHDRAWN (ruling BV4) `lib/rt/evstep/` (V2, V4) | P702 | `a_stray_write_in_a_step_is_found_by_the_step_guard`; `the_re_run_names_the_module`; `only_the_used_area_is_cleared`; P replay | Opus |
| P709 | `lib/rt/evstep/`, `lib/rt/evreplay/` (V3) | P708 | `a_write_into_another_system_is_found_at_the_group_end`; P replay | Opus |
| P710 | `lib/rt/rawfile/`, `lib/rt/evlink/`, `lib/rt/evreplay/`, `lib/rt/evhost/` (B2, format 2) | owner ruling | crash points at every write of a referencing record; `a_reference_to_a_missing_origin_is_damage`; version 1 files still open; every `.raw` fixture rewritten by its tool; P bytes | Opus |
| P711 | `lib/rt/evhost/`, `lib/rt/evlink/`, `lib/rt/evreplay/` (S1) | P710 or alone | `a_call_commits_in_one_group`; `a_torn_group_loses_the_whole_call`; replay `SAME` on a file written both ways; P drive | Opus |
| P712 | `apps/club/app/` budgets, `lib/drv/loop/`, `lib/drv/socket/` (S2) | P703 | `ready_requests_share_a_group`; marks recomputed (`club_wiring_test`); P drive with 4 together | Opus |
| P713 | `lib/rt/rawfile/` (B6) | P710 | as P710 | Opus |
| P752 | `lib/rt/evstep/` (the guard sums lifted terms `f(w + k) - f(k)`: a zero page, block or word adds 0 and is skipped; tests in `lib/rt/evhost/` too) | P716 | `a_lifted_sum_is_the_word_sum_less_that_of_zeros`; `a_write_undone_by_a_later_call_is_refused_at_the_first`; stray writes into another system, another instance, past the owned bytes, in the first and last step of a group, each refused as before (the new tests pass on the old engine too); differential fuzz `evstep_lift_fuzz` against the old guard; W1 3.8 times, 21 MB plan 5.5 times (section 5.3) | Opus |
| P753 | `apps/club/app/`, `apps/demo/app/` (group size 8 to `DRVLOOP_RUN_STEPS` 64, a tuning: no rule rests on 8); tests in the two apps, `lib/rt/rawfile/` (`walk_kit`) and `lib/rt/evhost/` (`group_fuzz_kit`) | — | Done. Real file (`perf_bench drive`), before to after: club fresh start 54 to 34 fsyncs, 53 to 33 writes, 120,416 to 120,016 bytes; club seeded restart 40 to 12 fsyncs, 40 to 12 writes, 30,016 to 29,456 bytes; a call unchanged (6 fsyncs, 2,496 bytes seeded; 10 and 3,080 for a first `people.list`). `hostsim` syncs: club fresh 38 to 18, restart 16 to 14, restart after 120 people 32 to 10; demo fresh 16 to 14, restart 10 to 10, a call 14 unchanged. `new_program_test` alone 1.03 to 0.91 s. Left: 5 tick groups of Front's declaration pacing (8 rows a tick, `lib/mod/declare`) and 6 routed hops of a fresh club start; fewer needs a ruling (one sync a group, or S1) | Opus |
| P752b | `lib/rt/evstep/` ((d) the plan digest before a call from sums) | P752 | `a_view_the_engine_moves_keeps_the_plan_digest_whole`; `a_write_beside_the_view_needs_the_full_digest`; the fuzz's plan check against the reference definition; W1 2.898 to 2.842 s (section 5.3) | Opus |
| P752b CF | `lib/rt/evstep/` (the page cache, opt-in), `lib/rt/evreplay/` (its buffer) | P752b (d) | `a_page_one_past_the_capacity_is_summed_uncached`; `a_write_into_a_cached_sum_or_seal_is_recomputed`; `a_write_into_the_cache_during_a_call_changes_no_outcome`; `a_page_and_its_copy_written_alike_is_the_named_gap`; differential fuzz with no buffer, 3 and 8 pages and spoiled entries; W1 2.842 to 1.835 s (section 5.3) | Opus |

## 9. What could not be measured

- Connector polls on an idle day (M3b, 57 MB predicted): Outside is not built yet (T677a–c).
- The old server's syncs a call: `parity_old` cannot take the counting port without changing `tools/parity/old`;
  the figure is computed from its measured rate and the measured sync time.
- Every "computed" saving above: no product code changed in this task; P702–P713 measure them with section 0's
  commands.
- Sync time is this machine's NVMe under shared load (2.6 ms); a server's disk changes the absolute rates, not the
  ratio of syncs.

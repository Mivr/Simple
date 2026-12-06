# P715: the six remaining performance proposals checked against the code

*2026-12-06 · read-only review · code at `wave5` a8cdc72e (`/data/simple-wt/W5`) · nothing in any worktree changed*

Proposals reviewed: B3 (P706), V3 (P709), B2 (P710), S1 (P711), S2 (P712), B6 (P713) of `plan/wave5/perf.md`
section 6. The bar is the owner's: the same reliability for fewer resources. A guarantee that weakens is a FAIL
unless the proposal itself says it needs an owner ruling.

## 0. Verdicts

| Row | Task | Verdict | Decisive reason |
|---|---|---|---|
| B3 | P706 | BUILDABLE WITH CHANGES | `call.asked` has no fold and its bytes are already stored once in Venue's RECEIVED envelope. Front's `notify_ask` already handles an envelope directly. But each ask module would need the start check, which needs state the ask modules do not have. |
| V3 | P709 | FAILS as written | A write by one system's module into another system's state is no longer refused in the call that made it. It is found only at the group's end, without the module's name. In replay the victim system's next step can fail first and name the wrong module. This is the "states of every system" finding of the T517 review (decision 45) reversed. |
| B2 | P710 | NEEDS AN OWNER RULING (already planned), then BUILDABLE WITH CHANGES | The premise holds: a RECEIVED payload is byte for byte its origin's (`evlink_model.c:31-37`). But the step engine runs on a copy of the payload inside the area, and recovery, refold, outlets and redelivery read the payload from the record. So `lib/rt/evstep` and three more paths of `evhost` must change. They are missing from the row. |
| S1 | P711 | BUILDABLE WITH CHANGES | No owner guarantee weakens: outlets still leave only after the COMMIT. But link cursors read committed bytes only, and `evstep` refuses a payload inside the area (`evstep_checks.c:35-40`). Both must change, and the evstep change is missing from the row. A whole call fits one 4 MiB group only if Front's two reservations together stay under 1,864,288 bytes, which nobody has measured. Under load the saving is capped by Venue's 2.33 MB reservation. |
| S2 | P712 | FAILS (nothing left to build) | P714 already did the budget half, with a better rule: the reservation of the step's own start kind. Four calls together fell from 7 to 3.5 syncs a call, and to 2.03 after P703. The driver half is already how the socket works: `sock_accept` loops over every waiting connection (`socket_accept.c:38-44`, since T549). |
| B6 | P713 | FAILS as written | "One stamp of `time_us` per group" is false. Steps in one group carry different stamps: the wall stamp of each driver input, and the origin's stamp for a routed input (ruling N1, `evhost_run.c:23, 52`). "seq implied" holds only for a reader that starts at the file's start. "Only the file encoding changes" is false: the group area is written to the file byte for byte. |

## 1. What changed since `perf.md` (P701), and what was measured here

**Merged since P701.**

- **P702.** Word digest for the state guard.
- **P714.** A step reserves the bound of its own start kind (`evstep_reservation`, `evstep_run.c:28-33`).
- **P703 and P703b.** A lone `http.closed` waits for the next group.
- **P720.** The tick is 16 bytes and `clock.wake` was added to every catalog that lists clock.
- **P721, P722 and P726.** The clock driver, the loop and the evwire wake exception. None of the three changes a figure below.
- **T616b and later.** Venue's five subsystems, which made the states much larger.

| Figure | `perf.md` (P701) | Now | Source |
|---|---|---|---|
| state bytes, all systems | 1,474,072 (Venue 614,768, Front 859,304) | **4,017,944** (Venue 2,805,328, Front 1,212,616, placeholders 0) | `perf_bench entries`, measured here with P714's and P703's tip builds; both give the same states |
| verifying replay, records a second | 118 (CRC); 1,294 after P702 at P701's state sizes | **509** (P714, `lib/rt/evhost/README.md:494`); **504** here (P714 build, W1 file of 9,004 records, 17.85 s on core 11, load about 7) | measured |
| where verify spends its time | CRC-32C 98.3% | `evstep_word_digest` **77.7%**; `rawfile_crc32c` **13.0%**; area scans 7.3% (`evstep_area_clear` 2.65, `evstep_check_rest` 2.60, `evstep_guard_after` 2.07) | `perf record -F 1000`, flat, measured here |
| syncs a call, alone | 8.50 | **6.00** | P703, P703b (real file and sim) |
| syncs a call, four together | 8.49 | **2.03** (181.5 calls a second on a real file at P714's 2.04) | P714, P703 |
| largest reservations | `step_bytes` | Venue routed `call.request_1` **2,330,016** (`systems/venue/system/README.md:36, 52`); Front's largest is its `clock.tick`, 1,915,992 (`front_plan_test.c:60`) | pinned |
| group | 2 MiB | 4,194,304 bytes, 8 steps (`apps/club/app/README.md:54`); the group closes as soon as the next ready step does not fit (`evhost_run.c:94-95, 101`) | code |

Two consequences run through the rows below:

- **The guard's cost has grown with the application.** Every handler call and fold digests every state of every
  system (`evstep_states.c:39-44`, `evstep_guard.c:69-70, 83-87, 91-104`). The states grew 2.7 times, so verify
  fell from 1,294 to about 509 records a second. Money and Outside are not yet in `apps/club`; their states will add
  to it.
- **Under load the floor is about 2 syncs a call, and the reason is the reservation, not the driver.** Two Venue
  call steps need 4,660,032 bytes and the group holds 4,194,304. So each group holds at most one Venue call step,
  each call needs at least one group, and that means at least 2 syncs. That is the measured 2.03.

## 2. B3 (P706): no `call.asked`

### 2.1 Premise

The design: the routed envelope enters the subsystem under its own kind, and the ask module reads it directly.
Each record, state and contract it relies on, against the code:

| Relied on | Holds? | Evidence |
|---|---|---|
| `call.asked` has no fold; only ask modules handle it | yes | `perf_bench entries`: `call.asked` folds 0, handlers 1, in every catalog; 17 ask modules bind it (6 Venue, 9 Money, `outside/sync/sync_ask`, `demo_tally/counts_ask`), e.g. `people_ask_glue.c:21` |
| its bytes are already stored once in the target system | yes | `call_on.c:32-44` copies the envelope's 32 fixed bytes and tail byte for byte; the envelope is Venue's RECEIVED `call.request_1` |
| a subsystem module can handle the system's foreign kind | yes, without any evplan change | evwire: a named slot whose entry is in the foreign catalog resolves to `15 × 4096 + j` (`lib/rt/evwire/README.md:55-58`); `call.unwrap_1` does it today (`call_glue.c:19`); precedent: Front's `notify_ask` handles `call.request_4` directly and checks the address itself (`notify_ask_glue.c:19`, `notify_ask/README.md:10-35`) |
| "evplan scope routing" (the row's risk column) | not needed | the route stays into the foreign kind (host D5, D36); routing into a subsystem kind would instead need one envelope per subsystem, i.e. Front, catalogs and routes |
| the drop rules move with it | **not as the row assumes** | `unwrap` drops an envelope of another address (`call_on.c:7-12`), of another start (`:14-17`, ruling J16), with a ticket out of range (`:19-23`) or a tail unlike `args_bytes` (`:25-30`). Every ask module must apply all four. The start rule needs the folded `rt.started` value (`call.starts`, `call_glue.c:32-35`), and **every ask module is stateless** (`entries`: `people.ask` 0 bytes, etc.). `notify_ask` skips the start check only because its envelope is handled in the step that emits it (README:34-35); a routed one can come from an earlier start (D27) |
| the reply and refusal paths are unchanged | yes | the typed request and `answered` copy the same `call_request` prefix; a refused step's cause is still the RECEIVED input's `seq` |

The design works once the start check is given a state. The smallest form:

- Keep `call` as a fold-only module (`call.starts`, no handler). With no handler row, the sixteen numbered glue files are no longer needed: one descriptor will do.
- Export one function from `lib/mod/call` that applies the four drop rules.
- Each ask module reads `call.starts` (a read inside its own subsystem) and calls that function first.

A different design, where each ask module folds `rt.started` itself, adds 8 bytes of state per ask module.

### 2.2 Owner guarantees

| Guarantee | Holds? |
|---|---|
| every event stored | yes: `call.asked` is a re-emission. The envelope stays stored in Venue's RECEIVED record, and the typed request and `answered` stay stored. Which subsystem took the call can still be read from the stored envelope's address (`address.system`, `address.slot`). |
| state only from folds | yes: no fold reads `call.asked` |
| full replay | yes |
| catalogs locked by hash | yes: no entry is added or removed (`call.asked` stays listed, unused; locks only grow) |
| BF2 | applies: subsystems change, so every committed `.raw` is regenerated with its pinned sizes |

### 2.3 Saving (computed)

- **Stored bytes.** −131 / −213 / −88 bytes and one record a call (`people.update`, `reservations.book`,
  `people.list`; `perf.md` 2.3). No merge since P701 changed Venue's call chain, so the figure stands.
- **New: a smaller reservation.** Venue's routed `call.request_1` bound loses its five `call.asked` terms,
  5 × 65,552 = 327,760 bytes: 2,329,936 → about 2,002,176, or 2,002,256 with the refusal. Two Venue call steps then
  fit in one 4,194,304 group (4,004,512 bytes), where today only one does. This may lower the under-load floor of
  section 1 below 2 syncs a call. To be measured with `perf_bench drive … 4`; `venue_plan_test` would pin the new
  bound. Money's routed `call.request_2` bound shrinks the same way.
- **Replay time.** About unchanged. A Venue call step runs 5 `unwrap` calls plus 1 or 2 ask calls today, and would
  run 6 ask calls after.

### 2.4 Packages, contracts, ticks, work in flight

- **Packages.** `lib/mod/call`, plus 17 ask modules: Venue `people_ask`, `reservations_ask`, `calendar_ask`,
  `feedback_ask`, `ask_shifts`, `ask_labour`; Money `ask_money`, `ask_cash`, `pos_ask`, `bank_ask`,
  `invoices_ask`, `ask_match`, `ask_lines`, `ask_close`; Outside `sync_ask`; demo `counts_ask`. Under H3 that is
  one task each.
- **System declarations.** Every system that declares `call.unwrap_<n>`: `systems/venue/system`,
  `systems/outside/system`, `systems/demo_tally/system`, and Money's when T650c lands.
- **Pins and tests.** `apps/club/app` and `apps/demo/app` (plan counts, bounds, template memory);
  `lib/sim/hostsim/tests` (`j1_tools.c`, `j1_front.c`, `fixture_app.c`); the Front stand-ins of
  `systems/front/system/tests` and `systems/demo_front/system/tests`; the `lib/mod/mcpserve` tests that use
  `call.asked`; `tools/bench/perf/tables.py:17`; the committed raw fixtures.
- **Contracts.** No frozen header changes: `evstep.h`, `evcontract.h` and runtime.md 3.8 stay as they are.
- **Rulings and design text.** Lead ruling N6 ("unwrap re-emits ... as that kind"), J1's and J16's wording
  ("unwrap"), host.md D5, 11.1 and its section 2 rows, and port.md D8 and the 4.8 bounds are rewritten. This is
  the lead's to do, not the owner's.
- **Ticks.** No ask module holds a wait (host 6.7), so no wake changes. But B3 moves the same pinned plan counts,
  state pins and raw fixtures as P734 to P751, so it must be chained with them (BL8).
- **Work in flight.** It conflicts with any open change to `lib/mod/call` and with every Money ask module. It is
  best done after T650c wires Money, or before more asks are written.

### 2.5 Verdict

**BUILDABLE WITH CHANGES:**

1. Bind the foreign kind through a named slot. Do not touch evplan.
2. Move the four drop rules into one exported function of `lib/mod/call`, and give the start check state (`call` kept fold-only and read by the asks, or a fold in each ask).
3. Each ask module's tests carry the address, start and ticket cases that `call`'s tests have today, exhaustive as there.
4. A lead ruling replaces N6.
5. BF2 regeneration, chained with the tick tasks.

The cost is about 20 tasks for 4% to 6% of a write. The reservation effect of 2.3 may be worth more than the bytes.

## 3. V3 (P709): guard the stepping system's states only, plus one full digest per group

### 3.1 Premise

| Relied on | Holds? | Evidence |
|---|---|---|
| the guard digests every system's states around every call and fold | yes | `evstep_states.c:39-44`, `evstep_guard.c:69-70, 87, 94, 104` |
| only a system's own steps change its states legitimately | yes | folds run on the stepping system's kinds only (`evstep_fold.c`, `evstep_fold_step` uses `work->system`) |
| "one full digest per group" can find a stray write | **only with state the design does not name** | a digest at the group's end must be compared with each system's digest taken at the end of its own last step; a digest at the group's start is useless, since other systems' steps change their states legitimately in between |
| "caught at the group's end" | **not in replay** | if the victim system steps later in the same group, it runs on the corrupted state, its records differ from the stored ones, and replay stops at `EVREPLAY_DIFFERENT` naming the victim's record and module before any group-end check runs |
| where the guard runs | not only `evreplay` | `check_states` is also the host's flag in every test and in `hostsim` (`evhost_group.c:62, 78`; decision 45: "every test sets it"). The row names only `evstep` and `evreplay`, so test hosts would lose the check unless `evhost` gets the group-end check too. There a finding can only be `EVHOST_DAMAGED`, which closes the host, as the trail check before commit does (`evhost_finish.c:72-81`) |
| a re-run could name the module | no | as BV4 found for V2: evstep keeps no copy of the states and nothing can refold the group. A replay that copies all states at each group start (4 MB now) could re-run the group with the full guard, but a write that depends on something outside the engine's model (a module global, stack garbage) need not happen again (runtime.md 3.8:1639-1642) |

### 3.2 Owner guarantees

"Full replay reproduces and verifies" **weakens**, in three ways:

1. A write into another system's state is no longer refused in the call that made it. Today it is
   `EV_REFUSED_STATE_CHANGED`, naming the calling instance and the handled record (runtime.md 3.8, the table rows at
   1462 and 1572). After V3 it is found later.
2. The finding no longer names the module. The best it can name is the victim system and the span of steps.
3. In replay it can name the wrong module (3.1).

The design history shows this was decided once already. runtime.md decision 45 (`runtime.md:110`) records that
"revision 4 checked the system's states only" and was widened after the T517 review ("`evstep` review: states of
every system", `runtime.md:5951`). Its cost table still shows the one-system column (`runtime.md:1611`). V3 does not
say it needs an owner ruling, so it FAILS by the bar.

Production does not change: `check_states` is off there (runtime.md 3.8:1625-1637).

### 3.3 Saving (computed from the measured profile)

- **Share of digest bytes.** A Venue step digests 2,805,328 of 4,017,944 bytes (−30%). A Front step digests
  1,212,616 (−70%).
- **Effect on verify.** The word digest is 77.7% of verify (measured). So verify would be 1/(1 − 0.777 × 0.30) =
  1.3 times faster if every guarded call were Venue's, and 1/(1 − 0.777 × 0.70) = 2.2 times if every one were
  Front's.
- **Not yet measured.** The real mix needs the per-system count of guarded calls, which is P709's P replay.
- **Trend.** The saving grows with every system ported, because each system's digest grows only with its own states.

### 3.4 Packages and contracts

- **Packages.** `lib/rt/evstep` (`evstep_states.c`, `evstep_guard.c`), `lib/rt/evreplay` (the group-end check and
  how it reports), and `lib/rt/evhost` (`evhost_group.c` and `evhost_finish.c`), which the row omits.
- **Contract text.** runtime.md 3.8 (the memory table row "every state object of every system", the refusal tables,
  decision 45) and `lib/rt/evstep/README.md:128, 224, 336`.
- **Tests.** Those that pin the cheat "another system's state", which is refused today: `evstep_call_guard_test`
  and `evstep_input_fuzz` (README:364, 370).
- **Unaffected.** No stored byte, catalog or `evstep.h` changes. Ticks are not affected.
- **Dependency.** The row depends on P708, which is withdrawn, so V3 now depends on nothing.

### 3.5 Verdict and the variant that could go to the owner

**FAILS as written.**

A variant, **V3b**, keeps detection in the same step:

- Around every call, digest only the stepping system's states (exact naming for writes into its own states, as
  today).
- Digest the other systems' states once before and once after the step. A difference refuses the step as today
  (nothing of it stored, refusal routed, refold), but names no instance. The form exists already for the step-end
  checks (`EV_NO_INSTANCE`, runtime.md 3.8:1574-1577).

What is lost is only the module name of a cross-system write. That needs an owner ruling (section 9, question 2).
Its saving is V3's minus two digests of the other systems per step: for a step of about ten guarded calls, about 10%
of V3's saving (computed).

## 4. B2 (P710): RECEIVED by reference inside one host (file format 2)

### 4.1 Premise

| Relied on | Holds? | Evidence |
|---|---|---|
| a RECEIVED payload equals its origin's byte for byte | yes | replay compares length, time and every payload byte (`evlink_model.c:31-37`); the converter writes the same payload (`tools/convert/frame/README.md:79-81`) |
| the origin is in the same file and in an earlier committed group | yes (while the LINK rule stands) | one host, one file; `evlink_model.c:7-12, 25-29` (origin ends at or before the RECEIVED's group); a crash cannot leave a reference to a lost origin |
| the RECEIVED keeps `origin_seq` and `origin_offset` already | yes | `rawfile/README.md` record table (RECEIVED: origin at 16 and 24, head at 32); 72 bytes with a 4-byte CRC and padding |
| "only `rawfile`, `evlink`, `evreplay`, `evhost` recovery change" | **no** | The engine writes the input record with a full copy of the payload into the area and runs every handler and fold on that copy (`evstep_input.c:8-19`), and the area is what `rawfile_commit` writes. A reference record in the area needs the engine to run the input from an outside pointer and guard it (as `evstep_call` guards `call->payload`), and to write the input again correctly on refusal (runtime.md 3.8 step 4). Also reading payloads from RECEIVED records: refold after a refusal (`evhost_finish.c:28-55`, ruling E3), outlet delivery and redelivery of RECEIVED kinds (`evhost_finish.c:9-26`, `evhost_start.c:24-48`; routed refusals are kind-0 outlets the socket and the clock driver take, BL6), and recovery's folds (`evhost_recover.c:56-66`) |
| a reader can resolve a reference | yes, with a second read | During recovery the walk visits records with the file read-only (`rawfile/README.md`, "What open does"), and the origin may be many groups back under a backlog. Each resolution is one read through a second window: memory for host and replay (AW2 template), and pinned memory in `apps/*` |

### 4.2 Owner guarantees

| Guarantee | Holds? |
|---|---|
| every event stored | yes: the payload is stored once, at its origin; the RECEIVED keeps its own head (`seq`, kind, time) |
| one plain raw file without secrets | yes: self-contained; no new bytes. But a RECEIVED can no longer be read alone, and version 1 files must still open (the task's own proof), so every reader keeps two decoders forever |
| durable group, torn tail told from damage | yes: the origin is committed before the reference. Damage under a COMMIT already refuses the file, so losing the redundant copy changes no outcome |
| full replay verifies | yes: the model cursor already holds the origin when the RECEIVED is applied (`evlink_model.c:39-49`), and the reference is compared with its system, `seq`, offset and CRC |
| BF2 | every committed `.raw` is rewritten by its tool |

The row already goes to the owner (format 2), so this is NEEDS AN OWNER RULING, with the price stated in section 9.

### 4.3 Saving

−205 / −993 / −11,591 bytes a call: `people.update`, `reservations.book`, `people.list`. RECEIVED `call.request_1`
and `call.reply` each shrink to 72 bytes. Recomputed from `perf.md` 2.3: 75 + 130; 157 + 836; 32 + 11,559.

- **Later merges.** Unchanged by P702 to P726. Since BV1 this is the only proposal that removes a reply copy.
- **Not in the figure.** Every start's RECEIVED `declare.row` copies in Front (the tool descriptions of every tool
  subsystem), Money's facts routed to Venue, and routed refusals. Not computed.

### 4.4 Packages and contracts

- **Row's paths.** `lib/rt/rawfile`, `lib/rt/evlink`, `lib/rt/evreplay`, `lib/rt/evhost`.
- **Not in the row.** `lib/rt/evstep` (input record and guard); `evhost`'s refold, outlet delivery and
  redelivery, not only recovery; `lib/rt/evtest` and `lib/sim/hostsim` where they build or read records;
  `tools/convert/frame` (it writes RECEIVED records, `convert_group.c:117-141`); `tools/bench/phase3/eventfile.py`
  and `tools/bench/perf/attribute.py` (Python readers of the format); the planned `tools/clockcheck` (L6 reads
  refusals, routed ones are RECEIVED); memory pins in `apps/club/app` and `apps/demo/app`.
- **Frozen contracts.** `rawfile.h` (runtime.md 3.4; its README says "Do not change it") and runtime.md 3.9 and 8.
  It is a file-format task, for the stronger model (H5).
- **Ticks.** No wake changes. The clock driver's refusal outlets (D5, BL6) must reach it resolved.
- **Work in flight.** It collides with nothing in flight in `lib/rt`. It must merge before or after the tick
  tasks' raw-fixture changes, never beside them (BL8).

### 4.5 Verdict

**NEEDS AN OWNER RULING** (section 9, question 1). Then **BUILDABLE WITH CHANGES**:

1. Add `lib/rt/evstep` and `evhost`'s refold, outlet delivery and redelivery to the paths.
2. Add a second read window per host and per replay, with its memory pinned.
3. Write the converter's form and the Python readers.
4. Add tests `a_routed_refusal_outlet_is_delivered_resolved` and `a_refold_after_a_refusal_resolves_every_reference`.

## 5. S1 (P711): deliver a routed record inside the group that wrote it

### 5.1 Premise

| Relied on | Holds? | Evidence |
|---|---|---|
| outlets leave only after the COMMIT | yes | `evhost_group_finish`: commit, then refold, then deliver (`evhost_finish.c:94-96`) |
| a refused step closes the group, so refold reads committed bytes | yes | `group_open` returns false after a refusal (`evhost_run.c:101`); refold reads the file after commit (`evhost_finish.c:95`) |
| the LINK rule is only in `evlink`/`evreplay` | yes, two places | `evlink_model.c:11` (`*end <= record->group`, used by recovery) and `:28` (`same_origin`, used by replay) |
| "cursors must read the group area" | yes, and it is a contract change | link cursors read through `rawfile_next`, which stops at the synced end (`rawfile_cursor.c:23, 38, 96`); ruling C9 says every reader reads committed groups only. The host's own link cursor reading its uncommitted area refines C9 and changes `evlink.h` (runtime.md 3.9) |
| the routed input can be stepped from the area | **no, not today** | `evstep_run` refuses a payload anywhere inside the area, `[0, cap)` (`evstep_run.c:16`, `evstep_checks.c:35-40`; runtime.md 3.8 "`input->payload` must not point into the area"). Either the host copies the origin's payload out (a buffer of `EV_MAX_PAYLOAD_BYTES` per host), or evstep accepts a payload in `[0, used)`. The latter is safe, since the engine writes only from `used` on, but it is an evstep contract change, and `lib/rt/evstep` is not in the row |
| a call fits one group | **unknown** | The group is 4,194,304 bytes and closes at the first step that does not fit (`evhost_run.c:94-95`). Venue's routed `call.request_1` reserves 2,330,016, so Front's `http.received` and routed `call.reply` reservations together must stay under 1,864,288. Front's largest bound is 1,915,992 (its tick); those two kinds' bounds are pinned nowhere I found. A Front tick in the same group (1.9 MB) pushes the call out. When Money joins (routed `call.request_2` at least 3,146,512; `step_bytes` 8 MiB) the group grows to 8 MiB |

### 5.2 Owner guarantees

| Guarantee | Holds? |
|---|---|
| a group durable once its COMMIT is; torn tail told from damage | yes: the call's steps commit together and a torn group is cut whole |
| no reply leaves before the COMMIT | yes (5.1) |
| every event stored | yes. One thing for the owner to know, not a FAIL: today a crash after group 1's COMMIT leaves "request received, never answered" in the log. With S1 a crash before the single COMMIT loses the request record too. The window grows only by the CPU time of Venue's and Front's steps (well under a millisecond against 5.2 ms of syncs), and the client sees a reset either way |
| full replay | yes, with the relaxed LINK rule; the task's proof replays files written both ways |
| host time stamps | yes: Venue's step keeps the origin's stamp (N1) |

### 5.3 Saving (computed from measured figures)

Calls one at a time:

- **Back to back, no rest.** 6.00 syncs a call (P703, measured) → 2. On a real file that is 5.2 ms a call, about
  190 calls a second, if a call fits one group.
- **Isolated call, after the tick switch.** The synchronising tick and the limiter's window tick each cost a group
  of their own (`perf-ticks.md:14, 215`). An isolated call then goes from about 10 syncs to 6, not to "about 2".

Four together:

- **No gain from S1 alone.** Each group still holds at most one Venue call step (section 1), so a call keeps at least
  one group: about 2 syncs a call, as today (2.03).
- **With B3 as well.** If B3's reservation of 2,002,256 lets two Venue steps share a group, about 1 sync a call
  (computed, to be measured).

### 5.4 Packages and contracts

- **Row's paths.** `lib/rt/evhost` (group fill and link readiness), `lib/rt/evlink` (cursor over the area; recovery
  placement against the RECEIVED's own offset), `lib/rt/evreplay` (model rule).
- **Not in the row.** `lib/rt/evstep` (or a copy buffer in `evhost`); evhost's fuzz model of P703b
  (`tests/fuzz_model.c` compares every written group); pinned group, sync and write-point counts (phase 3 pins, the
  demo's 28 write points, `perf_drive` tests, evhost order tests).
- **Rulings.** C9 and the R8/D1 model need a lead ruling. No owner guarantee changes.
- **Ticks.** None of the tick rules (BS, BS2, BK2, D5) depends on a routed record waiting for a COMMIT. `clockcheck`
  is unaffected.
- **Work in flight.** It should follow P714's grouping and P703, both merged. It collides with any open `evhost`
  task.
- **B2 or alone.** Either order works with B2, since a reference to an origin in the same group resolves in the area.

### 5.5 Verdict

**BUILDABLE WITH CHANGES:**

1. Measure first the bounds of Front's `http.received` and routed `call.reply` (`evplan_step_bound`) and show that
   a call fits the group, or state the group size it needs and its memory and marks.
2. Add `lib/rt/evstep` (payload in `[0, used)`) or a copy buffer.
3. A lead ruling refining C9 and the LINK rule.
4. Restate the saving: 6 → 2 syncs a call back to back; about 10 → 6 for an isolated call after the tick switch;
   about 2 under load unless the Venue reservation shrinks.

## 6. S2 (P712): group commit under load

### 6.1 Premise

| Claim | Holds? | Evidence |
|---|---|---|
| a group budget from the static bound instead of `step_bytes` | done, and done better, by P714 | the reservation of the step's own start kind, the same in engine and host (`evstep_run.c:28-33`; `evhost_run.c:94`). Front's whole-system bound is now 1,915,992, so a Front-wide budget would save almost nothing |
| "the socket driver hands the host one request per loop turn" (`perf.md` 3.2 b) | **no** | `sock_accept` accepts every waiting connection while a slot is free and serves (reads, frames, pushes) each in the same turn (`socket_accept.c:38-44`, unchanged since T549, b442160b); the loop turns every driver before it runs the host (`drvloop_run.c:36-43, 69-77`) |

### 6.2 Measured since

- **P714.** Four `people.update` together: 6.5 → 3.5 syncs a call. On a real file: 4.06 → 2.04 syncs, 96.5 →
  181.5 calls a second (`lib/rt/evhost/README.md:487-492`).
- **P703.** 2.03.
- **What is left.** The floor of about 2 is set by the reservation (section 1). Neither half of S2 touches it.

### 6.3 Verdict

**FAILS (nothing left to build).** Withdraw P712.

One thing is worth keeping from it: a run of the real `clubd` socket path with four concurrent clients, to confirm
that it matches `perf_bench drive`, which posts calls directly. Under-load syncs below 2 a call come only from a
smaller Venue reservation (B3, or bounds that are smaller in fact) or from S1 together with that.

## 7. B6 (P713): a compact head on disk

### 7.1 Premise

| Relied on | Holds? | Evidence |
|---|---|---|
| "per group one stamp of `time_us`" | **no** | A driver input is stamped from the wall clock at its own step (`evhost_run.c:23, 37`, `evhost_wall_stamp` per step). A routed input carries its origin's stamp (`evhost_run.c:52`; ruling N1, "time within one system's stream is not monotonic"). Since P714 a group holds up to 8 steps of different systems, ticks and routed records. One stamp per step would hold (every record of a step has the step's time, runtime.md 3.8); one per group loses facts |
| "`seq` implied (replay already demands next)" | only for a reader that starts at the file's start | Recovery checks `seq == next_seq` (`evhost_recover.c:53`). But link cursors start at stored positions (`evlink_cursor.c:17`, D2) and compare the origin's `seq` (`evlink_model.c:26`); redelivery reads the last group alone and drivers drop duplicates by system and `seq` (`evhost_start.c:34-48`, ruling C3). These need a per-group, per-system base `seq` |
| `cause` as a back-distance; `len` from size and a pad count | yes | `cause` is the handled record's `seq` in the same step (runtime.md 3.8 `reserve`); padding is 0 to 7 |
| "the in-memory `ev_head` stays; only the file encoding changes" | **no** | The group area is the file encoding: `ev_reserve` writes frame and head in place (runtime.md 3.8:1447), `evstep_put_input` writes the input with `rawfile_put_event` into the area (`evstep_input.c:16`), and `rawfile_commit` appends the area's bytes as they are. Every runtime package that writes, parses or compares records changes: `evstep`, `evhost` (trail, outlets), `evlink`, `evreplay` (byte comparison), `evtest`, `hostsim`, `tools/convert/frame`, the Python readers |

### 7.2 Owner guarantees

"Host time stamps" **weakens** as written: the distinct stamps of a group's steps are no longer stored. The row says
"none of the owner's", so it FAILS by the bar.

### 7.3 Saving (computed, rough)

- **As written.** About 24 of 48 framing bytes a record, −240 to −320 a write.
- **Lossless form.** A per-step stamp (8 bytes) and a per-group base `seq` for each system present (about 10
  bytes). Against about 32 bytes a record saved, that comes to roughly −250 to −340 a write.
- **Still short of the target.** In every form the small-write target is missed (section 8).

### 7.4 Packages and contracts

- **Paths.** Every package in 7.1, not only `lib/rt/rawfile`.
- **Contracts.** `rawfile.h` (frozen, runtime.md 3.4) and runtime.md 3.8 and 3.9.
- **Fixtures.** Every committed `.raw` regenerated (BF2). Version 1 files must keep opening.
- **Ticks.** No wake logic changes. But `clockcheck` and every tick task's raw fixture move with the format.

### 7.5 Verdict

**FAILS as written.** A reworked B6 would be a new proposal of format 2 for every runtime package. It would go to the
owner with P710, for about 250 to 340 bytes a write, and need a design first.

## 8. Large measured costs no surviving proposal addresses

**1. Verifying replay.** 509 records a second (P714 measured; 504 here). The target is at least 3,000
(`perf.md` 7). The state guard is 77.7% of the time, CRC-32C of step bytes, records and plan 13.0%, and the area
scans 7.3%. The states grew from 1,474,072 to 4,017,944 bytes. The largest are `feedback.requests` 1,146,912,
`endpoints.table` 552,120, `reservations.resv` 458,784, `venue.money` 402,000, `notify.alerts` 335,896,
`staff.contracts` 281,824 and `mcpserve.serve` 262,216. Money and Outside are still to come.

Every guarded call digests the whole application, so the cost grows with states times calls. V3 is the only row aimed
at it, and it fails as written. Candidates:

- V3b (owner question 2).
- The word digest of P702 for the plan and step-byte digests: 13% of verify, the same guard model and no stored
  change. P702 kept them CRC-32C.
- State sizes: BF1's pools already exist for this reason.

**2. The rendered reply of a read.** `http.send` is 8,481 bytes of a 32,670-byte `people.list`, 26% (`perf.md`
2.3). B1 is withdrawn (BV1). After B3 and B2 a `people.list` is about 20,991 bytes (computed), against the target
of 12,700.

**3. Framing.** About 820 to 890 bytes of every call (41% of `people.update`). Only B6 touches it, and B6 fails as
written. After B3 and B2:

| Call | Bytes now | After B3 and B2 (computed) | Target |
|---|---|---|---|
| `people.update` | 2,154 | about 1,818 | 1,200 |
| `reservations.book` | 4,497 | about 3,291 | 2,200 |

The targets of `perf.md` 7 are out of reach with the surviving rows. The tick design also adds about 656 bytes to an
isolated call (`perf-ticks.md:215`).

**4. The under-load floor of about 2 syncs a call.** Venue's routed `call.request_1` reserves 2,330,016 bytes, the
worst case of 34 records of 65,552 bytes, for a step that writes 1 to 3 KB. Only one such step fits a 4,194,304
group. Nothing in section 6 addresses it; B3 touches it only indirectly (2.3).

## 9. Owner questions

1. **B2 (P710).** Accept raw file format 2, in which a RECEIVED from the same file stores a 72-byte reference
   (origin system, `seq`, offset, payload CRC) instead of the payload copy.
   - Gained: 205 / 993 / 11,591 bytes a `people.update` / `reservations.book` / `people.list`, plus every start's
     `declare.row` copies.
   - Given up: a RECEIVED can no longer be read without its origin. Recovery, refold, outlet delivery and
     redelivery each read the origin again, through one more window of memory. Every reader must decode two formats
     for good.
2. **V3b, only if the lead wants V3 in any form.** May a module's write into another system's state be refused at
   the end of the step that made it, naming the step but no longer the module?
   - Gained: other systems' states are digested twice a step instead of twice a call; verifying replay is about 1.3
     to 2.2 times faster (computed), and more as systems are added.
   - Given up: the name of the guilty module for that one kind of defect, in tests and in verification replay.

S1, B3 and S2 need no owner ruling, only lead rulings (C9 and the LINK rule; N6). B6 has no question until it is
redesigned.

## 10. What I could not check

- **Front's bounds for S1.** The step bounds of Front's `http.received` and of a routed `call.reply`. They decide
  whether one call fits one group.
- **V3's real saving.** It needs the count of guarded handler and fold calls per system in a W1 replay: P709's P
  replay step, or a counted callgrind run.
- **B3's new Venue bound** and whether two Venue call steps then share a group. Computed above, not measured.
- **The real socket path under concurrent clients.** Every under-load figure comes from `perf_bench drive`, which
  posts calls to the host directly.
- **The split of the 13% CRC-32C** among plan, step-byte and record digests. `perf record -g` is refused on this
  machine (`perf_event_paranoid`); a callgrind run on `tools/bench/phase3/tests/data/small.raw` would give it.
- **Money's and Outside's state sizes** once they are wired into `apps/club`. They change V3's saving and the replay
  figure.

### Commands run (all read-only)

- `perf_bench entries`, from `/data/simple-cache/P703/bin-tip` and from P714's after-build. Both give the same
  states.
- `taskset -c 11 phase3_new replay /data/simple-cache/P714/work-before/perf/out/w1.raw verify 1`, with P714's
  after-build: 9,004 records in 17.85 s.
- The same command under `perf record -F 1000` for the flat profile.

Each ran in under 20 seconds and under 3 GB. No build was made.

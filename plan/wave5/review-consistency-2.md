# Wave 5 consistency review, second pass

*2026-12-02 · reviews `runtime.md` version 4, `host.md` revision 2 (alignment pass), `port.md` revision 3, against
`rulings.md` A–R · follows [review-consistency.md](review-consistency.md)*

## Verdict

1. **May T510 and T522 be merged (header frozen)? Yes.** Every use of the contract header in `host.md` (0.2, the
   "Contract header" row; D32; the fold, emit and scratch rows) and in `port.md` (Appendix A.1; `ev_time_known` for
   the converter's `INT64_MIN` heads, 7.2) is in runtime 3.1. Nothing host or port needs is outside it: the blob
   install call, `inbox_inputs`, the start count and the scope lists are all outside the header and present in
   runtime 3.2, 3.10 and 7.4. T522's three include lists (runtime 7.4, lines 3276–3279) equal host 12 (line 2243).
2. **May the rest of phase 1 start? Yes**, with one rule added to runtime 6.7 before T515a starts (finding 3: a
   system-scope module name equal to a module name of a subsystem of the same system).
3. **May phase 2 be planned from `host.md` as it is? No.** Findings 1 and 2 must be fixed in `host.md` first: every
   host system declaration fails the wiring check as written (no `inbox_inputs`), the reserve and the
   operator-visible free-space figure are wrong, and no key source exists for the phase 2 exit check. Findings 4–6
   are edits to `host.md` that planning should also wait for; they are small.

Counts of new findings: 2 blockers, 4 majors, 3 minors, plus the short list at the end.

## The 30 findings of the first pass

Checked in the text, not in the change lists.

| # | Subject | Status |
|---|---|---|
| 1 | header lacks what host needs | Resolved: runtime 3.1 has `ev_view_kind`, `_base`, `_system`, `_blob`, `ev_scratch`, `ev_time_known`; host 0.2 line 44 uses exactly that |
| 2 | generic modules, library entries | Resolved: runtime 6.3 (lines 3086–3101), 6.2; host 2 and 3 use library catalogs |
| 3 | start event | Resolved: `rt.started` (runtime decision 42, line 107; 630); host D25, port D14 |
| 4 | driver and core interface | Resolved: host 0.2 lines 62–65 equal runtime 3.10 (`evhost_push`, `evhost_delivery`, `again`) |
| 5 | reads across subsystems | Resolved: system-scope selectors, runtime 6.5; port 2.1. New clash in finding 3 |
| 6 | argument checking, families | Resolved: host D6 (line 88), port D28; Front checks nothing (K) |
| 7 | caller conversation twice | Resolved: host's `caller.*`, port D21 |
| 8 | task ids clash | Resolved: T510–T529, T530a–T565, T600a–T699 |
| 9 | drivers that parse and decide | Resolved: edge libraries `lib/edge/**` (runtime 7.4, host D1) |
| 10 | glue breaks the rule table | Resolved: one descriptor, table dispatch (host 0.2 line 49) |
| 11 | tests cannot reach state | Resolved: `evtest` benches (host 8, line 2056) |
| 12 | payloads not catalog entries | Resolved: host 3 entries, fixed parts at most 256 |
| 13 | border paths exclude host | Resolved in runtime 7.4; host 0.2 line 41 and 12 (line 2238) still call it future (finding 7) |
| 14 | first application's composition | Resolved: `apps/demo/app` (T528, T564), `apps/club/app` (port D1) |
| 15 | needs between the files | Resolved except the key source (finding 2) and the fetch status times (finding 4) |
| 16 | static step bound vs parse | Resolved: bounded parse, port 4.7, D25 |
| 17 | converted files fail replay | Resolved: imported range, runtime 12.2 R1–R5; port 7 |
| 18 | lake reads uncommitted records | Resolved: port 8, runtime R6 |
| 19 | constant selectors | Resolved: runtime 6.6 |
| 20 | books over the module cap | Resolved: books 18 instances (port 4.5 line 371) |
| 21 | sample in two places | Resolved: `apps/demo`, `systems/demo_*` (G8) |
| 22 | host edits old code | Resolved: host D28, copies |
| 23 | one task, one module | Resolved in all three files (lettered tasks) except finding 6 |
| 24 | names in host | Resolved |
| 25 | false facts in port | Resolved |
| 26 | removal list | Resolved: port 9, line 742 |
| 27 | clock driver rule | Resolved: host D18, no wake |
| 28 | 24,000-byte budget | Resolved: port D29 |
| 29 | operator changes unlisted | Listed (host 1.2), but the free-space figure is wrong (finding 1) |
| 30 | model choice | Resolved |

## New findings

### 1. blocker: ruling Q6 is not applied in `host.md` or `port.md`

`runtime.md` line 566 and 618 add `ev_system.inbox_inputs`; finding 24 of the wiring check (line 3225) refuses a
system with inputs whose `inbox_inputs` is 0; the drain bound is `D = Σ inbox_inputs × step_bytes` (line 3522;
decision 31, line 96). `host.md`:

- 0.2 line 46 lists `ev_system` without `inbox_inputs`;
- 7.3 (lines 2009–2027) declares bytes only and computes the reserve with the replaced formula
  `Σ floor(inbox_bytes / 24) × step_bytes`, citing "ruling O": club 14,494,072,832, demo 5,770,935,040;
- 1.2 line 142 tells the operator "about 13.5 GiB free", derived from that.

Every host system declared as written fails `EVWIRE_INBOX`, and the free-space figure an operator sees is about 300
times too large. `port.md` states no `inbox_inputs` for Venue, Money or Outside, which ruling Q6 requires, and its
Appendix A.2 (line 1003) cites host 7.3 budgets that are in neither version of host 7.3 ("Venue and Money inbox
65,536 … Outside 655,360, Front 393,216"; host has 4,096, 196,608 and 131,072).

Resolution: `host.md` 7.3 adds an `inbox_inputs` column (Front 2, the two requests D22 allows; Outside 3; Venue,
Money and `demo_tally` the ticks they may hold, for example 4), recomputes `reserve_bytes` with runtime's formula
for club and demo, and updates 1.2 line 142 and 0.2 line 46. `port.md` 4.8 states each club system's
`inbox_inputs` and `inbox_bytes`, and A.2 line 1003 copies host 7.3's corrected figures.

### 2. blocker: no key source exists before phase 4, so phase 2 and phase 3 callers are never admitted

`signin.check` empties `signin.keys` on start and trusts nothing until a `signin.keys_fetched` arrives (host D25,
line 107; 226). The only emitter of `signin.keys_fetched` is "the key fetch codec (port.md, Front)" (host 533),
which is port's `keyfetch`, task T633a (port line 851), in phase 4 (port D4, line 53). T633a waits on T634a, which
waits on T670d, an Outside catalog. Mode 0 "admits nobody" (host D11, line 93).

So in phase 2 the demo's Front (it lists `signin`, host 253) refuses every token with `NO_KEYS`; host exit tests 1
and 2 (lines 2068–2070, a served call and a new caller's two parallel calls) cannot pass. In phase 3 the same holds
for `serves_people_over_mcp_in_simulation` (T605g, port 803) and the identity parity cases of T608a (port 808).
An implementer will invent a key injection, and host and port will invent different ones.

Resolution: `host.md` 3.7 and 7.1 make `signin.keys_fetched` also a declared input of Front, pushed by the root
from a key file named in the configuration (and by `hostsim` from a fixture in tests); T551, T561 and T565 test it.
`port.md` uses the same input in phase 3 (T605e, T605g, T600c) until T633a lands, and splits T634a so the
`sync.requested` entry (the T670d dependency) is a later lettered task.

### 3. major: Money's subsystem `money` gives two modules each of the names `money.sales` and `money.ledger`

Runtime 6.3 (lines 3097–3099) names a system module `<subsystem>.<word>` and a system-scope module
`<system>.<word>`. Port 2.1 (lines 97–98) has shared `money.sales` and `money.ledger` (T642a, T642b), and port 4.5
(line 367) has modules `sales` and `ledger` in subsystem `money` (T643a, T643c), also `money.sales` and
`money.ledger`. A read "resolves in the reader's own subsystem first" (runtime line 3148), so a `money` subsystem
module reading `money.sales` gets the subsystem module, while every other Money subsystem gets the shared one. No
finding of runtime 6.7 refuses this.

Resolution: `runtime.md` 6.7 adds to `name-twice` (or a new finding in T515a): a system-scope module name may not
equal a module name of any subsystem of that system. `port.md` renames either the shared modules (`money.sales_facts`
style) or the subsystem's modules (`sales_book`, `ledger_book`) in 2.1, 4.5 and T642a–b or T643a, c.

### 4. major: host still stores "when this happened" times that ruling N1 and its own D32 forbid

Host D32 (line 114): "No payload of this file holds a 'when this happened' time". Yet `signin.fetch_status` (line
534) holds `started_utc` and `ended_utc` with a `phase` field, so each phase is its own event and its head time is
the time; `signin.keys_fetched` (533) holds `fetched_utc`, the time of the step that took it; `caller_check` (288)
holds `checked_utc`, the time of the Front step that read the request. Port 4.10 (line 504) removes keysync's
`started_utc` and `ended_utc` and reads the head instead, and port 2.1 (line 104) copies `signin.fetch_status` into
`outside.status`; host 12 H10 (line 2228) still promises the times. The two files disagree on the payload a sync
copy folds.

Resolution: `host.md` 3.7 drops `started_utc`, `ended_utc` and `fetched_utc` (the head carries them) and 3.2 drops
`checked_utc` or states it is data distinct from the step time; host 2228 follows. `port.md` 2.1 says
`outside.status` takes the fetch times from the head.

### 5. major: host's tasks name "runtime" as a dependency, and phase 1 never runs four agents

Host 10 (lines 2089–2098) gives T530a "runtime T510s" and T530b–T534d "runtime"; the drivers and modules give only
host tasks. The real needs are specific: catalogs need T511, T512 and T522 (evlock); every module test needs T521;
`lib/drv/loop` and every driver need T519b; T561 `hostsim` needs T513 and T519b; T562a–T565 need T526–T528 (the
demo systems they grow). Port 11 (line 768) says "RT" for all of phase 1. Meanwhile runtime 13 runs at
most three tasks and usually one (lines 4044, rounds 2–6 and 9–14), so with phase 2 waiting on "runtime" the
four-agent pool idles for most of phase 1.

Resolution: `host.md` 10 replaces "runtime" with task ids, and states that T535–T539, T540a–f and T542 (formats
and views with no catalog dependency) may start once T510 merges, filling the free slots of runtime rounds 2–14.
`port.md` 11 replaces "RT" with ids (T601a–c: T512, T522; T606a, T607a–b: T514, T520).

### 6. major: T563a and T563c run at once and both edit `systems/demo_tally/counts/catalog`

T563a holds "the `counts` catalog" (host 2133, 255: "grows `systems/demo_tally/counts/catalog`"). T563c
`members` (257) answers `caller.ask` and emits `caller.known`, so the `counts` catalog must list the `caller`
library, a second edit of the same catalog and lock. T563c depends only on T534a (2135), so the two can run at
once on one path.

Resolution: `host.md` 10 gives T563c "T563a" and says T563a lists `call`, `declare` and `caller` in the catalog.

### 7. minor: stale citations

- `host.md` header (line 3) binds "runtime.md section 12 (revision 2)", 0.2 (line 40) "version 3", and 0.2 line
  53, 3.9 (1021), 11.9 (2211), 12 (2227, 2238–2243) call the blob install call and the include lists "what the
  next edit adds". Runtime version 4 has both (lines 1590, 1679; 3276–3279), identical to host 12. Cite version 4.
- `port.md` header binds "runtime.md version 3" and "host.md revision 2"; 12 Q1 (945) and Q2 (946), A.1 blobs
  (961, "the install call is missing"), A.2 H3 and H9 (989, 995, "Not provided"), 4.5 (400, "host 11.5 still has
  a constant path") and the ruling map (1049, "not yet in host.md") are answered by host D33, 11.5 and runtime
  3.10. Delete Q1 and Q2 and the "Not provided" notes.

### 8. minor: `lib/mod/mcpreply` holds `mcpserve.reply`

Runtime 12.1 (line 3935) puts generic modules at `lib/mod/<library>/` named `<library>.<word>`; host 221 and T554
put `mcpserve.reply` at `lib/mod/mcpreply`. Neither file says whether a library holds several modules (host also
has `call.unwrap_1..16` in `lib/mod/call`). Resolution: `runtime.md` 6.3 allows `lib/mod/<library>/<word>` for a
library's second and later modules, and `host.md` moves T554 to `lib/mod/mcpserve/reply` (or keeps the path and
runtime says the directory need not equal the library).

### 9. minor: tasks that must run one at a time are not ordered in the graph

Port 11 says tasks that edit `tools/evscopes.toml` or `apps/club/app` run one at a time, but T605a (797) and T605e
(801) depend on nothing in common and both edit `tools/evscopes.toml`; the same holds for T616c, T634c and T650c on
`apps/club/app`. Resolution: `port.md` 11 adds T605a to T605e's dependencies, and orders T616c → T634c → T650c.

## Short list

- `decisions.md` line 41 says MCP header values are capped at 3,584; host 1.1 (line 124) now says 3,328.
- Port 4.3 names a catalog `venue.people` (subsystem catalog `<system>.<subsystem>`) and a shared module
  `venue.people`; different namespaces in runtime 6.3, but the dump tools (T607b) should name which one they print.
- Host 0.2 line 64 says `evhost_starts` is 0 when not open; runtime line 1778 agrees. Consistent; no change.
- Ruling K, M2, M3, J1 and P Q6 are applied in all files that bind them (host D6, D23, D31, D4, D33; port D28,
  D26, D33, T605c).
- Limits: no module estimate above 1,700 (largest: runtime `evhost` 1,600, port `items` 1,600); no
  subsystem above 20 instances (books 18); no system above 5 subsystems or 8 shared modules (Money 5 and 5).

## Not checked

The full text of runtime 8–11 against host (only the rows host 0.2 cites), the old code facts port cites, and
every function signature in host 4 for more than four parameters (the ones read had four or fewer).

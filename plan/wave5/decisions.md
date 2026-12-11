# Wave 5: decisions taken by the lead

Each entry has the date, the decision and the reason. The owner reviews these; an entry he overturns is
changed here and in the work that followed from it.

## Decided

| Date | Decision | Reason |
|---|---|---|
| 2026-12-02 | The wave is merged into the integration branch `wave5`. `main` is not touched before phase 6 is done and the owner agrees | `main` is what is deployed. The refactor passes through states that must not be deployed |
| 2026-12-02 | Old and new code live side by side until phase 6: new code goes into new modules | Every step can then be proven against the old code, and the tree keeps building and passing |
| 2026-12-02 | The stricter limit table of `plan/wave5.md` section 2 applies to all new code, although the pinned gate still enforces the older, looser one | The owner's limit table of 2026-11-29 is the target; code written to the old limits would have to be rewritten |
| 2026-12-02 | Until the gate can grade this repository, the wiring, catalog lock and border checks are test targets of the product, written so that the gate can take them over | The gate's own plan puts registration and generated code after its parity work; the borders must be enforced now |
| 2026-12-02 | Three independent reviews found the first designs unsafe and inconsistent (11 blockers). The lead's rulings are in `rulings.md`; no implementation starts before a clean consistency pass on the revised designs | The contract header freezes when it merges; errors found later cost a rewrite |
| 2026-12-02 | Events are never read through a typed pointer into byte storage. The fixed part of an event is at most 256 bytes and is copied by `memcpy`; tails are read in place as bytes; state is a typed object declared by the system (`rulings.md` A1, A2) | Typed access to byte storage is undefined C and the pinned compiler has no sanitizer for it. This refines the design's "events are read in place": the large part still is |
| 2026-12-02 | The COMMIT record of a group is written with its own sync, so each group costs two syncs (`rulings.md` C1) | A valid COMMIT then proves its group was durable, which separates a torn tail (cut) from damage (refuse to start). The cost is measured in phase 1 |
| 2026-12-02 | Replies and driver requests are delivered at least once: after a restart the last group's are delivered again, and consumers drop duplicates (`rulings.md` C3) | Otherwise a crash right after the sync loses a reply forever |
| 2026-12-02 | A system may have state that all its subsystems read, built from external events only (`rulings.md` F) | The design names system state next to subsystem state (architecture section 5); month-end and labour checks need it; copies as extra subsystems would break the cap of 5 |
| 2026-12-02 | A clock event is stored every second in each system that asks for it. The conformance check "an idle server appends nothing" becomes "appends nothing but ticks" (`rulings.md` G10) | "Every event is stored"; the six watchers keep working unchanged. Listed below for the owner |
| 2026-12-02 | An application's declaration, composition root and binary live under `apps/<application>/`; systems stay under `systems/` (`rulings.md` G8) | An application is not a system; the old `systems/club` is deleted in phase 6 and must not hold the new binary |
| 2026-12-02 | The lock-growth, lint and border checks are Python scripts the lead runs before every merge (`rulings.md` H1) | A C test cannot read git history or build files, and the product may not add build rules. They go when the gate takes them over |
| 2026-12-02 | The lake writer is a small C program that prints committed records through the runtime's own reader, plus a conversion to Parquet by an existing engine outside the server. No Parquet writer is written by hand | One reader of the file; the lake is lower rigor by the owner's decision |
| 2026-12-02 | The host review found six more blockers (17 in all); its rulings are `rulings.md` section J. Among them: a captured secret is never stored even when capture fails; each secret may be sent only to the hosts named for it; the key store starts empty after every start, as today | Each closes a way a credential could reach the event file or an unauthorised call could pass |
| 2026-12-02 | Every operation of an outside connector is classified (deduplicates by key, can be asked, neither, read only) with a stated handler for an unknown outcome; an operation that can be asked is asked before any repeat (`rulings.md` J10) | Required by section 10 of the design. It changes today's behaviour, where a call in flight at a crash is simply sent again and can create a duplicate |
| 2026-12-02 | A call without a reply after 100 seconds gets a tool result saying the outcome is unknown, not an error after 10 seconds (`rulings.md` J7) | A short timeout answered "failed" for writes that did take effect, and a retry then applied them twice |
| 2026-12-02 | Tool arguments are checked by a pure module of each subsystem, in today's order with today's texts, not by a generic table in the host (`rulings.md` K; design section 12.2 corrected) | Measured: a field table can express 4 of 99 actions. Tool modules therefore split into pure argument and view modules; they do not shrink to rows. The saving is measured in phase 3 on `people` and `reservations` |
| 2026-12-02 | Link-time optimisation stays off for the runtime and for modules | Whole-program optimisation is where code that leans on undefined behaviour gets miscompiled; the runtime is written to need none, and this keeps it so |
| 2026-12-02 | An event that crosses systems keeps the time stamp of its origin; only inputs from drivers are stamped from the clock (`rulings.md` N1) | The owner's rule: the host stamps the first event and the rest follow. A call then carries one time through every system, and payloads need no "when" field |
| 2026-12-02 | **The ported application is estimated at about 80,000 code lines against 70,386 today, about 14% more, host libraries not counted** (`port.md` section 4.6). The plan continues to the phase 3 checkpoint, where it is measured on two subsystems | Catalogs (about 9,800 lines) and per-module glue (about 8,500) outweigh the plumbing that goes away. Both are what the gate's generator is meant to write later. The owner asked for the architecture first; whether the size is acceptable is his call at the checkpoint |
| 2026-12-02 | Raw bytes of the event file never enter an event | The file's random value, which makes a commit marker unforgeable, must stay unknown to clients |
| 2026-12-02 | Exception to "a driver parses nothing": the access check at the edge and the capture of a session secret from an answer run in a driver's call path. They are pure libraries, fuzzed, and judged as libraries (`rulings.md` P) | A credential must be checked and dropped before anything is stored; the design proposed exactly this in section 9.6 |
| 2026-12-02 | The HTTP path stays declared by a row in the endpoint table, although the host designer proposed a constant (`rulings.md` P, Q6 declined) | The owner decided that HTTP endpoints are set up with events, like tools |
| 2026-12-02 | A large answer of an outside service is parsed one slice per second, so a large page takes effect up to 7 seconds later than today | The runtime refuses a chain of events that loops within one step; parsing in bounded steps was ruled (`rulings.md` G11) and the tick is the only safe continuation |
| 2026-12-02 | Step budgets: Front 1 MiB, Outside 2 MiB, Venue 4 MiB, Money 8 MiB; about 83 MiB of free disk are needed to keep taking requests | Computed by the port design from the largest call each system can receive |
| 2026-12-02 | A library copied from the old system may have a differential test and fuzz target that depend on the old module it copies, although `lib` must not depend on `systems`. They are deleted with the old module in phase 6 | They are the strongest proof that the copy behaves like the original, input for input |
| 2026-12-02 | Where a copy receives data in events that the original only received from its own parser, the copy bounds-checks it and so differs from the original on damaged data only (first case: the sign-in key lookup) | Ruling M3: a value used as a size is checked in code. The differential test states the difference |
| 2026-12-02 | A limits checker (`tools/evlimits.py`) measures all new code before every merge. Its first run found 57 violations in six merged modules, 52 of them two-letter names; a fix-up task removes them | Contributors had measured their own code and reported it clean |
| 2026-12-02 | No task touches the deployed server, its log or its credentials. The proof of the data conversion uses generated logs of full size, not production data | The repository is public, and production is not part of this wave |

## Open for the owner

| Date | Question | What continues meanwhile |
|---|---|---|
| 2026-12-02 | The new binary has no `import` command; the converter of phase 5 covers its one use. Agree or keep it? | Everything; removal of old code is phase 6 |
| 2026-12-02 | Changing the idle conformance check to allow stored clock ticks (above) | Everything; the check is only run by the lead |
| 2026-12-02 | Five differences a client could see (`host.md` section 1.1): request bodies capped at 60 KiB instead of 64; the three MCP header values capped at 3,328 bytes together; a call id above 256 bytes refused; an "outcome unknown" answer after 100 seconds without a reply; up to four requests in progress at once. The reviews found none reached by today's clients | Everything |
| 2026-12-02 | An operator change at cut-over: every secret sent to an outside service needs a line naming the hosts it may go to; a secret without one is never sent | Everything; it matters only when the new binary is deployed |
| 2026-12-02 | The extra clock tick the old server pushes right after every writing request is dropped; watchers and connectors react up to one second later | Everything |
| 2026-12-02 | Three defects in TODAY's argument checks, found while the new readers were compared with today's parsers over 828,581 inputs (T540e). The new readers reproduce the first two exactly, as the rule "today's behaviour is the specification" demands: (1) `fiscal_memory` accepts an empty text although its message says "1 to 16"; (2) the bank tool's IBAN check does not apply the 22-character length rule for BG that the invoices tool applies, so a BG account number of a wrong length with a correct checksum is accepted by `bank`; (3) the books tool reads an account id of up to 20 digits into a 32-bit number that wraps silently, so id `4294967297` is read as account 1. For (3) the new reader (T540f) will refuse a number that does not fit instead of wrapping, a deliberate difference. Fix (1) and (2) in the port as well, or keep today's acceptance? | Everything; (1) and (2) kept as today, (3) refused |
| 2026-12-02 | Sign-in, two things today's token check accepts and the copy keeps (T544, compared with today's check over every fixture token, 22 key sets and every single-byte change): a token of the right issuer with an expiry in the far future passes, since no maximum lifetime is checked; and keys stamped in the future by a wrong clock stay fresh for ever, since only a positive age expires them. Add a maximum token lifetime and refuse keys stamped more than a few minutes ahead of the clock, or keep today's rule? | Everything; kept as today |
| 2026-12-02 | For information, three weaknesses of TODAY's credential handling that the new design closes (found while building `lib/drv/secrets`, T547): any adapter can read any key of the credentials file, including another service's; `clubd` never wipes credentials from memory before it exits; a key lookup with a NULL name and a length reaches a comparison on a NULL pointer. The new server binds each secret to its hosts and wipes on every failure and at exit. Nothing to decide unless you want today's server patched before the cut-over. | Everything |
| 2026-12-02 | Whether house style becomes a gate judge or stays a script per repository (`plan/gate-events.md`, section 7) | Everything; it only affects where the check lives |
| 2026-12-02 | Sign-in, two edge differences in the new admission library (`lib/view/caller`, T543), both stricter than today and neither reachable with tokens today's checker produces: in log mode a token whose email claim is the empty string gets "no signed-in caller" (today: "the sign-in email cannot be used here"; the stored event cannot tell an empty claim from a missing one), and in log mode a verdict value the checker never produces is refused (today it would be admitted). Accept? | Everything; both fail closed |
| 2026-12-02 | Sign-in, log mode as it is today and stays: `ACCESS_MODE=log` admits the UNCHECKED email of a forged or expired token, with no reserved-address check. That is what log mode is for (first deployment only); the deployment notes say production runs `enforce`. Should the new server refuse to start in log mode unless a second, explicit setting says so, so that it cannot be left on by accident? | Everything; behaviour kept as today |
| 2026-12-03 | Idle growth (AH3, port.md 4.9 M3b, Q1): ticks about 78 MB a day; connector polls add about 57 MB a day (predicted, `port.md` 4.9 M3b; measured by T677a–c); together about 135 MB, above the checkpoint's 100 MB flag. Options, none in this plan: ticks only while a conversation is open (AH3); longer idle periods for the catalog and calendar pulls; a parse module that keeps a digest per record and emits a put only for a changed one | Everything; the line is replaced by T677a–c's measured figures |
| 2026-12-03 | A slow-reading client can stall the whole host for up to 10 seconds per answer (phase 2 exit review m7, ruling AX8). Today's server serves one connection at a time and stalls the same way. Remove it now (a per-slot overflow, or end such an answer as failed), or keep today's behaviour? | Everything; kept as today |
| 2026-12-03 | Phase 3 checkpoint, flagged (decisions "Phase 3 checkpoint"): (1) writes store 10–20 times today's bytes, `reservations.book` 4,394 against a 4,000 flag; (2) a read stores its reply three times, about 30 KB per list call (predicted 1,500), so the log grows with reads; (3) a verifying replay runs at 117 records a second (today 70,204), `fold_only` at 103,465; (4) 22 writing calls a second on a real file against 347 today, measured with the runner's stored rest ticks, to be measured again without them; (5) idle growth from ticks 90 MB a day measured, about 147 MB with the predicted polls. Options, none in this plan: store a reply once (Front's `http.send` referring to the routed `call.reply` instead of copying it), ticks only while a conversation is open (AH3), a replay that verifies every Nth step | Phase 4 goes ahead on the standing instruction; the figures stand for the owner's call |
| 2026-12-04 | Fuzz runs past the 10-minute standard under machine load, accepted by the lead: `shifts` (T612a: 8 m 49 s locally, 11 m on an earlier run; 16 m 38 s on a loaded farm at T612e) and `contracts` (T613a: 8 to 15 minutes locally, 11 m 26 s final, with nine agents building; the module is at 1,997 of 2,000 lines). Keep them, or have them trimmed (fewer kit inputs, a smaller seed corpus) before the gate runs fuzz in CI? | Everything; each fuzz passes clean |

## Known limits found while building

| Date | Limit | What is done about it |
|---|---|---|
| 2026-12-02 | Raw event file: if the 40 bytes of the last group's COMMIT record are damaged on disk, that group cannot be told from a torn tail and is cut at the next open, although it was acknowledged. Damage anywhere else is detected and refuses the open (found by the implementer of `lib/rt/rawfile`) | Recorded. A second copy of the COMMIT, or a committed-up-to mark in another place, would close it; the runtime designer is asked for a proposal before the file format is used for real data |
| 2026-12-02 | Catalogs: a reserved field declared with a range that starts above zero makes every event of that entry fail the value check, and nothing refuses such a declaration (found by the implementer of `lib/rt/evcat`) | Closed: `tools/evlock.py lint` refuses any range on a reserved field (`row-reserved-range`) |
| 2026-12-02 | Plan builder: a selector's initial content that overlaps another instance's state, or its own, is not refused; the state-sharing check compares states only (found by the implementer of `lib/rt/evplan`) | Recorded; the check is extended to initial content in a follow-up of the plan builder before the host core is built on it |
| 2026-12-02 | Links: when a new build removes a route, events that route had not yet delivered are dropped without a finding; and the model cursor that proves exactly-once delivery uses the same route lookup as the host, so a fault there would hide itself (found by the implementer of `lib/rt/evlink`) | Recorded; the runtime designer is asked whether an open with undelivered events on a removed route must be refused, and the exit check of phase 1 compares delivery against an independent count |
| 2026-12-02 | Inbox: if its own storage is damaged, taking an input drops everything waiting; an input the host has taken cannot be put back if its step then cannot be written (found by the implementer of `lib/rt/evinbox`) | Recorded; the host core treats both as damage and stops, and its brief requires tests for them |
| 2026-12-02 | Step engine in production (state check off): a module that writes outside its reservation, its scratch or into the plan through a cast is not detected, only visible as a difference in a verification replay. No stray byte can enter a record, because a reservation is zeroed when it is made | Accepted and stated in the design; every such write is refused in tests, where the check is on |
| 2026-12-02 | Machine: an idle Buck2 daemon stays in every task worktree and holds about 600 MB of the 20 GB all agents share; twenty of them stalled both sessions | Workers stop their daemon as their last step; the lead stops it and removes the worktree at merge |
| 2026-12-02 | Today's sign-in key code reports success together with a bad answer when its work memory is too small, and accepts an issuer address with an empty label (found by the implementer of `lib/fmt/keyset`) | Carried over unchanged, as every known defect of the old code; listed for `port.md` |

## Corrections waiting for the next design pass

Found by implementers on 2026-12-02; none changes merged code. The host designer applies them in its next pass.

- `host.md` 4.7: the fenced block of `declare.h` leaves out the include guard, the includes and
  `enum { DECLARE_READ_ONLY = 1, DECLARE_DESTRUCTIVE = 2, DECLARE_IDEMPOTENT = 4 }`, which the prose names; the merged
  header has them (T542). The block should hold the whole header, as every other block does.
- `host.md` 3.4: today's largest tool title is 46 bytes, not 35 (cap 128); the reason given for `ENDPOINTS_LIST_MAX`
  still speaks of a 131,072-byte body, which is 262,144 since the eighth pass.
- `host.md` 11.5 says Front's table declares "old names", but no row type exists for them; old tool names already
  reach clients through the action's `tool` field (T542). Remove the sentence or add the row.
- `host.md` 4.7: a `declare.row` tail cannot reach 32,768 bytes within its field caps, so the limit is a compile-time
  assertion in the merged code, not a result code.
- `host.md` 4.10: a call to a server without families is `MCPWRAP_FAILED` (the reply names only a family and an
  action); `mcpserve` always builds families, so the case is unreachable in the application. The answer pass needs
  its own arena: a client id with escaped control characters makes the rebuilt request longer than the client's.
  At the 1 MiB arena this cannot fail; the section should state the bound (T539).

## Gaps in the test bench (T521), for the runtime designer

The bench `lib/rt/evtest` is merged as section 3.12 gives it. Its implementer and the lead's reading found what a
module author cannot do with it yet. None blocks the demo application; each needs a change to a fixed header, so
the runtime designer decides before phase 3:

- No blob window: a handler that reads a blob (`ev_view_blob`) cannot be tested on the bench.
- After `EVTEST_REFUSED` the refusal's emit kind and instance are not reported, only the reason.
- A handler that wrote state illegally is refused, but the bench has no file to refold from, so the written bytes
  stay; a test must not go on using that bench (the README says so; the header does not enforce it).
- `EVTEST_OUTPUT` and `EVTEST_MEMORY` cannot be returned by `evtest_deliver` through the public header: the engine's
  own checks come first. They stay as defensive results, tested through the internal functions.
- Convenience only: folding a delivery's outputs back in, and delivering one event to every handling instance,
  are loops each test writes itself.

## Defects found by the lead's reading at merge

- **T524, the demo counter (2026-12-02).** The handler added to a total read from state without checking it; a
  stored `counts.added` may carry any 64-bit total, so the sum could overflow (undefined behaviour). The defect was
  in the design's own listing (runtime.md 4.2) and the module's fuzz target did not find it, because it preset
  totals at the declared limits instead of folding stored records. Proven under the sanitizers before the fix
  (`signed integer overflow: 9223372036854775807 + 1`), fixed in T524b, rule recorded as ruling T1, and every later
  module brief carries the rule and the fuzz requirement (fold stored extremes first, then deliver).
- Nit left in place: the counter's fuzz model computes its expected sum with a 128-bit integer, a compiler
  extension. It is test code and correct; later briefs ask for standard C in models.

## Corrections from T541b (rows), for the next host design pass

- `host.md` 4.6 says tag 7 (`SPACED`) reproduces "the copies" of `resvtool_put_value`. Measured: `postool` and
  `caltool` also turn 0x7F into a space, and `shifttool` writes `?` where the others write a space. Tag 7
  reproduces `resvtool` only; the other three need their texts split into cells by hand, or one more cell kind.
  The designer decides which before those tools are ported (phase 4).
- The figure 268,816 bytes in the T541b row could not be reproduced; the two budget scenarios compare 192,452
  bytes of text (256,076 tail bytes), which is what the test pins.
- The aligned-line example uses a fixed column 45; today's `closetool` bytes need `rows_column(builder) + 10`.
- Choices the implementer made where 4.6 was silent, to be written into the section: a cell that does not fit
  still counts in `shown` and `column`; `rows_restore` in a flat builder restores to 6 plus the mark's `shown`;
  a pad above 65,535 spaces sets `overflow`; the counting pass measures with capacity 2^32-1.

## Choices made in `lib/view/caller` (T543), for the host designer to write into 4.8

Each was checked against today's code over 88,674 combinations (comparison test not committed: the border check
forbids a `lib/view` test from depending on `systems/club`). Reason 0 gives the "no people list" text and reasons 4
to 255 the "could not be added" text; `FORGED` carries no text (today answers a bare 403); the check block must
have `present` 1; a stored class that differs from the verdict's class is "cannot check" in enforce mode and "no
caller" in log mode; a reader token without a usable service email is "service token is not allowed"; an
unreadable service email is "cannot check"; `caller_name` appends to its buffer; two empty emails compare equal as
in `people_email_equal`, so `lib/mod/caller` must refuse an empty email itself, as today's people lookup does
(T-task for `lib/mod/caller`: a test under the name `an_empty_email_is_never_admitted`); the reserved-address check
ignores ASCII case on both sides (today lowercases only the request's side).

## Notes from T544 (edge token check), for the host designer

Rulings U1 to U4 are to be written into `host.md` 4.5, 4.13, D25 and the T559 row. The stored issuer is compared
byte for byte with the host `keyset_issuer_host` takes from the configured issuer (lower case only, no folding, as
today's `keysync`). Keys fetched in the future are trusted, as today. Today's README says the scratch is zeroed
from the clock check on; today's code leaves it untouched when the clock is unknown; the copy behaves like the
code. The unchecked email claim of log mode is extracted by the edge (T545), not by the check.

## Known limit of the host core as specified (T519b)

An input pushed during redelivery at open (a driver's "unknown outcome" for an effect request delivered again) is
lost if the process dies after the start group commits and before the input's group commits: the start group is
then the last step group and nothing is redelivered. Pinned by the test
`crash_after_the_start_group_loses_a_pushed_unknown_outcome`. The runtime designer decides between closing it in
the open sequence and stating it as a limit that every module waiting for a driver covers with a deadline. An
independent review of `lib/rt/evhost` (Opus, read-only) runs before the phase 1 exit check.

## Notes from T520 (replay), for the runtime designer

Merged as built. 10.2's "every following stored record of the same system and group" does not say what happens
when another system's record comes between them: the folded step ends at the first record that does not
qualify, so a later output of that system in the same group is ORPHAN (a host always writes a step's records
together, so this differs only on an edited file). 3.11 says `fold_only` "checks no link" where 10.2 says recovery
mode still checks identities and IMPORT order; the code follows 10.2. The handle's `refused` field also marks
"folding the step of a removed route", because the fixed header has no field of its own for it: give it one at
the next revision of 3.11. Replay's limit, stated in 10.2: it proves that the stored outputs follow from the
stored inputs under this build, not that the inputs are what the drivers received.

## Notes from T540f (reference readers), for the host designer

`args_ref` is declared in `argpick.h` (the merged `args.h` is frozen). Word and key tables are `const args_keys *`
inside each reader's value, at most 255 words. Rule 61 hands out one record per call, to keep today's order of
checks. Rule 51 takes strings only, as today (4.9's "Two JSON types" lists it as string or number). Category ids
are encoded as 2^32 + key. A full arena fails with no text, as the args library does. `arguments.md` gives the
books payee range as 1..1000000000 where the 9-digit cap makes it 1..999999999. The comparison with today's
parsers (about 104,000 generated cases over the 20 readers, both modes, not committed) differs in 22 cases, all
of them the ruled books-account wrap. Defects of today's code that are kept: the books payee maximum can never be
reached; month-end sends `"0"` and `"0007"` to the label lookup; a month-end device with an empty label matches `""`.

## Defects in the DESIGN of the driver loop, found by its implementer (T546)

The loop is merged as section 4.1 of `host.md` gives it; each of these is the design's behaviour, shown by a test
or a code path, and goes to the host designer as follow-up T546b:

1. The low-space alert can never fire: once every driver holds its input, the host answers idle before it checks
   free space, so nobody is told the disk is full.
2. Ticks stall for as long as load lasts: drivers push before the clock does, and one held tick blocks every
   system's ticks, so no deadline fires while requests arrive faster than they are answered. Ruling V1 depends
   on deadlines, so this must be closed before any module relies on them.
3. The loop can spin: a delivery that pushes an input whose step emits the same outlet again never lets the host
   go idle, so no other driver gets a turn and no tick is pushed.
4. Missed seconds are not specified (D18): as built, one tick per elapsed second until the inbox is full, then a
   count in the held tick; today's server pushes a single tick after a stall.

## For the next host design pass: `evhost_space_read` (runtime.md 3.10, T519d)

The runtime's text wins where `host.md` 4.1 differs: a NULL `space` is not zeroed (it cannot be); a push is `FULL`
for space only after the kind and payload checks; during redelivery the accessor returns the reading taken at
open; 7.2's `<F>` collides with the floor `F` of runtime.md 8.7 and needs another letter.

## Phase 1 exit (2026-12-02)

The exit check `apps/demo/exit` (T529) is merged: 50 tests in 36 targets, 13 of them negative tests that show a
check can fail; every target under 5 s in both modes; whole tree 1,128 result files and 10,461 tests per mode,
merge check 5 of 5. Every guarantee of section 11 held on the merged runtime. Measured on this machine (NVMe,
xfs, under `/data`, load 12 to 18): about 8,000 instructions per stored record, linear; 17,575 records per second
with groups of 64 steps and 157 per second with one step per group (two syncs of about 2.4 ms each per group);
a refold costs about 2.1 ms per MiB of file.

One test of section 11 could not pass as worded, and the runtime is right: with the `roll.present` route removed
the demo has an input nothing routes, so replay refuses the application before it reads the file. The check pins
that refusal and passes on the nearest valid variant. The runtime designer corrects section 11's wording.

Follow-ups of phase 1, none of which blocks phase 2: T519c (inbox soundness, the host review's test gaps;
running), T519d (`evhost_space_read`), T520b (replay's field), T529b (the exit check gains: the removed route with
pending records of T518b; two crashes in one scenario and a crash during reopen and redelivery; a record and a
COMMIT damaged in the middle of the file; a real lock adapter when one exists), and a system number for the
bench (the kit's `ev_view_system` is always 1, while a host gives the system's index plus 1: T521d, for the
runtime designer).

## Notes from T545 (the edge), for the host designer

Merged as built; compared with today's server over 1,744 requests (not committed): only the stated differences 1
and 2 appear at the edge, 3 to 5 lie behind it. Contract issue: `http.received` stores only the lengths of the MCP
header values, so a header that is present and empty reads as absent, and `mcpwrap_answer` needs presence: decide
(a presence bit in the record, or state that empty equals absent and show today's server agrees). Choices: a
`mode` other than 2 counts as enforce; an internal failure writes a 500 refusal with a zero check block; the
frame is untouched on NEED_MORE; missing keys give verdict 1 where today gives 9 (both uncheckable); an empty
log-mode `email` claim becomes no claim. Today's path never checks the endpoint row's `serve` value.

## Fuzz targets are not part of the merge verification

The whole-tree build runs tests, not fuzz targets. T521c found the merged `evtest_fuzz` crashing on the merged
tree: its fixture wrote up to 64 KB past a 4 KB area after a later change. Fixed there. Since then a sweep of
every fuzz target of the wave runs on `wave5` (first sweep 2026-12-02, task FZ1), and is repeated before every
phase exit.

## Notes from T547 (the secrets holder), for the host designer

The 4.4 block of `secrets.h` is an excerpt (no include guard, no includes, no definition of the store type); the
merged header adds them around the unchanged block: make the block the whole header. Choices where 4.4 was
silent: on success `secrets_load` appends one line per short secret that has a host line to `why`, in file order;
captured secrets are never evicted (a ninth new name and host is `SECRETS_E_FULL`; the same name and host
replaces after zeroing); a capture refuses empty hosts, hosts over 253 bytes and hosts with a byte outside 0x21
to 0x7E; every load first wipes the whole store, captured values included, and wipes again on any failure;
`secrets_take` refuses a value that lies inside the store, so a stored secret cannot be re-bound to another host
through the library; wipes are a store loop through a volatile pointer. What the library cannot enforce, for 4.3
and the root: the HTTPS driver must ask with the host it actually connects to; nobody may copy a secret out of
its span; views do not survive a take, a load or a forget; the root calls `secrets_forget` at exit. Not tested: a
read that fails partway, which the simulated file system cannot produce.

## The lock growth check now runs against the previous tip of `wave5` too

`tools/wave5-check.sh origin/main` cannot see a change to a catalog entry that was merged earlier in this wave:
`main` has none of the wave's lock files, so "a lock only grows" was checked against nothing. Found at T531b,
whose ruled change of `http.received` (Z1) passed the check silently. Since then the lead also runs
`tools/wave5-check.sh HEAD~1` after every merge: its growth check must report no finding, or only the lines a
ruling names. Checked back over the wave's history (every fourth merge as base, the current locks compared with
each): the only entries that changed after they were merged are `http.received` in `lib/mod/http/catalog` and its
line in Front's catalog, both by ruling Z1.

## Notes from T538h (the secret index), for the host designer

Merged as built; the index equals the merged shared-run rule (an independent quadratic search as the oracle in
its fuzz target; nine mutations of the windows, the streams and the case folding each fail directed tests and the
fuzz). Measured at the caps: 2.9 million key comparisons to build, 33.7 per stored byte to search a 1 MiB text
with escapes (0.12 s), under 1 ms to wipe. **`lib/fmt/cred` is at 1,968 of 2,000 code lines**: nothing more can be
added to it; the next addition splits the package (the index and its window code are the natural part to move).
Choices where 4.11 was silent: a lone surrogate escape is kept as written; a malformed escape keeps its backslash
as an ordinary byte; an unsealed, failed or NULL index answers "found" (fail closed), even for an empty text;
`cred_fill_forms` with NULL forms is `CRED_MALFORMED`. Stated and pinned by tests as what the search does not
find: a secret returned in pieces each below the minimum, and a secret echoed in an encoding other than JSON
escapes and hex case (HTML entities, for example).

## Notes from T514b (a cut never destroys bytes), for the runtime designer

Merged as built. To write into 8.4b: the `UNSAVED` mapping and the report's `saved` and `saved_at` live in
`evhost_recover.c`, where `rawfile_open` is called; the cut bytes are the ones the walk already holds (no second
read); a side file that would end exactly at the limit is allowed; `saved_at` is the side file's size found
before the append. Two corrections: step 5 says a failed truncate poisons "as today", but today's open did not
poison; the merged code poisons, as the step says. A reader of the side file must scan for the next `rawcut01`
from the NEXT BYTE after a torn head, not 8 bytes on: after a head append torn at 1 to 7 bytes, the next open
appends a whole record that an 8-byte stride never finds. The reader in the tests (`rawfile_side.c`) does it
right; when an operator tool is written it follows that reader. Stated weak points: a payload can carry bytes
that look like a side record (an operator tool trusts only records whose offsets and header CRC fit the event
file), and an event file named `x` beside one named `x.cut` would collide (the root never names a file so).
New space figures: demo F 198,880, S 338,184, P 403,720.

## Notes from T558 (`lib/mod/call`): a gap in the border check, and three design points

**Fifteen of the sixteen descriptors escape the glue check.** `tools/evborders.py` takes exactly one file per
package as glue (`src/<name>_glue.c`) and checks its shape against section 5.2 (one descriptor, one handler
table, one slot table), so that a generator can later produce it. The design needs sixteen modules
(`call.unwrap_1` to `call.unwrap_16`, one per envelope kind, since a handler's kind is fixed in its descriptor).
The implementer put unwrap 1 in the glue file and the other fifteen descriptors, with their own copies of the
thunks, as data in `src/call_modules.c`, which the check does not read. The module works and is tested; the
check is blind to most of it. Follow-up for the runtime designer (the border check is section 7.4 of
`runtime.md`): either the check learns a numbered family of descriptors in one package (`src/<name>_glue_<n>.c`
or a declared family in one glue file), or handlers gain an open slot for their input kind so that one module can
be instantiated sixteen times; then task T558b moves the fifteen into checked glue. Until then the sixteen
symbols are `call_module` (unwrap 1) and `call_unwrap_N_module` (2 to 16).

For the host designer: the starts rule is implemented as equality (an envelope whose start differs from the
instance's is dropped, a newer one too; before any start only 0 matches), where section 2 says "the instance's"
and D5 and D27 say "older": make them agree; D31's "out-of-range values are counted in the module's state" is
not implemented (a fold cannot see the handler's decision, AD1): say where such a count lives or drop it; an
envelope with a ticket out of range, a caller outside 1 to 3 or non-zero reserved bytes is dropped, since
forwarding it would get the step refused, and Front then answers at its deadline: say whether that is wanted or
Front should be told at once.

## Notes from T549 (the socket driver), for the host designer

Merged as built; `socket.h` identical to 4.2; compared with today's server over 31 cases at every split point
(not committed): the only differences are the stated ones (413 for 400, 431 for 200). Two defects to decide:
a client that half-closes while it waits for its answer, or a socket with unread bytes while an input is held,
makes the listener's wait return at once, so the loop turns without sleeping for up to 110 seconds (correct
answers, a busy processor): the fix needs a wait in `lib/io/posix_listen` that ignores a readable socket the
driver will not read now (follow-up task, with its test on the simulated listener). And a part sent after `last`
brings a second `http.closed` (UNKNOWN) for the same request, as 4.2's rule reads; decide whether a request gets
at most one `http.closed` (then a late part is dropped and counted) and correct the rule. Choices written into
the code: UNKNOWN only for a `last` part; close notices held while an input is held; a request that fails before
a whole frame is closed silently, as today. The build farm did not start its fuzz run in 15 minutes; the run was
done locally (200,000 inputs, 431 s, clean).

## Notes from T556 (the endpoint table), for the host designer

Merged as built on the one-selector design; the fold never reads the view. To decide and write into 3.4:
- **A tool name can be taken by the wrong subsystem.** Whoever declares a tool name first owns it; the rightful
  owner then gets `NAME_TAKEN` every time, and an action that names that tool sends calls to the wrong
  subsystem. All subsystems are our own code and their tables are constants, so this is a mis-declaration, not an
  attack; it must be impossible to ship: a start-up check of the root (or a wiring test of the application) that
  the declared tables of all systems name every tool once, with a finding of its own.
- A row whose address, kind or row number is out of range gets no verdict at all (the verdict's fields cannot hold
  those values), so its declarer waits for its 60 seconds and declares again, for ever: say that this is the
  wanted behaviour for a defect, or give such rows a verdict the fields can hold.
- An endpoint can be replaced but never removed (an empty path is `MALFORMED`): say whether that is intended.
- Choices: a row is retired by an empty key name and its strings are dropped; freed text bytes are zeroed;
  `generation` and `ignored` saturate; `tool_count` includes retired slots; rule 5 compares the endpoint hash
  including the order byte, so a row that changes only the order raises `generation` with no visible change;
  when `own` and the plan's system number disagree the module uses `own` only.
- A fully checked step costs about 2.5 ms because the state check digests the whole 552,120-byte state: that is
  the cost of `check_states` on a large state, in tests only; say so where the budgets are.

## Resumed after a stop (2026-12-03)

The lead session and its four agents stopped at 02:25 on 2026-12-03 on the account's usage limit. Nothing merged
was lost; the running tasks were recovered from their worktrees and restarted (T560b, T555, T552), T516c was
reviewed and merged by the lead, and T525c started after it.

## Notes from T516c (wiring checks for refusal handlers and own forwarded records)

Merged as the row gives it: findings 13, 21 and 24 loosened exactly as stated; 15 tests added, none removed; the
demo's plan sizes and bounds unchanged (both refusal bounds still 96). The question the brief asked, whether a
refusal of a refusal's step can cascade without bound: not within a step, since kind 0 is never emitted (finding
13), so it has no edge into it in the plan and cannot be on a cascade cycle; across steps, a module that answers a
refusal by forwarding again could ping-pong between systems, exactly as any two modules forwarding to each other
could; rule T3 (a conversation always completes) and T4 (a reply is answered once) are what forbid it, and the
desk answers outcome 6 and forwards nothing.

## A test near its time budget fails the whole-tree run under load

`lib/mod/call`'s `every_number_system_and_base_unwraps_only_its_own_address` took 4.6 s under the sanitizers on a
lightly loaded machine and timed out at 10 s in the whole-tree run after T516c (the failing result is cached, so
a re-run does not help). Split into four tests of four unwrap numbers each, every one of the 84,480 checks kept
(03e641f). Briefs keep asking for every test target under 5 s in the sanitizer build; a test case near that
budget is a defect of the test, not a flake.

## For the owner: stored clock ticks on an idle server (ruling AH3)

The port design counts 15 tick bindings across the four systems, one stored `clock.tick` per binding per second:
about 78 MB a day, some 28 GB a year, on a server that does nothing. It follows from "every event is stored" (G10)
and is measured in phase 3. Option, not taken unless you choose it: a system asks for ticks only while it has a
conversation or deadline open, which would make an idle server store nearly nothing.

## Notes from T560b (the queue follows its own records), for the host designer

Merged as built (8e20adf): 1,256 result files and 11,236 tests per mode. All five mutations fail directed tests and
the fuzz (the "already answered" guard needed a new directed test, `a_reply_to_a_go_marked_for_repeat_is_a_stray`).
Fuzz 200,000 runs in 406 s locally. The three T560 sequences: no answer is gone (a want whose own step was refused
was never stored, so nothing is owed); two answers only by folding forged stored records (T1); a deadline that never
fires only without ticks. For 3.8: a repeat with `retry_after_s` holds the CALL (`hold_s`), not the service; the
effect is the same since that call is always its service's oldest. 3.8 should say how a done finds its call: by
call, service, operation and attempts; a `LIMITED` done with attempts 0 closes nothing.

## T530c merged (9195adf)

`io.blob_stored` gains `outcome` (3.2). The growth check against the previous tip reports exactly the two lines the
row names (`3 io.blob_stored` in `io.lock`, `4 io.blob_stored` in Front's `mcp.lock`), as ruled; no other entry
moved. 1,256 result files and 11,237 tests per mode.

## Notes from T555 (the caller directory), for the host and port designers

Merged as built. One entry per email, held by the last person announced; a known with person 0, an empty email or
one over 64 bytes is ignored and counted; nobody is evicted when full (256); `rt.started` empties the directory,
counters included. Mutations (empty-email guard, holder replacement, count bound) each fail directed tests and the
fuzz; fuzz 200,000 runs in 249 s locally after a per-input reset (one start in four is stepped, so the start path
still runs; capacity is still reached). Differences from today: no shape check of the email (today's `people`
checks it before announcing); a gone person's entry is deleted, not kept inactive; with two people on one email
the last announced wins where today the lowest id does. **Duty for the port of `people` (T603a):** `people` never
announces an email held by another active person (today's `EMAIL_TAKEN`) and never announces an empty or invalid
email for a person who has one: otherwise `known(A,e) known(B,e) gone(B)` leaves `e` finding nobody, and an
invalid re-announcement leaves the old email. Name a test for each in the T603 rows.

## Notes from T525c (the desk), for the runtime designer

Merged as built (93101f8) under ruling AG1: 1,265 result files and 11,322 tests per mode, exit check passes. The
worked example now takes a request only from its own records (forwarded by `desk.waiting`, answered by
`desk.answer`), remembers a forward by folding its own `counts.add`, and answers a refusal routed back from tally
with outcome 6 exactly once. Mutations (the answered check, matching `seq - 1`, the ask's fold marking again) each
fail directed tests and the fuzz; fuzz 200,000 runs in 438 s locally. For 4.6 and the row: three merged tests were
renamed because their names stated the opposite of what AE1 makes true (`a_request_answered_but_never_forwarded_is_a_duplicate`,
`selector_sizes_are_2120_and_128`, and the two the row named); `kiosk_plan_test.c` needed a change.

## Notes from T545b (header presence at the edge)

Merged as built (a7daec6). The bit of each MCP header line in `http_received.headers` is set exactly when the line
is present, an empty value included. 720 new comparison cases with today's server (480 with an empty line), all
equal; built from lengths only, as before the task, 276 of them differ, so the cases catch the old defect. The
comparison stands `mcpwrap_route` in for `mcpserve`, which T553 builds; its harness stays in the task's scratch
directory. Repeated lines: the first counts, names in any case, blanks trimmed to empty, as `httpsrv_header` does.

## Notes from T559 (sign-in) and the scope edit

T559 merged as built (78e60b1): 1,272 result files and 11,378 tests per mode. Eight guard mutations each fail a
directed test; the fuzz catches seven (the 60-second clamp of the limiter window is reachable only by a preset).
Choices: a `signin.issuer` naming another issuer empties the key store; `rt.started` resets the limiter, as a
restart did; the log line keeps today's text with `starts` 0. Ruling U3's test name
`keys_of_unknown_time_are_never_trusted` is superseded by AF1: keys fetched at an unknown wall time still get a
known age; keys of unknown AGE (after a start) are not trusted, tested in T544b as `keys_of_unknown_age_are_never_trusted`.

The scope file gained the club application and the port's limits paths (9f7ddb4, ruling AI2, `port.md` 4.8):
0 findings before any club package exists.

## Notes from T548b (the blob driver), for the host designer

Merged as built (2437706). Every failure that was silent is now answered once with its outcome (REFUSED, LIMIT,
DISK), the stream then ends, so nothing is answered twice; a crash before the directory sync answers DISK, after it
OK. Seven guard mutations each fail directed tests and the fuzz. The assertion `BLOBS_WINDOWS >= EVSTEP_BLOB_WINDOWS`
lives in a test, since a driver may not depend on `lib/rt/evstep` (accepted). A part past index 0 for a stream
that is not open stays silent; a failed put pushes nothing and its caller answers its own record; `idle_ms` gives
the time until the oldest open stream is due.

## Notes from T552 (HTTP routing)

Merged as built (ruling AK1). Compared with today's bytes over 8,904 cases per mode: 48 differ, exactly the two
stated caps (413 past 61,440 body bytes, 431 past 3,328 header bytes), the only things a stranger learns that
today's server does not tell. Fuzz 200,000 runs in 66 s locally after the slow kit path was taken by one input in
sixteen (chosen by a hash of the input); the build farm never finished a fuzz run.

## Notes from T544b (the token check reads the key age)

Merged as built (b3c05cd). Keys are trusted only when the store holds 1 to 4 keys, `age_known` is 1 and `age_s` is
below 86,400; `fetched_utc` is no longer read. Compared with today's check over 118 cases in both modes: the only
differences are U4's and AG4's (age exactly 86,400 is refused). Changed on purpose: a fetch time of 0 or below
with a known age is now trusted (AF1). In the closed test, any change of `age_known` must refuse, and a change of
`age_s` passes exactly when the new age stays below 86,400.

## Notes from T600e (the parity key fixture)

Merged (c23c5de): two public JWKS (the second key's is never served), 41 pre-signed tokens over 23 invented emails,
including every odd token of ruling AJ1; both private keys were generated outside the worktree and deleted, and
the lead checked that the committed key files hold only `n` and `e`. The case clock is 1,700,000,000 to
1,900,000,000 (valid tokens 1,600,000,000 to 2,000,000,000): T600b and T600c keep their simulated clocks inside it.
The tokens' outcomes in the README are stated from reading the check's rules; T600b proves them by signing callers
in on the old server.

## Notes from T606a (the converter frame), for the port designer

Merged as built (f8c31c3). Choices to write into 7.1 and 7.2: the output is written as `<name>.part<k>` and moved
into place by a `convert_mover` the binary supplies (kfs has no rename); an existing output is refused, never
replaced; a failed run leaves its temporary file for the operator (deliberately: nothing is deleted
automatically); one old group becomes one new group, a run with no group may be split where a group would
overflow, a call group too large stops with FULL, deliveries go into the next group; `imported_call` is written
per system before that system's first event of a call; every old kind needs exactly one mapping, checked before
anything is written; a strict replay must answer SAME before the move. Not provable until mappings exist: the
value check of a delivery on its own (it shares its origin's entry).

## Notes from T607a (the old state dumps), for the port designer

Merged (791495b). The dump opens a hub on `app_modules` (from `systems/club/root/app/src/registry.h`)
and replays with `dlog_open` and `hub_replay`, never `app_open` (it needs credentials); the old log is never written
(truncate, append and remove are overridden; a torn tail is cut in memory). The line format is in its README:
keys in fixed order, hex ids, `\xNN` escapes, lines sorted by key; the new dump (T607b) copies it exactly. A
reservation with a waiting change prints the texts `resv_view_text` returns. Not yet run on a full-size log.

## Notes from T553 (MCP serving)

Merged as built (7f20a98), rulings AL1 to AL4. Compared with today's `route_request` over 20,664 cases: 20,124
answers byte-identical, 432 envelopes with today's arguments, 108 differences all from one tool the bench leaves
unbound on purpose (internal-failure answer). Four guard mutations each fail directed tests and the fuzz. The fuzz
folds records to build state and runs a handler on one input in eight (a fully checked step digests about 830 KB
of state). The call table holds four calls; `http.closed` removes a call; the largest body is 262,143 bytes as
today. `lib/mod/mcpserve/reply` (T554) copies the documented layout of `mcpserve.calls`, since the borders forbid
including `mcpserve.h`.

## Notes from T550 (the HTTPS driver), for the host designer

Merged as built after a second round: the first fuzz caught 3 of 8 mutations and ran 11 minutes; the lead sent it
back. Now an independent model catches all 8 (the slowest, the plain-field echo check, in 59 s) and 200,000 runs
take 5 min 50 s. Wipes are `memset` through a volatile function pointer; the index is wiped whole with it (what
`cred_index_wipe` does, byte by byte, at a cost of most of the fuzz time). For 4.3: a too-long capture value makes
`cred` refuse the plain fields too; the header has no slot fields for the take time and the kind row (`used` and
`reserved[0]` carry them); the production transport cannot tell a connect failure from a write failure, so any
failure after the connect call began reports `exchanged` 1; a plain number (at most 10 digits) can never match the
12-digit run rule, the check stays.

## Notes from T554 (MCP replies), for the host designer

Merged as built (9a0e388) after ruling AM1 let the border check scope `lib/mod/mcpserve/reply`. Nine guard
mutations: eight fail a directed test and the fuzz, the ninth is a dead duplicate guard (`used == 1` checked twice).
Choices: a reply for a call marked refused is ignored and the next tick answers it with the internal-failure answer;
a stored empty version header gives a bare 500 (no such call can reach a tool today). The bench folds
`mcpserve.calls` by a mirror of `mcpserve.serve`'s fold (it cannot depend on that package): a real serve-plus-reply
run across both modules is proven only in the application tests (T562b, T565), which must include it.

## Notes from T566 (the key fetch), for the host designer

Merged as built (1feb64e) after rulings AM1 and AM2. Glue and state named after the package (`fetch_module`,
`fetch_state`; the scratch keeps `signin_fetch_scratch`). Five guard mutations each fail a directed test and the
fuzz (the start fold clearing `go_seq` first survived both: a test and a fuzz check were added). Fuzz 200,000 runs
in 511 s locally after the bench area went from 256 to 128 KiB. Choices for 4.13: "never fetched" is `fetches == 0`;
a token-triggered fetch may start when `last_call == 0`; the start fold also clears `go_seq`; `fetch_now` always sets
`asked`; an out-of-range ended reason reads as SCHEDULE and a key count above 4 as 0; an unreadable blob is an empty
body (BAD_ANSWER); an issuer is known only if `keyset_issuer_host` accepts it.

## Notes from T551 (the composition root), for the host designer

Merged as built. Seven guard mutations each fail a directed test (start check, `secrets_forget`, unbound outlet,
low-space rate, `exchanged`, option values, reader id); the key store is zero at every one of twelve exits. To write
into 4.12 or correct: `<program> unpoison` is named in the poisoned-file line but not built (a driver may not reach
`lib/rt/rawfile`: say where the operator tool lives); the root sets `reserve_bytes` to D and `refusal_limit` to 8
itself where 4.12 says the template supplies them; the lock is tried once, its deadline ignored; an application
without outcall or blob rows gets an idle stand-in driver; the start runs at most 256 turns or until four exchanges;
a failed name lookup (exchanged 0) is not tested (faking it needs a five-parameter function). The AL1 limit of 13
tool systems is checked by the application's wiring test (T564), not the root.

## Notes from T563a, T563b, T567, T549b

- T563a (c033a7b): the counts catalog grew by kinds 4100 to 4109 (AO3); the three own kinds are internal; AQ1.
- T563b (e96ed03): the view answers any unknown outcome or a text length unlike the tail with the broken answer;
  a view's handler row takes `.least = sizeof(<struct>)` (the merge check refuses a byte-count constant there),
  which every ported view copies.
- T567 (5292762) and AN1: `plis_wait_some`; an empty wait sleeps on the real seam.
- T549b (63a4389): the driver watches the listener only when it may accept and a socket only in a state it reads
  now; seven mutations each fail directed tests (and the fuzz where it reaches them). One `http.closed` per request:
  a late part is dropped and counted in `sock.dropped` (kept across restarts; parts with a bad layout, of another
  start or marked `again` are not counted). Two merged tests renamed because their names became false. Compared with
  today's server over the 31 cases split at every byte (about 210,000 runs a side): only the two stated differences.

## Notes from T521e

- T521e (6f9b5a6): a test kit journal entry is capped by its kind (a preset at `EV_MAX_STATE_BYTES`, an event at
  `EV_MAX_PAYLOAD_BYTES`); large presets refold, start and survive a refused delivery. Reverting the fix fails five
  of seven new tests; the two cap tests pin the refusal, not which check refuses. One test name shortened to fit
  64 characters. AP4's test pinning kiosk's routed refusal bound at 168 was outside its paths: it moves to T564.

## Notes from T600a

- T600a (3a1da90): `tools/parity/case` and `parity_compare`. Where port.md section 6 left a choice: the clock is set by
  `at <s>` or `at +<s>`; `ticks n` moves it n seconds; the crash step is `crash`; `tools/list` and `initialize` take
  an optional credential (`-`, `token:<name>`, `raw:<text>`); `capture NAME <before> <after>` takes the shortest run
  on one line (at most 256 bytes); every step writes one transcript line after a first line `case <id>`; an accepted
  difference is three lines (case, `old`, `new`) and accepts one line. A dump line's selector is its FIRST WORD:
  T607b and the new dumps (T601c and after) must print it so. Open: a call argument cannot start with a space or hold
  a line feed; a call cannot choose the protocol version; files over 8 MB untested.

## Notes from T551b

- T551b (c14d25c): `ROOT_DRIVER_DROP` refuses Front's three socket input kinds, the driven entries (`outcall.request`,
  `io.blob_part`, `io.blob_close`, `io.line`, `http.send`, `http.received`, `rt.step_refused`) and unknown kinds; every
  delivery is counted in `root_memory.dropped`, `again` included. The drop slot sits before the socket slot because
  the loop gives the last driver the wait. The test fixture gained an optional note outlet (`signin.keys_wanted`, off
  by default). The sample's and club's bindings are first exercised by T564 and T565.

## Notes from T605c

- T605c (00fdc00): `front.mcp` is the demo's Front catalog under the club's name (kinds 4096 to 4141 of host 3.9, the
  ten libraries in 7.1's order); its lock differs from the demo's in the first line and the head hash only.

## Notes from T563c

- T563c (f78e692): the counter answers `ask_add` and `ask_show`; `counts_members` is new. `DEMO_PLAN_REFS` rises from
  16 to 19 (the counter's two handler rows and one fold row), although 5.6 says it is untouched: forced by 5.6's own
  rows, accepted; the test `plan_sizes_are_twenty_five_nineteen_and_four` renamed for it. A BROKEN answer carries
  counter, total and amount 0 (its ranges cannot hold the bad value); an `ask_add` amount outside ±1000 answers BROKEN;
  an out-of-range call is dropped with no answer, as `counts.ask` does. Twelve guard mutations each fail a directed
  test and the fuzz. Nothing is wired into the served application yet (T563d, T564).

## Notes from the T522e and T558b batch (AP1)

- T522e and T558b (0bea123), merged as one batch: the merge check reads a numbered glue family `src/<m>_glue_<n>.c`
  (2 to 16, no gap, canonical decimal; member 1 must exist) and reports `declaration-outside-glue`; `lib/mod/call`
  has sixteen checked glue files and `call_modules.c` is gone. Names per AP2 (`call_2_module` to `call_16_module`);
  port.md D48, H2, risk 17, T650b and T676b updated by the lead. A member holding an accessor or emit function is
  both `glue-shape` and `raw-contract-call` (rule 1); a gap is reported once on `src`. No mutation check: behaviour is
  unchanged and the thunks are copies of unwrap 1's; the fuzz ran clean locally (200,000 runs, 346 s).

## Notes from T561

- T561 (a50327d): `lib/sim/hostsim`, 38 tests; six guard mutations each fail a directed test. It found that merged
  `signin.fetch` writes its keys path plain where the HTTPS driver fills a template (AR1, fixed by T566b); the
  key-fetch tests of section 8 and the J1 test move to T561b (AR2). `lib/sim` is outside the limits check; the
  implementer ran `evlimits` on it in a scratch clone: no finding. The test fixture turns `check_states` off (the
  crash-point test took 4.9 s under the sanitizers with it on).

## Notes from T600b

- T600b (277e174): the old runner, the golden files (99 tools, 99 actions; `tools_list.json`, `initialize.json`,
  16 row files) and the phase 3 seed. Like `clubd`, the runner ticks once after start and once after every writing
  call; `at` alone moves the clock without a tick. Requests use the legacy protocol `2025-11-25`, with `action` added to
  family arguments as the conformance script adds it. A call's transcript text is the tool text; `tools/list` and
  `initialize` give the whole body; any other answer `http <status>` and the body. `answer signin keys ...` replaces
  the key fixture for the next fetch; answers for other services stay queued (the old app gets no connector
  credentials: T677a–d need a way to give them). The 128 seeded people fill `PEOPLE_CAP`, so a case signs in only as
  `caller01` to `caller16`. The host check of `is_key_fetch` is untested (the old app makes no other outside call).
  The lead allowed `scripted_exchange` 6 parameters (it implements `app_https_t.exchange`).

## Notes from T605d

- T605d (32fe630): `front_table` in `systems/front/system`: families `people` (order 1) and `reservations` (order 6),
  their ten actions, the server row and the `/mcp` endpoint row, compared with `tools/parity/golden/rows/`. The
  `declare_tables_check` test uses tool-name-only rows from the golden `tool.name` lines (`lib/view/declare:kit` is
  not visible outside its package). `service_email` was left NULL: AS1 corrects it in T605e.

## Notes from T557

- T557 (a2a726b): `declare.rows`. State is the constant `declare.table` and `declare.progress`, one 56-byte record for
  each of 385 places (160 tools, 24 families, 192 actions, 1 server, 8 endpoints). A row is accepted only while the
  current table's hash equals the accepted one, so an accepted row is written and hashed at every tick (well under a
  millisecond); a row is resent on the 61st tick after its send; a refusing or unknown verdict stops resending until
  the next start; `accepted` survives a start, the rest is cleared. The fuzz drives the module through its descriptor
  with a small host of its own (`tests/declare_lite.c`), without the kit's state checks, which made it take 2,862 s;
  now 31 s, and seven guard mutations each crash it and fail a directed test. The round trip with the real
  `endpoints.table` is first exercised in the served application (T564, T565).

## Notes from T601a and T601b (Venue's calendar and people catalogs)

- T601b (4ca7ad6): `venue.people`, scope 2, 19 entries (kinds 8192 to 8210): 11 own, then `clock.tick`, `call.asked`,
  `call.reply`, `declare.row` and `caller.ask`, `known`, `gone`, `refused`. `people_table` holds the four tool rows,
  byte for byte the golden file, with rows exported per AT1. `person` is 1 to 4294967295 in requests and facts,
  unbounded in `rejected` and `answered`; `answered.text_bytes` up to 4,096 (whether that covers T603b's longest
  argument error text is unchecked); `people.imported_call` is internal and recorded only.
- T601a (8e36975): `venue.calendar`, 24 entries: 10 mirror inputs from Outside and 9 facts (external), the internal
  `calendar.answered`, then `clock.tick`, `call.asked`, `call.reply`, `declare.row`. No typed requests (all three
  tools read). Mirror inputs carry no ranges but text lengths, so an old `cal.rejected` answer is not turned into a
  refused step; a nonzero reserved byte is now refused by the layout check where the old reactor answered
  `BAD_TEXT` (internal input, no client sees it). One struct serves several entries of one layout (`evlock` takes no
  type aliases). The entry shapes are first used by T602a, T611a–c and Outside's foreign catalog.

## Notes from T601c

- T601c (1211334): `venue.reservations`, scope 3, 24 entries: 20 own (external: the five website inputs and the six
  outbound facts; internal: `cancelled_at`, `text_set`, `changed_outside`, `rejected`, the four requests and
  `answered`), then `clock.tick`, `call.asked`, `call.reply`, `declare.row`. The five texts of a booking share one
  tail of 1,440 bytes (a `book` request four in 1,312). Mirror inputs keep the old ranges; the request asks accept
  party 0..255 and arrival 0..5999 so the late refusals stay in the handler; `rejected.command` is a new enumeration
  0..8. **For T604a:** `reservations.apply` and `fail` still carry kind (0..4), fields and texts, which the old
  commands required to be zero; the catalog has no "must be zero" rule, so T604a keeps the old `BAD_FIELD` check.

## Notes from T563d

- T563d (85d77e9): `tally_served_system` beside the unchanged `tally_system`; instances in 5.6's order (counter, roll,
  `call.unwrap_2`, `declare.rows`, ask, view, members); `declare.rows` builds its initial table from `counts_ask_rows`
  per AT1 (`the_initial_table_equals_counts_ask_table`). 5.6's `roll` is `roll_module` (instance `roll.call`). Tests
  run in a second bench (`served_bench`), as `tally_bench` is fixed to `tally_system`. Strict mode is first tested
  by T564.

## Notes from T600d

- T600d (7061303): `parity_sweep <list> <dir>` writes one case per action (99) from `tools_list.json`: call shapes,
  the valid call, an unknown key, each required argument missing, every wrong JSON type, empty, blank and bad-escape
  strings, bounds ±1; each signs in as `caller01`; all 99 run to the end on the old runner. An action's arguments
  come from its line of the family description (the schema has no per-action required list). No bound is generated
  for members inside object arguments or for properties of `shifts` and `lines` items. With the phase 3 seed,
  `people.add`'s valid call meets the 128-person cap. Not yet run on the new runner (T600c).

## Notes from T566b

- T566b (0dd4b87): `signin.fetch` writes its keys path as one `LITERAL` template (`cred_put_literal`; `path_bytes` 21
  to 25); `the_request_is_a_get_of_the_certs_path` changes by exactly the 4 header bytes. Dropping the header fails
  both new tests and the changed one. The module's fuzz took 525 s locally, near the 600 s standard: watch it.

## Notes from T562b

- T562b: `front_system` (`demo_front`) with the nine instances of D9; its table exports its rows per AT1. Two
  deviations accepted as AU1 (no `io.blob_stored` input without a subscriber) and AU2 (`step_bytes` 2,097,152: the
  measured `clock.tick` cascade is 1,185,992 bytes, 7.3 predicted 658,712). Serve and reply answer a call, and a
  refusal routed back is answered once, on `evhost` over `simfs` with Front as system 3 and a stand-in system 2.

## Notes from T564

- T564 (7a29371): `demo_served_application`: 11 routes, 8 bindings (kiosk's `desk.answer` on the drop), the table list
  and `demo_served_check`, the template `evhost_config`. Plan sizes: kinds 75 (9 + 18 + 48), instances 18, refs 114.
  `kiosk_routed_refusal_start_bound_is_168` pins AP4's figure. `group_bytes` is 2,097,152, not 5.6's 1 MiB, since
  every `step_bytes` must fit a group and Front's is 2 MiB (AU2); 8 steps a group, window 73,728, block 4,096. The
  check's texts: `tool <name> is declared twice`, `tool <name> does not run from exactly one action`. The root's
  wiring rules are internal to `lib/drv/root`, so the binding test replays them (it can drift; T565 is the real
  check). Open: whether a large HTTPS answer stored as a blob reaches Front (AU1); T561b and T565 test it.

## Notes from T602b

- T602b (5949a89): `venue_people` (selector `venue.people`, type `venue_people_people`, state `venue_people_state`;
  the person number field is `number`). A `people.added` on an existing number replaces name and email (the old fold
  kept the email); unreachable from today's app, which adds at `n_people + 1` only, so accepted; **T606b** converts an
  old `ADDED` and its `EMAIL_SET` so the result is the same. A malformed stored fact counts in `n_rejected` and changes
  nothing else. Exports `venue_people_holder(state, email, except)` for T603a's update rule. Six guard mutations; the
  tail-length guard is reached only by directed tests (the layout check guarantees it for stored input).

## Notes from T561b

- T561b (d9b32f4): hostsim's key-fetch tests (a fetch after every start, `NO_KEYS` until one succeeds, the storm,
  back-off, a 65,450-byte JWKS answered from a blob, a fixture token signing a caller in) and the J1 test. It found
  that a blob-stored answer stops a Front without an `io.blob_stored` input: AU1 withdrawn by AV1, fixed by T560c.
  The storm burst is 16 calls (the simulator's client limit), not 100; the hourly fetch is due 3,600 s after the
  successful fetch ends; start times are counted in Front's tick seconds. Not run: J1 with a people list.

## Notes from T602a

- T602a (c584299): `venue_calendar`, one selector `venue.calendar` (95,312 bytes, the old slice's size), nine fold
  rows. The old `wrong_version` and NULL-argument cases of `cal_fold` have no counterpart (the new head has no
  version). A stored text or tail over its range counts in `n_rejected`; `event_at` and `series_at` past the array
  return NULL. `CLUB_UTC_OFFSET_S` becomes `VENUE_CALENDAR_UTC_OFFSET_S` (7,200; new code may not depend on
  `systems/club`). Five-argument selectors take a `venue_calendar_span` or `venue_calendar_filter`. Nine guard
  mutations each fail a directed test and the fuzz (147 s).

## Notes from T603c

- T603c (ca353f3): `people_view`. A stored answer that makes no sense (a text length unlike the tail, a tool above 3,
  an outcome the tool cannot give, an add with `UNCHANGED` or person 0, reason 0 with an empty tail) gets the old
  tool's "not available" (list) or "not recorded" text with `is_error`; a refusal with reason 0 prints its tail as the
  internal-failure text; a stored count above 128 is clamped; no "more" line (the longest list is about 20 KB, as in
  the old tool). The read of `venue.people` is in the glue file (the border check refuses `ev_view_state` in module
  code). Parity against the old runner is T608a's.

## Notes from T565 (the phase 2 exit tests)

- T565 (d5f2e7d): `apps/demo/root`: `main` is one `root_main` call; all ten exit items of section 9 have tests and
  pass on hostsim (19 targets, slowest 3.2 s under the sanitizers). Clients are 16 per run, so the 5.6 table test
  runs in two passes; the 100 s deadline, day-old keys and key retry use clock stalls (the next tick carries the
  missed seconds). Found and ruled: AW1 (HTTPS line through the root, T550c), AW2 (template memory for replay, T564b),
  AW3 (the `clubd:` prefix), AW4 (replay speed, measured at the checkpoint), AW5 (item 9's capture and Basic cases in
  phase 4). A blob-bound answer that passes the echo check needs T560c (AV1).

## Notes from T560c

- T560c (11bac8b): `outcall.queue` folds `io.blob_stored` (a fold-only slot) into a new selector `outcall.blobs`
  (32 bytes; `outcall_state` 1,656; `outcall.calls` unchanged). A fold cannot see its own system number, so
  `outcall_blobs.system` is set through `initial`: **every system that runs `outcall.queue` gives its initial its own
  system number** (a Front without it counts nothing and does not crash): the club's Front (T605e) and Outside. The
  demo Front declares `io.blob_stored` (seven inputs); `DEMO_SERVED_PLAN_REFS` 114 to 115. The signin fetch bench lists
  `io_blob_stored_entry` (lead's fix, counted growth). Fuzz 460 s; dropping the system or the source filter fails two
  directed tests and the fuzz. hostsim's `j1_front.c` still lacks the input (no blob in J1).

## Notes from T603b

- T603b (731958d): `people_ask`. The internal-failure text is `the list of people is not available` (the old tool's
  failure text before any argument check, for all four tools). Arguments that are not an object go to the broken
  path (host 4.9, 5.1) where the old tool answered `arguments must be an object`; Front never sends one, and the
  sweep's non-object cases check it at parity (T608a). Old cases with no arguments now send `{}`. Broken answers are
  not counted (that needs state). A `call.asked` with an out-of-range fixed part is dropped (AQ1). Not ported here:
  `a_command_that_cannot_be_logged_is_a_tool_error` (the handler and host, accepted difference 1).

## Notes from T564b

- T564b: the demo template's memory is the larger of the host's need (about 2.3 MB) and a replay's (two groups and
  windows, about 4.4 MB); `the_template_memory_fits_a_replay`; T565's kit now replays through `hostsim_replay`
  (`EVREPLAY_SAME` in every kit replay test).

## Notes from T605e

- T605e: the club's Front, `front_system`, system 4 (port.md 4.8), slot 0 `MCPSERVE_ENVELOPE_SLOT_FIRST` bound to
  `call.request_1`, no other slot bound (D45). AT1, AS1 and AV1 applied (`outcall.queue`'s initial holds 4). AU2:
  Front's largest step is `clock.tick` at 1,185,992 bytes, as the demo's, so `step_bytes` is 2,097,152, pinned. The
  table moved to its own BUCK target `table`. The lead fixed `front.mcp`'s include guard (T605c had kept the demo's).

## Notes from T550c

- T550c (c10d2ea): `https_config` takes a sink (`https_sink`, the root's `say` shape); every HTTPS operator line goes
  through it with `error` true and reads `<program>: https: <host>: ...`; a NULL sink writes nothing. The line no
  longer ends in a newline (the sink ends it). `sizeof(https)` grows by two pointers (3,002,360 to 3,002,376, the one
  changed expectation). `https_fuzz` 339 s.

## Notes from TF1

- TF1: `evhost_fuzz` 1,039 s to 216 s (one host open per input, one explicit reopen per input, `check_states` on one
  input in four, delivery checks every fourth run; the end-of-input and at-reopen checks against an independent fold
  remain). Twelve mutants: the new fuzz catches every one the old did and two more (a skipped refold after a refusal,
  a skipped trail digest compare; the old always reopened before comparing, which hid live-state faults). Six survive
  both (the sequence, inbox-on-failure, payload-length and `STARTED`-input checks, the refusal limit and group-steps
  boundaries): guards of damaged files and boundaries the fuzz does not drive. TF2 checked them against the directed
  tests: 5, 10 and 11 already fail directed tests; 7 and 8 (the push checks below the mark) now do, by two added
  tests (`evhost_push_low_test.c`); 6 (taking the inbox entry on failure) is equivalent, since a failed step clears
  the whole inbox.

## Notes from T557b

- T557b: `declare.rows` sends endpoint rows, the server row, then tools, families and actions (AX1); two merged tests
  of the send order change their expected order (names kept). The root's test fixture gains declare and endpoints
  for one test (`fx_use_rows`) and a 64 KB host scratch for every root test.

## Notes from T560d

- T560d (5cf0731): `rt.started` clears every service's hold in `outcall.queue` (AX5; host 3.8 corrected by the lead);
  `a_back_off_is_kept_across_a_restart` gives way to `a_start_clears_every_service_hold`. hostsim's crash test sweeps
  `SIMFS_FAULT_DIE` over the data file's write points until a start survives (20 points); every point ends with keys
  fetched and nothing in flight, at least one with the in-flight fetch ended unknown and fetched again.

## Notes from T603a

- T603a (690cda6): Venue's `people`. A handler runs before its own record is folded, so announcements are decided
  before the fold: `people.added` and `people.email_set` announce when no other active person with a lower number
  holds the email; a known person who loses it gets `caller.gone`; the re-send (64 list positions a batch, `done` at
  the end) checks the folded state. A `caller.ask` that adds a person emits two `caller.known` (one with the ticket's
  `conn`, one announcement with `conn` 0). `people.answered` copies the request's `call` and the update's given flags;
  only `EMAIL_TAKEN` carries a text (the email). Nine guard mutations each fail a directed test and the fuzz (435 s).
  **Not yet checked together:** the answered fields against `people_view` (T603c) and `people_ask` (T603b), and the
  two `caller.known` against `caller.directory`: first in Venue's system (T605b) and the parity cases (T608a).

## Notes from T551c

- T551c: `drv_inlet.last_rc` (one byte from `reserved`; `sizeof(drv_inlet)` stays 32) keeps every push result; when the
  loop sees only a closed host, the root reports the first failed push among the socket, HTTPS, blobs and issuer
  inlets (a driver keeping its inlet elsewhere would still show `NOT_OPEN`). The root prints `<program>: dropped <n>`
  on a new informational exit line when the count is not 0 (AX7).

## Notes from T553b

- T553b: a routed refusal of a `caller.ask` marks only calls still `MCPSERVE_PARKED` (AX4); the fuzz's own route check
  changed to match. If the asker was already resumed, its other parked calls are not marked either (the review's
  milder case; they are resumed by the same `caller.known` or end at their 100 seconds); not tested. Fuzz 262 s.

## Notes from T549c

- T549c (b8d4f4f): while the socket rests, a `READING` slot's request deadline is carried forward while it may not
  read; on low space the hold of `WAITING` and `SENDING` slots is carried too (AX2, AX9). The socket learns
  `request_seq` from an `http.refused` delivery; the rest of AX3 is T551d. The ruling's test name was over 64
  characters: `a_mid_read_slot_survives_a_held_input_past_the_request_deadline`. Socket fuzz 478 s locally.

## Notes from T551d

- T551d (137208e): `wire_socket` accepts `http.refused`; both Fronts declare it as a fifth outlet; the demo binds it to
  the socket (`DEMO_SERVED_BINDINGS` 8 to 9; plan sizes unchanged, the kind was already an input). A refused Front
  step on `http.refused` gets the bare 500 end to end (`variant_http.c`). The outlet test is renamed
  `outlets_are_the_five_after_ax3` in both Fronts (its old name said four). The root fixture's binding counts grow by
  one (listed in the task's report).

## Phase 2 exit (2026-12-03)

Phase 2 is done at `52b6d7a` (verified: 1,500 result files and 12,854 tests per mode, all pass, merge check 5 of 5).
- Every exit item of host section 9 has a test and passes (T565), with AW5's two cases moved to phase 4.
- The independent review (`review-phase2.md`) found no blocker. Its two majors and eight minors are ruled in AX1 to
  AX9 and fixed (T557b, T549c, T553b, T560d, T551c, T551d); AX6 is wording; AX8 (a slow client stalls the host, as
  today) is open for the owner.
- Found and fixed on the way: AR1 (`signin.fetch`'s path template), AV1 (a blob answer stopped a Front without
  `io.blob_stored`), AW1 (the HTTPS line), AW2 (template memory for replay).
- Fuzz: the sweep of 60 wave targets passed; `evhost_fuzz` was brought under the standard (TF1); the exit re-sweep of
  the 30 changed targets passed, each under 10 minutes (`fuzz-sweep-2026-12-03.md`).
- Carried into phase 3: replay speed (AW4) is measured at the checkpoint.

## Notes from T604a

- T604a (98f82b6): Venue's `resv`. One selector holds records, changes and the text pool (the `applied` fold moves
  texts in one place). `change_forgotten` frees only an applied or failed change (the old code freed any; `resv`
  emits it only for closed changes, so no reachable difference); `text_set` and the texts of `set` need an existing
  record; the two "changed outside" events are one; a second apply of an applied change emits nothing, as today
  (port.md 4.4 read as a rejection). The old `BAD_FIELD` check on `apply` and `fail` is kept (T601c's note). An
  answer to a stored request with out-of-range kind, fields or texts carries 0 there (found by the fuzz), so the
  change can always be answered. The fuzz folds at most 12 stored records and delivers at most 4 inputs (the state,
  458 KB, is hashed twice a step): 492 s. Not checked: whether a dropped `requested` fold raises `last_change` as
  the old code did.

## Notes from T604d

- T604d: `reservations_view`. Its README's table of `reservations.answered` is the contract T604b and T604c emit
  (they were told to match it and pin it). Argument errors: the view adds the `\n` (host 5.4). `TABLE_TAKEN` prints
  `answered.table`, else the reservation's current table. A text refusal (reason 3 or 14, `field` 1 to 5) prints
  `the <word> could not be stored (code n); the change will not be sent.` **The view needs 223,296 bytes of scratch**
  for a listing, where host 5.3 says views have none: Venue's system (T605b) sizes its scratch for it. Old cases
  without counterpart: `a_lost_text_part_stops_the_change_and_the_tick_fails_it` and row 593 (texts arrive whole,
  D10). Fuzz 28 s.

## Notes from T604c

- T604c: `reservations_ask`; its answers already matched the view's table (`reservations_ask_view_test` pins every
  field the view reads). A broken call is `REFUSED` reason 0 with the internal-failure text (host 5.1); arguments that
  are not an object take that path (as T603b). Of 6.3's texts only 20 is an argument text; 480, 481, 496 and 527 are
  the handler's and the view's. A missing book or calendar: the old tool said "the reservations are not available"
  for every tool, the view says "the change could not be recorded" for the writing tools (the view's accepted
  differences 1 and 2; no old test covers it). The fuzz calls the handler directly for three inputs in four (the kit
  hashes 554 KB of state a turn): 320 s.

## Notes from T604b

- T604b: `resv_change` (`reservations.change`). **Accepted difference (D10), for T608b's list:** texts that do not fit
  refuse before any change (`BAD_TEXT` or `TEXTS_FULL` with `field`); the old tool sent them after the request and the
  tick failed the change. A `last_change` at 4,294,967,295 refuses `CHANGES_FULL` (the old code wrapped to 0); a
  closed change numbered 0 is never forgotten. The fuzz calls the handler directly for three inputs in four (390 s).
  Answers match the view's table, pinned. Old cases without counterpart: wrong version and null slice (no version in
  the head); the old mask cases (a table on a cancel, a reservation id on a book).

## Notes from T605b

- T605b (f179f89): Venue's system: `calendar` (slot 1, no instance), `people` (2), `reservations` (3); shared
  `venue.calendar` and `venue.people`; each tool subsystem its own `call.unwrap_1` and `declare.rows` (initial from
  the exported rows, AT1). Measured bounds: routed `call.request_1` 836,296; `rt.started` 546,416; `clock.tick` of
  people 283,504 and of reservations 263,208. `step_bytes` 1,048,576 (lead's change, AY1); scratch 266,240. Instances
  in 4.3 and 4.4's order (domain, ask, view, `declare.rows`, `call.unwrap_1`). Not yet run: a strict build (waits for
  T605f's routes), the bound of Outside's website inputs (phase 4), T603a's two `caller.known` end to end.

## Notes from T605f

- T605f (bec34bc): the club application `apps/club/app` over Venue (T605b) and Front (T605e). By AZ1 it declares
  placeholder systems `money` (2) and `outside` (3), one idle subsystem over `clock.tick` with a 4,096-byte step, no
  instance, input, outlet or state (`the_placeholders_hold_no_state_and_take_no_input`); Front is 4
  (`fronts_three_addresses_name_system_4`). `every_route_the_club_needs_is_present` checks all 10 routes, which covers
  the strict-wiring gap (below).
- Computed marks, pinned (AY1), against 4.8's predictions: `F` 5,333,296 (9,502,944), `S` 7,438,680 (13,705,480),
  `D` 12,582,912 (20,971,520), `P` 20,021,592 (34,677,000). Plan: 125 kinds, 152 references, 22 instances. Step
  bounds: Venue 836,296, Front 1,185,992. Template memory 4,563,024 bytes (the replay's need, AW2).
- The placeholder catalog is declared as a one-element array, which `tools/evlock.py`'s catalog scan does not match,
  so it takes no lock. Accepted: it is never stored, and a lock could never be removed (`lock-not-extending-base`),
  while phase 4 deletes the placeholders. **For the runtime designer:** the scan finds catalogs by a source pattern
  (`static const ev_catalog name = {` outside tests), so any other spelling escapes it. A check on the declared
  application's catalogs would not depend on spelling.
- **For the runtime designer:** strict wiring does not report a missing route 2 (`caller.ask`), 5 or 6
  (`declare.row`); pinned by `each_removed_route_gives_its_finding`. The club's own test covers its routes.

## Notes from T605g

- T605g (9855a05): `apps/club/clubd`, the club's new binary, calls `root_main` with the club application. Each
  start-up refusal and exit code is a directed test; `serves_people_over_mcp_in_simulation` signs a caller in with
  the key fixture, lists, adds, lists again, and the file replays `SAME`.
- Differences from today's `clubd`, accepted (start-up lines from the host's root, not MCP replies): no `import`
  (exit 2, and the usage line has no `import` half); no `the access adapter is not registered` (no adapters);
  `cannot start` reads `root: cannot start: ...`; `cannot open the event log: ...` reads `cannot open the event file:
  <code>`; one new refusal, `ACCESS_READER_CLIENT_ID must be 1 to 128 printable ASCII characters`. **For the owner at
  cut-over:** any watcher that matches the two changed lines needs the new texts.
- The club binds no `ROOT_DRIVER_DROP`, so its exit line never shows `dropped <n>` (AX7); the tests assert it absent.
- The test kit swaps the world's `stopping` for one that is true once the process listens, because `hostsim` ends a
  process only after it has listened. Serving and signals are tested in simulation only; the real binary was not run
  against a port.

## Notes from T606b

- T606b (f0e76bf): `tools/convert/venue`, the mapping of calendar, people and reservations for the frame (T606a).
  Fuzz `-seed=1 -runs=200000` clean in 524 s (run locally, farm queued); it checks people against a model of the old
  fold and that a `reservations.set` carries texts only in its declared fields. Four guard mutations; the swap of the
  request kinds `people.add` and `caller` is caught by `sign_in_rejects_map_to_caller` and
  `rejected_maps_its_command_to_the_request` only (the fuzz cannot tell two valid kinds apart).
- Choices where 7.2 is silent, accepted pending T607b's dump comparison of a converted seed:
  - 7.2 does not cover the old priming of reservation texts; the mapping keeps its own copy of the people and
    reservations state and reads the old pool by its documented layout to reproduce it.
  - A `changed_outside` of the held reservation and any `resv` rejected are written after the joined texts (at most
    8); a held `added`, `set` or `requested` is written at the next unrelated record or the group's end; text stages
    stay open across groups; a cut sequence changes nothing; texts are cut at the last non-zero byte.
  - An `added` with no following `email_set` carries the person's current email (T602b's note).
  - Stops: version other than 1 is `CONVERT_UNMAPPED`; bytes past the old struct, reserved bytes, unknown commands and
    text parts the old fold refused are `CONVERT_MAPPING`.
- Not verified: equivalence on real old logs (T607b, T691a) and a reservations pool near capacity (T691a converts the
  full-size log).

## Notes from T607b

- T607b (426be15): `tools/dump/new`. The old and new dumps of the phase 3 seed are equal on every line (20 events,
  1 brand, 128 people, 2,000 reservations) once BA1's list drops the seed's old notify record (`0x0B40`). This is the
  proof of T606b's choices on the seed (text priming, joined-text order, `added` without `email_set`).
- Old and new cannot link into one program (`resv` symbols clash), so the old half is committed under `golden/`
  (`seed.dlog` 449 KB, `seed.dump` 619 KB, `rich.dump`, invented data only); `golden_old_test` links the old dump and
  proves each golden against the old programs; the new tests link no old code.
- Selectors: 20 in the club application, 3 compared, 17 starting empty, none derived in phase 3. 7.3 names modules
  where it means selectors (`caller.directory`, `outcall.queue`): the real selector names are used. `declare.table`
  and `mcpserve.calls`, not in 7.3's list, are starting empty. **For the port designer:** add both to 7.3's table.
- A starting-empty selector prints `initial system=… selector=… bytes=… initial=0|1`; comparisons skip these lines
  and require `initial=1`. The four `sync.*` lines are printed as constants while Money and Outside are placeholders
  (AZ1); phase 4's dump tasks replace them.
- Not verified: equivalence on real old logs (T691a).

## Notes from T600c

- T600c (c5b773f): `tools/parity/new`, the new side's runner over `apps/club/app` in `hostsim`, with
  `clubd_root_config`. Fuzz of the reply parser and of BA1's filter (against a model walk of the old log), each
  `-seed=1 -runs=200000` in about 25 s; the full conversion is in directed tests only (a fuzz converting every input
  ran over 25 minutes). Fourteen mutations, each failing a directed test, the filter's four also the fuzz.
- BA1: the runner copies the old log without `0x0B40` records to `seed.dlog`, renumbering `seq`, trailer and the
  call-run `corr`, converts it and deletes it; `0x0B41` and a damaged record still stop the conversion.
- **For the host designer:** `hostsim` allows 16 clients per run and has no reset call; the runner sets the public
  `client_count` back to 0 once every client has settled, and `rule_count` to 0 to put scripted answers before the
  fixture's JWKS. A `hostsim_reset_clients` and an ordered rule insert would remove both.
- **Timing, watched at parity:** each step runs to rest over about 2 simulated seconds, and ticks count them although
  the case clock does not move; the wall clock is reset to the step's time before each step, and a forward `at` stalls
  the host so the next tick carries the skipped seconds. Over a long case the new side's counts of seconds can run
  ahead of the old side's; T608a and T608b report any reply that differs because of it.
- A request over 81,920 bytes is cut there and the client's stream ended (not exercised).
- Not verified here: the real `parity_old seed` (T607b converted it with the same list) and runs against old
  transcripts (T608a, T608b).

## Notes from T608a

- T608a (a31a0c1): `tools/parity/cases/people`, 29 people and identity cases (7 identity, 1 conformance, 9
  `peopletool`, 12 sweeps generated from the golden `tools/list`), old against new, both dumps compared after every
  case, **no accepted difference**. The old side is committed as golden bundles that `people_old_<group>_test`
  regenerates; `people_new_<group>_test` compares through `casecmp_run` (the form BB2 makes the rule). A changed golden
  byte fails both sides.
- Coverage (BB1, second form): every one of the 79 old `peopletool` test names has a case block whose golden reply
  holds its expected strings (ids written `#`), or an `unreachable` note: 498, 504, 518 and the other scripted-reactor
  texts, the direct calls of the tool function, the full-log case. 515 is reached. T608b adds their `parity.md` lines.
- Non-object arguments (`[]`, `null`) give the same JSON-RPC error on both sides. AS1's reader email (54 and 55
  bytes) signs in as `identity_reader`.
- Not translated: the lowercase header-name check and the 2026-07-28 protocol-era checks (the runners send one
  spelling and one version); `raw:garbage` on `tools/list` gets `http 403` on both sides, since the runners always
  enforce sign-in, where the script expects 200 from a non-enforcing server.

## Notes from T670a

- T670a (b0b4b57): `outside.icash` catalog, 13 entries (own `icash.started`, `ended`, `parse_next`, `pull_again`,
  `unsure`; libraries `clock`, `io.blob_stored`, `outcall`). Fuzz of the values clean. No tool rows (sync tools are
  Front's and `sync`'s).
- Layouts are supersets of 4.7's field lists, accepted: `started` carries the whole 56-byte `icash_arg` (64 bytes);
  `ended` is the old record without its time (`call`, `operation`, `note`, `outcome`, `http_status`,
  `retry_after_s`, `commands`, `done`); `parse_next` (160 bytes) adds `call`, `operation`, `arg` and `done` to 4.7's
  `{go_seq, hash, offset, rows, phase}`, because by AE1 the walk resumes at the next tick from a fold of its own
  record alone. Each pull stores a little over 100 bytes more per slice than 4.7's sizes assumed, small against the
  page and its puts (M3b). `started` and `ended` are external (the status module folds them); the others internal.
- **For T672a–d:** these layouts are the contract; a changed layout means a new lock. Old `ICASH_OP_*`, `NOTE_*`,
  `ANSWER_*` and flag numbers are kept; `op` is `operation` and `id` is `item_id` (no two-letter names).

## Notes from T610b

- T610b (45e0be6): `venue.feedback` catalog, scope 5, 14 entries (kinds 20480–20493), libraries clock, call and
  declare; everything internal. Four requests (`open`, `edit`, `set_status`, `comment`; withdraw is `set_status` 8 as
  in the old tool); title and body are two tail parts (at most 4,256 bytes; `a_4096_byte_body_fits`, 4,097 refused);
  the status note a tail of at most 48; a `missing` mark (0..3) stands for `text_missing` (D12); `answered` carries
  `word`, `kind`, `mine`, `position`, `duplicate_of` and `request` for the view; old reject codes 1–16 kept; `by` is
  `editor` and `changer`. Fuzz of the values clean. **For T615a–c:** these layouts are the contract.

## Notes from T630a

- T630a (bb55345): `front.notify` catalog, 8 entries: `notify.raise`, `opened`, `rejected` external; `refused`,
  `done`, `mark_done`, `answered`, `imported_call` internal. By BC1 `rejected` (24 bytes: notification, kind, reason
  1..9 with 9 the list full, subject) answers a refused raise only, and `refused` (8 bytes: notification, request 1
  mark-done or 2 put-note, reason 1..8) a refused mark-done or put-note. `kind` is bounded to 0x0601..0x1005, which
  holds all twelve raised kinds (Venue 3, Money 8, Outside 1; `a_raise_from_each_system_validates`). No libraries:
  Front's `notify` has no tick. The `notify.done` fixed part is 16 bytes (a fixed part with a tail is a multiple of
  8). The title and note are text tails; `put_note`, `note_set`, `subsystem` and every `*_utc` field are gone.
- **For T631a:** an already raised pair is answered `notify.opened` again (BC1).

## Notes from T610a

- T610a (669fd8a): `venue.staff` catalog, scope 4, 25 own entries (9 requests, 12 facts, `raise_refused`,
  `answered_shifts`, `answered_report`, `answered_records`); 17 tool rows equal golden (`shifts.txt`, `labour.txt`).
  Staged defaults are one request and one fact with a tail of up to 12 six-byte lines
  (`staged_defaults_fit_one_tail`); `since_utc` and `decided_utc` leave the payloads (D11). Fuzz of the values clean.
- Accepted beyond 2.2: five facts are external, `shifts_position_set` and `shifts_defaults_set` besides row 6's
  `row_set`, `row_dropped` and `event_frozen`, because Money's copy rebuilds `shifts_view` (pay by position, default
  shifts) for `monthcheck`; a border cannot widen later.
- **For T613a and T613c:** the approval request carries the month's planned rows as a record tail of up to 256 rows,
  supplied by `ask_labour` from the shifts selector; the `contracts` handler emits them as `planned_set` batches of at
  most 8, then `approved` (`approve_emits_planned_rows_then_approved`). An old two-row `planned_set` converts to a
  batch of two (T617a). The `answered_*` field sets (`target` 0..3, `note_outcome` 0..4) are the catalog's reading of
  the three views' needs: a view that needs more is a finding, reported before the lock changes.

## Notes from T608b

- T608b (e83da6e): `tools/parity/cases/reservations`, reworked to BB1 and BB2. 20 groups, each an old test that
  regenerates the committed goldens (`data/golden/*.old`, dumps stored as deltas against their seed's base dump) and a
  new test comparing through `casecmp_run` with `tools/parity/accepted/reservations.txt` (emptying it fails
  `reservations_new_pool_test`). Seeds `pool` and `top` are committed and rebuilt by `reservations_old_seeds_test`.
  `tools/parity/accepted/BUCK` exports both families' files; T608a's new tests read `people.txt` through it. Data
  3.6 MB, invented names and `example.org`/`example.com` only. Slowest san target 3.2 s.
- **Accepted differences (D10), each with its `parity.md` line:** `texts-do-not-fit-pool` (4 transcript steps, 2 dump
  lines) and `last-change-at-the-top-top` (3 steps, 1 dump line). The comparing program matches a dump line only
  against the same selector, so the D10 cases keep both dumps the same length (the old side's extra failed change is
  forgotten when the full list takes the next update; both end with 256 entries).
- Coverage (BB1): of 60 old `resvtool` names, 45 are settled by the same-named module test, 8 by case blocks
  (`cases/blocks/resvtool_blocks.case`, 45 expectations), 7 unreachable (Outside's applied, failed and in-sync paths;
  `parity.md`). The lead ran `coverage.py .`: 0 problems; it matches only within the same-named new test, joining the
  test's literals and the constants it names. Case-block expectations use `#` for digits and `~` for a run without
  a backslash where the seed's fixture values differ from the old tests'; each keeps its labels, separators and
  status words. Three blocks (`two_queued`, `history_names`, `cyrillic_notes`) hold only what phase 3 reaches.
- No runner, converter or timing finding: the seeds converted after BA1's list and no count of seconds ran ahead.
- The clock jump case was dropped: the old side refuses sign-ins after about 16 months back (key age, not
  reservations).

## Notes from T640a

- T640a (5494353): `money.money` catalog, 23 own entries (sales, forecast, ledger, three `answered`, `imported_call`)
  and the clock, call and declare libraries; tool rows of the money and cash tools equal both golden files. Names
  follow D34: the figures are `money.sales_night_figures` (T616a's row writes `sales.night_figures`; D34's name is the
  one locked). Import-only commands (sent only by `clubd import`) are dropped; their stored facts keep entries and
  `rejected.command` keeps the old command numbers. Fuzz of the values clean.
- `money.sales_night_figures` holds the night, `source`, `final` and 48 hour records (24 door, then 24 bar; a records
  tail, since a fixed part is at most 256 bytes). The lead checked the old `contracts` code: Venue reads only
  `hours[door|bar][hour].receipts` and `.cents` and `sales_night_final`; 2.2 row 1's "registers, split" is that
  door/bar split, so nothing is missing.
- `book_till_cash` sends `money.ledger_add`, its till pre-checks are ask outcomes; `answered_cash_write` has no
  "difference before" field (one tail per record), so the view derives it.

## Notes from T640e

- T640e (0f1eef7): `money.books` catalog, 1,958 code lines (under 2,000). The 18 old facts are external without
  `decided_utc`, texts in tails with `text_missing` (D12); `books.raise_refused` internal, 24 bytes, `kind` 0x1001..
  0x1005 (D13). `fifty_lines_fit_one_request` (50 lines of 376 bytes, 18,800 bytes of records). Fuzz clean.
- Accepted departures: `view_lines` has a second answer kind, `answered_batch` (one 24-byte result per line, at most
  50), beside D35's one kind per view; the six text answers share one 120-byte `books_answered` layout with a text
  tail of up to 4,096 bytes, a view leaving unused fields 0, to keep the module under its line limit.
- **For T647a–e, T648a–e, T649a–f:** days and amounts in facts carry no range (`evlock` cannot state the 10^10
  bounds), so each handler and fold checks them; the old match commit's effects on invoices and payments, and the
  rules passed to the planner, have no entries yet: a module task that needs one adds it (a lock may grow) and says so.
  `id` became `subject` (rejected) and `target` (voided, and the `books.void` request).

## Notes from T640c

- T640c (ef060fe): `money.bank` catalog, scope 3, 25 own entries (6 mirror inputs; the 13 old stored facts, cardpay
  3, wallet 5, payreq 5; 3 requests; `answered_card`, `answered_requests`; `bank.raise_refused`) and the clock, call
  and declare libraries; 6 tool rows from the golden rows. D34 names. External: the mirror inputs, the cardpay and
  payreq facts, wallet `balance_set` and `txn_set`; internal: the beneficiary facts, `wallet_rejected`,
  `payreq_reason_set`. The import-only `payreq.put_reason` has no request. Fuzz of the values clean.
- **For T640d, T645c and T646a:** today `request_payment` also set invoices' payment link (`invoices.set_payment`).
  `payreq_request` carries up to 16 invoice ids and `answered_requests` one `link_reasons` code per invoice; how the
  link reaches `invoices` inside Money (a bank fact the invoices module handles, or a request of its own) is for those
  tasks, which say which in their reports. `answered_card` serves both `get_card_income` and `get_wallet`.

## Notes from T640b

- T640b (73bb7f0): `money.pos` catalog, scope 2, 40 entries: 11 external mirror and result inputs emitted by
  Outside (D22), 5 internal requests, the 17 old facts (external, byte-identical to the old layouts; names stay
  inline 56-byte arrays, no text parts), `answered_products`, `answered_categories` (with `NOT_REMOVABLE` and
  `POS_REMOVE_*` reasons for the refusals that submit nothing) and `imported_call`, and the four library entries. The
  10 `postool` rows equal golden (Cyrillic words of `remove_category` as octal escapes: catalog sources are ASCII).
  `rejected.command` keeps the old ids 0x0700–0x070F. `request_category_add.order` is `u32` (old `u16`). No
  `raise_refused`: `pos` raises nothing. Fuzz clean. **For T644a–e:** the answer fields are the contract; a gap is
  reported before the lock changes.

## Notes from T670b

- T670b (8940209): `outside.d1` catalog, scope 2, 13 entries (own `d1.started`, `ended`, `parse_next`, `pull_again`,
  `unsure`; libraries `clock`, `io.blob_stored`, `outcall`), T670a's form (BC2; the README names each added field
  and its reader). `ended` keeps icash's offsets, byte 6 reserved (d1 has no note), so the status module reads both
  alike. `d1.unsure` is `{change, reserved}`: the push phase and round count are the sync module's state, set in the
  fold of its own `unsure` (AE1). `parse_next` and `pull_again` take the five read operations, `started` and `ended`
  all seven. Four 56-byte argument shapes and four 48-byte result shapes by operation; `d1_arg_change` unchanged
  (`notes_hash` at 40); the result's verdict byte is not range-checked, so `d1_sync` checks it. Fuzz clean.

## Notes from T611b

- T611b (c949e38): `calendar_ask`, 55 tests; fuzz `calendar_ask_fuzz` folds up to 12 stored calendar records with
  extreme values, then checks every answer byte for byte against a model (about 2.5 minutes for the standard run);
  nine guard mutations caught (the empty series name never matching was caught only after a test was added).
- BD1 applied: `CALENDAR_OUTCOME_FOUND_RANGE` 6, the lock's `outcome` range 1..5 to 1..6 (`evlock grows` accepts it,
  0 findings). Changed expectations, all of the calendar catalog's own tests and the fuzz model: the highest valid
  outcome 5 → 6, one past 6 → 7; `a_range_of_one_night_carries_equal_nights` (which pinned the gap) replaced by
  `a_date_answers_found` and `a_range_of_one_night_answers_found_range`.
- Non-object arguments answer `the calendar is not available` (as `people_ask`, `reservations_ask`); a `series_id`
  shaped like a UUID is taken as given when no series has it, as the old tool did. Old cases on caller text buffers,
  binding and the tool table have no counterpart (README).

## Notes from T640d

- T640d (71970aa): `money.invoices` catalog, 17 own entries: the 7 old facts (external; texts in tails, EIK, BIC and
  IBAN inline with their lengths), 6 requests, `answered_files` (the reader's three tools, `view_files`) and
  `answered_list` (the other six, `view_list`), `invoices.raise_refused`; 9 tool rows equal golden. Fuzz clean.
- **Payment link (for T645c, T646a, T648b):** `invoices.set_payment` (external request: invoice, payment request
  number, person, `paid_by`, optional note) is emitted by `payreq` once per linked invoice and handled by `invoices`;
  the books match uses the same entry.
- Departures, checked by the lead against the old checks and folds: `marked` has no verdict (always "not an
  invoice"); a reading has no `fields` or `person` (forced 0) and a correction no `outcome`, `review`, `confidence` or
  `note_len` (forced 0). The old `codes` mask (a code value to follow as text, kept in `pending`) is replaced by the
  inline codes: a code is present when its length is above 0, and a correction with a code bit in `fields` and length
  0 clears it, as the old fold did; T651b converts by that rule. Days carry no range (0 or 10,957..47,481): the
  handler checks them.

## Notes from T670c

- T670c (cbb93ce): `outside.viva` catalog, scope 3, 14 entries (own `started`, `ended`, `parse_next`, `pull_again`,
  `unsure`, `raise_refused`; `clock.tick`, `io.blob_stored`, `outcall`), T670a's form; `ended` at icash's offsets with
  its `note` byte; no token or secret in any record. `VIVA_OP_TOKEN` (5) is its own operation; `viva.unsure`
  (`{call, operation, reserved}`) is declared for the five records' symmetry though viva has no write.
  `raise_refused.kind` is the single value 0x0D01. Fuzz clean.
- **For T674a:** the token call's result is the shape `viva_done_token` (`expires_in_s` u32 at 0; `error_code`,
  `answer`, `flags` where `viva_done` has them). Its range, 300..86,400, cannot be stated in the lock (`done` bytes are
  opaque to it), so `viva_done_token_valid` checks it and the answer, error, flags and reserved bytes; `viva_sync`
  calls it before it sets `token_left_s`.

## Notes from T611a

- T611a (6d46245): `calendar.cal`, stateless (`state_bytes` 0), handles the 10 mirror inputs and reads
  `venue.calendar`; each input is answered in its step with a fact, a `calendar.rejected`, or nothing when it changes
  nothing. Every old `cal_react`, `cal_series_react`, `cal_gap`, `cal_capacity`, `cal_series_capacity` and
  `cal_mirror` case ported by name, with `gap_drops_remove_between_ids` and `full_refuses`. Fuzz 94 s locally, clean.
  22 guard mutations each fail a directed test, 21 also the fuzz; the `text.len > cap` guard in `cal_padded_equal` is
  caught only by the sanitizer build.
- Where the old reactor answered `BAD_TEXT` for reserved bytes, a text over 56 bytes or a tail unlike its declared
  length, the layout check refuses first (T601a), so those are tested on the handler directly. A brand outside 1..8
  stays `BAD_BRAND`; in `put_name`, `put_slug`, `put_series` the text check comes before `FULL`. Old wrong-version and
  null-argument cases have no counterpart (README).

## Notes from T670d

- T670d (8f7dd6f): `outside.sync` catalog, scope 4: own `sync.run_wanted` (external, `adapter` 1..3, the subsystem
  slot of icash, d1, viva) and `sync.answered` (internal, `outcome` 1..3, `systems` mask 0..15 in the old registry
  order pos 1, access 2, d1 4, viva 8; text tail at most 256); libraries clock, call, declare and signin
  (`signin.fetch_now`, `signin.fetch_status` only, routed Outside → Front and Front → Outside as 2.2 rows 27–28 and
  D20 give them); tool rows `get_sync_status`, `sync_now` equal golden (`extern` with `SYNC_TOOLS`, AT1). No typed
  request: `sync_ask` answers directly and emits one `sync.run_wanted` per chosen connector, as the old code sent one
  `CLUB_SYNC_NOW` per adapter; the key fetch is `signin.fetch_now`. No `sync.imported_call` (7.2). The old "status
  not available", "no outside systems are connected" and "could not be recorded" cannot occur: no outcome for them.
  Fuzz clean.

## Notes from T616a

- T616a (7ec8b31): `venue.foreign` lists, after its two phase 3 entries, `money.sales_night_figures`,
  `books.fiscal_device_set`, `notify.raise`, `notify.opened`, `notify.rejected` (indexes 2–6, D34 names; their lock
  lines equal the owners'). `notify.raise` is a sent entry, listed in the same pointer form.
- BE1 applied, accepted by `evwire` with no finding: the `money` placeholder's subsystems are now `money`
  (`money.money`) and `books` (`money.books`), catalog-only (its idle subsystem is gone: its scope 1 clashed with
  `money.money`); Front has a catalog-only `notify` (`front.notify`) after `mcp`, still system 4; Venue's bench gains
  a Money system. `CLUB_PLAN_KINDS` 125 → 208 (references 152, instances 22, routes 10 unchanged); marks, template
  memory and step bounds unchanged.
- Changed merged expectations: `plan_need_equals_the_three_declared_sizes` and `plan_sizes_are_pinned` (208);
  `the_placeholders_hold_no_state_and_take_no_input` (Money 2 subsystems, Outside 1, none with instances);
  `the_system_is_front_with_one_mcp_subsystem` renamed `the_system_is_front_with_mcp_and_notify`;
  `the_pair_with_front_builds_in_bench_mode` (3 systems); the foreign catalog's count, head and resolution tests.
  New: `money_declares_its_catalogs_and_front_keeps_four`.

## Notes from T641a

- T641a (bf1ffe4): `lib/fmt/euro`, `euro_from_cents(cents, currency, &euro_cents)` and `euro_input_max()` (a function:
  an `int64_t` limit does not fit an enum); `EURO_CURRENCY_EUR` 978, `EURO_CURRENCY_BGN` 975, the rate 195583 per
  100000 copied and checked equal to the old constants. The one old test, `euro_amounts_convert_bgn_at_the_fixed_rate`,
  is ported by name, its four refusals moved to `other_currencies_and_a_missing_slot_are_refused` (the check limit).
  **For T698a:** `euro_differential_test` and `euro_differential_fuzz` are the only targets that depend on
  `//systems/club/invoices/invoices`; they are deleted alone. Fuzz clean.

## Notes from T634a

- T634a (7f66866): `front.foreign`, scope 15, lists `people.added`, `named`, `email_set`, `removed` by pointer to
  Venue's people catalog; each lock line equals the owner's (checked by hash and literally). Front sends nothing across
  the border by its foreign catalog and receives no `call.request_<n>` (it emits them). **For T634b:** Front's system
  does not declare it yet; T634b sets `.foreign`.

## Notes from T609a

- T609a (6212d8a): `tools/bench/phase3` (two programs, `phase3_new` and `phase3_old`, run as two processes, and the
  Python driver) and `plan/wave5/phase3-measure.md`. Measured on the merged tree, release, one core each, best of 5,
  while other contributors built on the machine (load 14 to 51, `/data/simple-cache/T609a/work/load.txt`); old and
  new of one figure ran back to back. W2 runs as 100 runs of 1,000 calls (the case format's 4,096 steps); W1 on the
  real file is one run of 250 calls, best of 5 (400 runs would take hours); the seed holds 2,048 reservations, so
  bookings are 48 a run; `people.add` starts from an empty file. M3 adds rows for the seven actions 4.9 does not list.
- Measuring artefact: the new runner rests about 2 simulated seconds after every step (T600c), and those ticks are
  stored, so the new W1 and W2 speeds, the 18.8 records per W1 call and the nanoseconds per record include them; M3's
  bytes per call do not.

## Phase 3 checkpoint (2026-12-03)

The figures of `plan/wave5/phase3-measure.md` against the flags of port.md 4.9 (old → new, ratio):

| Figure | Old | New | Ratio | Flag | Result |
|---|---|---|---|---|---|
| code lines, people and reservations | 4,413 | 6,490 (1,194 glue) | 1.47 | above 6,900 | passes |
| stored bytes per writing call, largest | 312 (`book`) | 4,394 (`book`); `reinstate` 4,158, `cancel` 4,055, `update` 3,959, `people.update` 2,050 | 14.1 | above 4,000 | **flagged** |
| W1 calls a second, real file | 347 | 22 | 0.06 | below 100 or a third of old | **flagged** (inflated by the runner's 2 s rest of ticks, each a synced group) |
| W1 calls a second, simulated | 7,060 | 2,506 | 0.35 | — | — |
| W2 reads a second, simulated | 6,058 | 1,572 | 0.26 | — | — |
| replay, records a second | 70,204 | verifying 117; `fold_only` 103,465 | 0.0017; 1.47 | below 10,000 | **flagged** (verifying; AW4) |
| refold, ms per MiB | 143.6 | 54.8 | 0.38 | — | — |
| idle growth a day, whole application | 0 | ticks 90,121,920 (measured, 3 bindings × 5) + polls about 57,000,000 (predicted, T677a–c) | — | above 100,000,000 | **flagged** |
| bytes per read call | 0 | `people.list` 32,566; `reservations.list` 28,918; `reservations.get` 3,174 | — | none (predicted 1,500) | not flagged; 20 times the prediction |
| marks `F`, `S`, `D`, `P` | — | 5.3, 7.4, 12.6, 20.0 MB | 0.56–0.60 of 4.8 | — | — |
| step bounds, Venue and Front | — | 836,296 and 1,185,992 of 1,048,576 and 2,097,152 | — | — | — |

The lead's reading:
- A read stores its reply three times (Venue's `call.reply`, Front's RECEIVED copy, Front's `http.send` with the body),
  so the log grows with reads, not only with writes: 100 list calls a day add about 3 MB. The design predicted 1,500
  bytes a read.
- Writes store 10 to 20 times the old bytes; the largest are at the flag.
- Verifying replay is about 600 times slower than the old replay; `fold_only` is faster than the old.
- The real-file figure is dominated by syncs of the stored ticks of the runner's rest; it needs a measurement without
  the rest before the owner reads it as the server's speed (an open item below).
- Phase 4 goes ahead on the owner's standing instruction of 2026-12-03 (finish the planned work and merge it to
  `main`); each flagged figure is listed for the owner in "Open for the owner".

## Lead fix after T609a

- The T609a merge (d794a46) failed four `tools/bench/phase3` replay tests on the whole tree: its committed
  `small.raw` was written before T616a changed the club application (BF2). The lead's notes commit had pushed the
  unverified merge to `origin/wave5`; the lead regenerated the fixture with `parity_new sim` from `small.case`
  (42,168 → 42,248 bytes, record counts unchanged) and verified the whole tree (6b283ea, 1,739 result files and
  14,342 tests, all pass). From now on the lead pushes notes only after the merge's verification printed `VERIFIED`.

## Notes from T615a

- T615a (feaae31): Venue's feedback `requests`, 1,060 code lines (estimate 810), 116 tests. Fuzz over a model in
  standard C (counts and pools preset at their limits, up to 12 stored records with extreme fields, up to 3
  requests; outputs byte for byte and the final state against the model). Eleven guard mutations each fail a
  directed test and the fuzz (the bad-duplicate guard only after the generators favoured duplicate chains).
- BF1: 1,024 requests, 4,096 comments, 4,096 changes and the old text limits, texts in two 256 KiB pools (state
  1.1 MB, the old 9 MB); a text that does not fit is refused `FULL`, `COMMENTS_FULL` or `CHANGES_FULL`.
- `venue_people` is not read (the caller's person is the ticket's person). A time of 0 or less is `MALFORMED` (the
  old `at <= 0`). Withdraw is `set_status` 8. The old `put_text` checks run on the request. `requests_body_complete`
  is false for a request that does not exist (the old true). The list selectors take a `requests_page` (4
  parameters).

## Notes from T614a

- T614a (087dad5): `venue.money` folds `money.sales_night_figures` and `books.fiscal_device_set`; at most 1,024
  nights, sorted, a fact for a held night replaces it (`night_figures_replace_the_night`), a new night in a full state
  counts in `n_rejected`; devices by the old rule (`device <= n_devices + 1`, at most 8, lengths up to 16); a night
  outside 10,957..47,481 is rejected. `sales_night_final` is true only for a night Money published (the old one also
  for a night with no record once taken up past it; the old `night_fails` asked for the record first, so its answers
  are the same). `a_refused_step_still_copies_the_fact` on a test-only refuser. Nine guard mutations each fail a
  directed test, eight the fuzz (`hours != 48` is masked by the tail-length guard). Fuzz clean.

## Notes from T643b

- T643b (601fdb4): Money's `forecast` (selector `money.forecast`), about 440 code lines, 81 tests; fuzz 403 s
  locally (up to 12 stored records with extreme fields, up to 3 requests, byte for byte against a model); 16 guard
  mutations each fail a directed test and the fuzz (two gaps closed: `a_set_of_unknown_time_is_stored_with_made_zero`
  and boundary nights).
- `made_utc` is not in the catalog's entries: the module stores the head time in whole seconds in its own record (the
  `OLDER` check and "it replaces the forecast made …" work as before); an unknown head time counts as `made_utc <= 0`,
  refused `BAD_FIELD`. A put is always a hand edit (source 2; the import put has no sender). Every request is answered
  through `money.answered_money` with the replaced forecast. Nothing emits `money.forecast_cleared` any more; only the
  converter writes it. **For the catalog owner:** reasons `BAD_NIGHT` 2 and `BAD_AMOUNT` 3 are named in `forecast.h`,
  not in `money_catalog.h` (the lock's 1..5 holds them).

## Notes from T611c

- T611c (d2ae003): `calendar_view`, 640 code lines, 107 tests; fuzz 493 s locally (the farm run queued). 21 guard
  mutants: 17 killed by a directed test or the fuzz, 2 equivalent, 1 dead check removed, 1 surviving (the overflow
  guard moved by one byte at exactly 32,767 bytes of prefix). Prints outcome 6 (BD1) as "on the nights X to X".
- `BROKEN` and every answer a tool cannot give (wrong tool, `limit` outside 1..50, `FOUND` with unequal nights, a
  range outside 1..62 nights, `text_bytes` unlike the tail, missing selector or scratch) print `the calendar is not
  available`. An unknown admission time counts as the epoch (as `resv_seconds_of`). `find` filters by the old
  `matches` rule, not `venue_calendar_events_between`'s span test, which misses nights at the end of 2199. Invalid
  UTF-8 makes the whole reply the error text, except past the 32,767-byte prefix cap (an overflow, as the old tool).

## Notes from T645b

- T645b (b995336): Money's `wallet` (selector `bank.wallet`, the old 316,320-byte slice unchanged; no per-text slots, so
  BF1 changes nothing), 866 code lines, 99 tests; fuzz 435 s locally; four guard mutations each caught by a directed
  test and the fuzz or the sanitizer. `wallet_id_from_text` and `wallet_id_to_text` stay in the module (D15 moved only
  the two shape checks); the IBAN check is `argcode_iban_valid`; `wallet_txns_between` takes a `wallet_range`;
  `wallet_txn_count` returns the clamped count. **For T645d:** `bank_ask` resolves a beneficiary id to a payee and
  parses ids through this module, so it also depends on T645b (the lead's scheduler adds it).

## Notes from T644a

- T644a (351272a): Money's pos `items`, 1,798 code lines, 108 tests; fuzz 331 s locally; five guard mutations each
  caught by a directed test and the fuzz. `items` owns the whole `pos.menu` selector and all 17 folds, change and
  category facts included, because facts cross items and changes and a fold reads only its own part (D49). The lead
  checked this against AE1: `items` folds only records `changes` emitted (stored only when its step succeeded), never
  an input, so a change conversation still closes only on the change module's own record. **For T644b:** `changes`
  is stateless and reads `pos.menu` through the selectors `items` exports; its shape E tests run on that.
- The old push and next-waiting selectors served only the adapter and are not ported (five old category-view push
  cases). A stored `item_set` out of range counts as unapplied; a stored group count above 4 reads as 4.
  `change_applied` sets `pos_id` before it checks the outcome, as the old code did (parity, T652c, will show whether
  the old was a defect).

## Notes from T632a

- T632a (b268aee): `front.people`, a copy of `venue_people` folding `front.foreign`'s four people entries (no
  `people.rejected`; `holder` and `by_email` dropped, Front never looks up by email; `front_people_name`, `_email`,
  `_exists`, `_active`, `_count` for `notify_view`); `people.added` on an existing person replaces name and email.
  The owner's 136-byte records and 17,416-byte layout are kept, `n_rejected` counting malformed or unknown facts.
  `a_refused_step_still_copies_the_fact` over all four entries on a test-only refuser. Ten guard mutants each fail a
  directed test, nine the fuzz (the tail-length guard is the layout check's, as in T602b). Fuzz about 1.5 minutes.

## Notes from T615c

- T615c (3c08e89): `feedback_view`, 950 code lines (estimate 770), 98 tests; fuzz about 50 s (`feedback.answered`
  with extreme fields over a seeded book, byte for byte against a model); guard mutants killed by tests and fuzz but
  `used > 0 &&` in the comment budget (a comment of at most 1,024 bytes always fits; kept as the old code had it).
- Choices, **for T615b to match:** not signed in is a refused answer with reason `NOBODY`, printed as the old
  `Refused: you are not signed in as a person; nothing was changed.` with no request line; an argument error text gets
  a trailing newline unless it ends with one; `answered.missing` not 0 turns the added, commented and edited replies
  into the not-stored replies (text 2 of 6.3 is the comment one). Edited fields come from the newest change of the
  request. A broken answer is the old not-stored text for writing tools and `the requests are not available` for list
  and get. NEW and MOVED use the head time; a step of unknown time marks nothing.

## Notes from T631a

- T631a (e92bec8): Front's `alerts`, 657 code lines, 93 tests. BC1: a repeated pair is answered `notify.opened`
  again (from the stored record), an invalid raise `notify.rejected` reason 1, a raise on a full list reason 9 (cap
  2,048); a raise with a kind outside 0x0601..0x1005 gets no answer (`rejected.kind` cannot hold it; the layout check
  refuses it first); marking a done notification again answers UNCHANGED. The note is the tail of `mark_done` and
  `done` (every old `put_note` case gone). A mark-done of unknown time marks with `done_utc` 0. The list filter uses
  `ALERTS_UTC_OFFSET_S` 7,200, the old `CLUB_UTC_OFFSET_S`.
- Fuzz 513 s locally: 15 inputs in 16 call the handlers and folds directly, 1 in 16 through the kit (its seal of the
  336 KB state costs 3.3 ms; 1 in 4 and 1 in 8 stayed over 10 minutes), the path chosen by a hash of the input. 17
  guard mutations each fail a directed test; seven also the fuzz (dedupe and cap within 100 s on the standard seed,
  the other five on hand-built reproducers).

## Notes from T642a

- T642a (77a2c01): `money.sales_shared` folds the five sales facts (not `money.sales_night_figures`, an output of
  `sales`, T643a); the state is the old 819,232-byte slice unchanged (no texts, so BF1 does not apply). **For the
  checkpoint figures:** every step of a Money module that reads it digests 0.8 MB (AW4). Stored 64-bit sums saturate
  (T1); `nights_full` at 1,024 or more; `nights_between` takes a range; the fold does not check
  `frozen_up_to_night` (the handler decides "too old"). Old reactor tests (react, sources, machine, property, rx,
  window, layout) are T643a's and the catalog's; capacity cases are ported as folds (a refusal is an `n_rejected`
  count). Fuzz 163 s (15 in 16 direct, the model deriving each night from scratch); 21 guard mutants each fail a
  directed test, 16 the fuzz (the five others are selectors or a 25-hour night).

## Notes from T617a

- T617a (1c43285): `tools/convert/venue` maps the old feedback and staff kinds (7.2 rows feedback, staff/shifts,
  staff/contracts), vendored `old/old_feedback.h` and `old/old_staff.h` (old fields `at`, `id`, `by`, `n` renamed;
  layout tests compare offsets). 118 tests in the package, 63 new. Fuzz: the old `venue_fuzz` 570 s; the new
  `venue_requests_fuzz` (its own five-catalog application, with calendar and reservations placeholders because the
  frame takes `imported_call`'s kind from a catalog's position) 103 s, 7 inputs in 8 through a test-side frame reset per
  input, 1 in 8 through `convert_run`. Four guard mutations each fail a directed test and the fuzz.
- BF1: a log whose feedback texts do not fit stops with `CONVERT_MAPPING`, `kind`, `field` (`body_pool_bytes` or
  `comment_pool_bytes`) and `value` (the bytes needed). A feedback part with no held record or another record's stops
  (no standalone `text_set`); a `defaults_set` matching no staged lines or with more than 12 heads stops; reserved bytes
  with no place stop. The old shifts commands 0x601 and 0x602 both become command 2. The removed `at`, `since_utc` and
  `decided_utc` are carried as the head time (rule `WHEN`). Changed merged expectation: the unclaimed kind in
  `venue_checks_test.c` 0x0340 → 0x0348 (0x0340 is now `requests.opened`).
- Not verified: equivalence on real old logs (T617c's dumps, T691a).

## Notes from T642b

- T642b (7e6717f): `money.ledger_shared`, the old two ledger slices in one selector (578,592 bytes), 1,128 code lines,
  85 tests; fuzz 73 s; 23 guard mutations each caught (three only by directed tests: the full 6,144-entry table, the
  32-bit text reference sum, an entry id past the table). BF1: the text pool is 256 KiB (the old 1 MiB, read from the
  old header). Entry, void and count times are the head time in seconds.
- A text that does not fit is kept "not held" and the fact still applies (`n_texts_refused`), a defensive path only.
  **For T643c:** by BF1 the `ledger` handler refuses an entry whose text does not fit before it emits, so the fold
  never meets one from a live step; the converter stops on such a log. `ledger_lines` and `ledger_counts_between`
  take a page and a range struct (they had 6 and 7 parameters); T643c–h call them that way.

## Notes from T631b

- T631b (fa0c20a): Front's `notify_ask`, 263 code lines, 42 tests; fuzz about 10 s; 14 guard mutations each fail a
  directed test and the fuzz. Every old `alerttool_args_test` case ported by name: non-object arguments get the broken
  answer (as `people_ask`, `calendar_ask`); error texts carry no trailing newline (the view adds it); a done
  notification is still sent to `alerts`, which answers `UNCHANGED`.
- Address check (host D36): the envelope carries the address of the declarer; the notifications tools are declared in
  Front's table by `mcp`'s `declare.rows` at {4, 1}, so calls arrive with slot 1, not `notify`'s {4, 2}; the module
  accepts {its view's system, `MCP_SCOPE`} and drops everything else. **For T634b:** list is tool 0 and mark is tool
  1 (the golden order) in Front's table; the full `mcp` → `notify_ask` → `alerts` chain is tested by T634b's system
  tests (the single-subsystem kit cannot host this module; its tests build a two-subsystem plan with `evplan_build`).

## Notes from T612a

- T612a (659e533): Venue's `shifts` module, 11 result files and 93 tests per mode. Sent back once: the fuzz took
  16 m 55 s and its model reused `shifts_view`, so mutation M7 (the since boundary `<` to `<=`) survived.
- Rework: three requests or ticks in four go straight to the handler (`direct_run`); the kit is opened once per
  process and reset between runs (`bench_reset`); the roster is checked only after a change. `-seed=1 -runs=200000`
  now takes 8 m 49 s (an earlier run of the same design took 11 m, so the margin depends on machine load).
- The model's view is plain C of its own, from the old behaviour. The setup puts a series set exactly at an event's
  start and stamps many commits and ticks at the base time, so M7 now fails the fuzz. M1 to M5 and M7 fail the fuzz
  and a directed test; M8 and M9 (line-count guard, row cap) fail a directed test only; M6 (freeze cap) is
  equivalent. Direct-path checks read the emitted records, not the folded state.

## Notes from T650a

- T650a (fc4e337): `money.foreign`, 19 entries, each line equal to its owner's lock line; 2 result files, 12 tests.
  The row says only "Venue's facts"; the agent chose them from what the old Money code reads: five calendar facts
  (`event_set`, `event_named`, `event_slugged`, `event_removed`, `event_series_set`), the four people facts, and the
  five staff facts Venue's staff catalog marks external (`port.md` 2.2 row 6 names three; the shifts view also needs
  positions and defaults). Calendar `brand_set`, `series_set`, `series_removed` and `rejected` are not listed; if
  T642e (`money_venue`) needs one, the lock grows. No Outside mirror-input kinds: Money owns them (D22).

## Notes from T676a

- T676a (5e00b84): `outside.foreign`, 70 entries numbered from the scope-15 base: `call.request_3`,
  `endpoints.verdict`, 31 copied facts (7 calendar, 6 reservations, 12 pos, 2 sales, 4 bank), 34 mirror inputs (each
  issued by the old parse code) and `notify.raise`, `opened`, `rejected`; 2 result files, 16 tests.
- Sections 2.2 and 4.5 name the copied facts by family; the agent listed those the old connector code reads. Left
  out: `calendar.brand_set`, `calendar.rejected`, the pos item facts, the wallet beneficiary facts, the sales
  night-totals facts. `signin.fetch_now`/`fetch_status` are in the `sync` catalog. If `outside_venue` or
  `outside_money` needs one of them (for example `pos.item_set`), the lock grows.

## Notes from T642c

- T642c (d91862b): `money.bank`, the shared fold of the cardpay and payreq facts, about 770 code lines, 12 result
  files, 91 tests; fuzz 124 s locally with a model of its own (15 inputs in 16 by direct fold); ten guard mutations
  each fail a directed test and the fuzz.
- `bank.payreq_reason_set` is internal and evwire finding 15 forbids a system-scope selector folding an internal
  kind, so the fold reads only the seven external facts. **For T645c:** a reason changed alone lives in its own state.
- Old counts kept (2,048 requests, 8,192 kept sales, 2,048 nights); reasons in a 131,072-byte pool (BF1), a reason
  that does not fit is `text_missing` and counted in `n_reason_refused`; `money_bank_reason_room` lets the handler
  refuse first. The `added` fact has no time of its own, so the fold checks only the day range; the handler orders
  the due day against the request day.
- **For T645a:** `cardpay_match_night` and `cardpay_gap` need `money.sales_shared`; the fold exposes
  `money_bank_till_sales` for them. The old reactor cases (react, match, watch, hub, layout) are not ported here; the
  README lists them for the module tasks. The old 600-sale property test uses 150 sales (8,192-slot scan per fold).

## Notes from T631c

- T631c (a47958a): Front's `notify_view`, about 690 lines, 13 result files, 89 tests; all 47 `alerttool` reply
  cases ported by name; fuzz 94 s against a plain-C model of `alerttool`, byte for byte. Six guard mutations all fail
  a directed test; the budget cut (`>` to `>=`) survives the fuzz and is caught only by
  `a_line_ending_exactly_at_the_limit_is_still_shown` (accepted, as T612a's M8/M9).
- The single-subsystem bench cannot resolve `mcp`'s `MCP_CALL_REPLY`, so tests run the handler on hand-built
  states, plus an `alerts` fold cross-check and a bench-plan wiring test beside `mcp` and `alerts`. **For T634b:**
  strict-mode wiring (event without subscriber) is proved there. Answer fields are in the README: tool 0
  `list_notifications`, tool 1 `mark_notification_done`; `from_day` 0 and `to_day` `INT32_MAX` mean not given.
- "note incomplete" now means a stored note outside the pool; the view pages 32 ids per call (512-byte frame
  limit), same output.

## Notes from T612b

- T612b (b04b978): Venue's `assign`, 724 module lines, 8 result files, 53 tests; fuzz 6 m 39 s locally; stateless,
  so three guard mutations (the `TAKEN` guard, `end <= start`, the person-active check) each fail a directed test.
- The note comes with `assign` and `add` and is handled after the row; a refused note keeps the row; the answer
  carries `note_outcome` and `note_reason`, the refusal is a rejected record with command 7 (README lists the
  fields per request). A stored row or default line outside the ranges of the fact that would carry it back is
  refused as `MALFORMED` before emitting (the fuzz found the step refusal; BF1's rule). An unchanged request answers
  `UNCHANGED` where the old reactor emitted nothing. Reserved-byte and shape checks stay in code (D41).
- **For T616b:** `assign` is not yet in `systems/venue/system`. **For T618:** the old-versus-new parity cases.

## Notes from T642e

- T642e (0f00d90): `money.venue`, Money's copy of the Venue calendar, people and shifts facts listed in
  `money.foreign`; 1,370 module lines (port.md estimated 700), 13 result files, 115 tests; fuzz about 2 minutes
  (one kit open, reset per run); six guard mutations each fail a directed test and the fuzz.
- One selector with three parts (calendar, people, roster), since a fold reads only its own selector and the shifts
  view needs the calendar; names and part types are the agent's (no header given). Not copied: brands, series
  records, notes, and the `rejected` facts (not in `money.foreign`). Fold rules follow the merged owners exactly,
  including a 17th row on an event leaving an empty open entry.
- **For T650b/c:** a copy's defaults take `since_utc` from the routed fact's head time; the copy equals its owner
  only if routing keeps the owner's step time. Check it in the wired application.

## Notes from T615b

- T615b (faae920): Venue's `feedback_ask`, 592 module lines, 9 result files, 78 tests; fuzz 90 s locally (the kit
  is chosen by a hash of the whole input, one in sixteen; mutants had inherited the kit choice and a third of runs
  cost 10 ms each); seven guard mutations each fail a directed test and the fuzz.
- Matches `feedback_view`: person 0 is `REFUSED` with reason `NOBODY` (argument errors first); argument texts carry
  no newline; `missing` is 0. Sent back once to use the view's internal-failure wording `the requests are not
  available` (accepted differences 1 and 2 of port.md 6.4), so a client sees one text. `mine` with person 0 stays an
  argument error; `get_request`'s position defaults to the comment count.

## Notes from T642d

- T642d (2e78711): `money.invoices`, 1,072 module lines, 12 result files, 99 tests; fuzz 148 s locally; 28 guard
  mutations each fail a directed test and the fuzz (one dead length guard removed).
- BF1 gives no figure for invoices: the text pool is 524,288 bytes (old 1,572,864), the state 2,134,048 bytes (old
  3,182,624). A text is written in place if it fits its slot's room, else takes new pool bytes, else the slot is
  emptied and `n_refused` counts it; a per-record `text_missing` mask keeps the old "incomplete" for `problems`.
  A `file_added` for a known invoice changes nothing; a `text_set` with no slot or 0 bytes, and a code with a bad
  shape, are counted (the rest of the fact applies).
- **For T646:** `pay_state`, `link_live` and `should_notify` take a caller-built `money_invoices_link` (built from
  `money.ledger_shared` and `money.bank`); the list filters and `cash_candidates` are T646's; the README lists the
  old cases not ported. `text_set` has a 1-byte minimum, so a lone text is not cleared (only a reading, correction,
  mark or payment clears); the reading's `outcome` is stored as given, so the handler keeps it in 2..5.
- **For T651b:** the converter's mapping of the old codes is not checked here.

## Notes from T612d

- T612d (91cda3b): Venue's `view_shifts`, about 1,340 `src` lines, 13 result files, 91 tests; fuzz 7 m 25 s locally
  against a standard-C model that reads the derived data of `shifts`, `venue.calendar` and `venue.people` but never
  calls the view; six guard mutations each fail a directed test and the fuzz; the brand check in the followers count
  is equivalent (`shifts_event_of` already refuses a draft event).
- The catalog names the fields of `staff.answered_shifts` but not their meaning per tool; the README fixes them
  (for T612c): `person` is the person the text names; `my_shifts` lists `call.ticket.person`; the ask's error text
  carries no line end, the view adds it and masks control bytes (tag 8 rule 2); four listing tools say `the staff
  data is not available` when broken, the rest `the change could not be recorded`; text 338 (`note_outcome` past
  4) is unreachable and has a module test.
- `set_position` with `CHANGED`: `holder` not 0 means the position is new (`Added position` against `Changed
  position`). `shifts` (T612a) did not set it, so every change read `Changed position`; fixed by the lead task
  T612e (below).

## Notes from T612c

- T612c (57178a8): Venue's `ask_shifts`, 1,242 module lines, 7 result files, 56 tests; fuzz 212 s locally; six guard
  mutations each fail a directed test and the fuzz (the overflow one only under san).
- Tools 10 to 16 get no answer here: they are `ask_labour`'s (T613c). Tool 17 or higher and non-object arguments get
  `{REFUSED, reason 0}` with `the staff data is not available` (the view's broken text). `list_shifts` with no date
  answers target NONE and the view takes "now" from the step; `list_default_shifts` passes `offset` through.
  `set_position` with a known name and nothing to change answers `{UNCHANGED, position}` and sends nothing (as the
  old tool); a new name goes to `shifts` with position 0, which T612e answers with `holder` 1. `N events on <day>`
  lists only whole entries that fit; an event's stored offsets are copied unchecked and validated by the handler.
  Of the 6.3 texts only #570 is an argument text (tested at noon before the autumn clock change).

## Notes from T643c

- T643c (f7f0a20): Money's `ledger`, 530 module lines, 14 result files, 80 tests; fuzz 142 s locally (the farm left
  it waiting; the kit is chosen by a hash of the whole input); twelve guard mutations each fail a directed test and
  the fuzz.
- `answered_cash_write`: `subject` is the new entry, the voided entry or the count (0 on a refused add or count, the
  entry on a refused void); `night` 0 for a void; `text_bytes` 0. A note that is not valid UTF-8 is stored as
  missing and the line stands (it still counts toward `TEXTS_FULL`). Voiding an entry missing from the order counts
  as before any count (the old line index wrapped to 0). **For T643e:** the till pre-checks on
  `money.sales_shared` are the ask's; the ledger does not read it.
- The balance bound was dropped: the caps keep the balance below about 1.4×10^13, so no state reaches it and the
  difference cannot overflow. Old cases n/a (imports, text parts, the hub, the emit buffer) are listed in the README.

## Notes from T643a

- T643a (e9bf897): Money's `sales`, 575 module lines, 10 result files, 93 tests; fuzz 5 m 11 s on the farm, 147 s
  locally (kit 1 input in 128; large night tables from seeded noise so the fuzz reaches `FULL`); 24 guard mutations,
  22 fail a directed test and the fuzz, 2 equivalent.
- Every accepted step that changes a night also emits `money.sales_night_figures`, only for nights whose figures
  change (at most 2 per receipt). Ported expectations changed accordingly (README); three totals-command cases of
  `sources` dropped (the command is gone), two became stored-fold checks. Stored totals are clamped when dropped; a
  stored source outside 0..2 is published as none.
- **Limit:** the runtime allows 64 emits of one kind per handler, so a mark that turns more than 64 nights final
  publishes only the latest 64; Venue never gets figures for the older ones. Live marks stay far below; **for
  T651a/T651b and the converters:** a converted log must carry figures for every final night itself, not rely on
  one mark. Nights stored out of order are found by the shared binary search (a directed test covers it).

## Notes from T612e (lead fix)

- T612e (1d67ed3): `shifts` answers a `set_position` that creates a position (request position 0, `CHANGED`) with
  `holder` 1, every other answer 0, so `view_shifts` says `Added position` as the old tool did. Three directed tests;
  the fuzz model checks `holder` on every answer; dropping the line fails two directed tests and the fuzz. Changed
  expectation: `put_position_adds_at_the_lowest_free_id` now expects `holder` 1. The fuzz took 16 m 38 s on a
  loaded farm (8 m 49 s locally at T612a).

## Notes from T644c

- T644c (dbc9a00): Money's `pos_ask`, 7 result files, 55 tests; fuzz about 12 s; eight guard mutations each fail a
  directed test and the fuzz.
- A tool number from `POS_TOOLS` to `CALL_TOOL_MAX` and non-object arguments answer broken on `answered_products`
  ("the catalog is not available"). `get_product_change` keeps `offset` when `product_id` is given.
  `remove_category` decides in the ask: only a local category whose add failed becomes a discard request; every
  other answers "not removable" with the old reasons (gone, waiting for its add, empty, holding), so an empty listed
  category is never sent as a change (as the old tool). The old schema, description, bind and buffer cases belong
  to the catalog golden rows and the view (T644d).

## Notes from T671a

- T671a (b84960c): `outside.venue`, 1,096 code lines (port.md estimated 600), selector 520,752 bytes, folding the 13
  Venue facts of `outside.foreign` (7 calendar, 6 reservations); 8 result files, 77 tests; fuzz 256 s locally;
  twelve guard mutations: ten fail a directed test and the fuzz, the blob-search pool guard fails the fuzz only as
  an ASan crash, the pool `used > room` check is equivalent (the owner has the same redundant check).
- Only the texts of outbound changes are kept, in the owner's 229,376-byte pool layout; mirror texts (the tail of
  `reservations.set`) are not copied, as no Outside reader uses them, so the copy never refuses a text the owner
  accepted. Event names and slugs are copied but not read yet (as `money.venue`).
- **For the d1 tasks (`d1_parse`):** port.md 2.1 lists `resv_valid` as a read of the copy, but the old code checks
  the columns of a parsed reply with it and reads no reservation state; it belongs to `d1_parse`.
- The copy's equality with Venue's module is shown against the owner's rules and the old cases (a test may not
  link another system's module); a wired check belongs to T676b/c.

## Notes from T643e

- T643e (515eecb): Money's `ask_cash`, about 1,023 module lines, 8 result files, 96 tests; fuzz 38 s locally (every
  fourth asking call through the kit); six guard mutations each fail a directed test and the fuzz.
- Tools outside 3..10 are dropped without a record. Non-object arguments answer BROKEN with `the cash ledger is not
  available.` (old: `arguments: give a JSON object.`; old test name kept), as the other asks. The till pre-checks
  (moved here from the ledger, T643c) answer NOT_BOOKED with a reason and the view decides isError from it. An
  unknown admission time counts as 0, so every write night is refused and listing defaults clamp to 2000-01-01.
  The balance answer's night is 0 and `night_given` 0 when no `date`. Ledger refusals (not voided, opening not
  first, before a count, full table) are the ledger's; a count note with an empty `pieces` object counts as given.

## Notes from T645a

- T645a (d8a7ee9): Money's `cardpay`, 383 module lines, stateless (reads `money.bank`), 6 result files, 56 tests;
  fuzz 146–170 s locally (first 581 s: kit steps capped at one per 64 runs, the model replays both pairing rounds, a
  prelude puts a till sale and a receipt at the two ends of time); thirteen mutations each fail a directed test and
  the fuzz.
- `cardpay_match_night` and `cardpay_gap` (left by T642c) are here. A rejection's `command` is the old ordinal
  (1 put_sale, 2 put_taken_up_to); the difference and the gap saturate; time distances are unsigned. Tests fold
  `money.sales_shared` directly (the kit cannot host the money catalog). Old cases with no counterpart: wrong version
  or NULL arguments, emit-buffer overflow.
- Accepted weakness: the fuzz's kit counter carries over between runs, so which input takes the kit path depends on
  run order (a saved input still replays). Not checked against real Viva data.

## Notes from T671b

- T671b (af821f9): `outside.money`, 1,121 module lines, 7 result files and 76 tests (with `outside_foreign`'s two
  new tests, +8 files and +78 tests in all); fuzz 443 s locally; ten mutations of the first round and seven of the
  item guards each fail a directed test and the fuzz. Fold rules follow the owners (`pos.items`, `money_sales_shared`,
  `money_bank`, `bank.wallet`); sales nights come from receipts only (the totals facts are not copied).
- Stopped once: `outside.foreign` (T676a) did not list `pos.item_set`, `pos.item_gone`, `pos.item_dropped`, so
  pulled items had no `pos_id`, an UPDATE of one never left the waiting list, and the ADD item-full check saw only
  local items. **Lead ruling:** fixed here, the lock grows: entries 70–72 appended (each line equals its `pos.lock`
  line; head 70 → 73; nothing moved). Changed `outside_foreign` expectations: the count test renamed
  `…_15_with_73_entries`; `the_notify_entries_end_the_list` renamed `the_notify_entries_follow_the_mirror_inputs`;
  new `the_item_facts_end_the_list`.

## Notes from T643d

- T643d (07529ff): Money's `ask_money`, 393 module lines, 6 result files, 46 tests; fuzz 361 s locally; fifteen guard
  mutations each fail a directed test and the fuzz (table in the README).
- Tools 3–10 are `ask_cash`'s (T643e drops tools outside 3..10); tool 11 or more answers BROKEN here. Error texts
  carry no newline (the view adds it); non-object or broken input gets `the money data is not available.` The "has"
  bits live in `ask_money.h` and a test checks they equal the forecast module's part bits. Scratch 266,240 bytes (as
  the Venue asks). The module does not read `money.sales_shared` (no argument check needs it). **For T643f:** the
  four 6.3 "outside the nights" texts and the old `moneytool` case map are in the README.

## Notes from T643h

- T643h (7b43f61): Money's `view_cash_write`, about 1,016 module lines (port.md estimated 780), stateless, 7 result
  files, 91 tests; the write-side `ledgertool` reply cases run through the whole chain (`ask_cash`, `ledger`, the
  view, `call.reply`); fuzz 225 s locally against a plain-C model of the old behaviour (it found a `night + 1`
  overflow, fixed); three guard mutations each fail a directed test and the fuzz.
- The answer has no "difference before" field: the view derives it from the entry's signed amount and its place in
  the book's order (the weakest derivation; model and directed tests cover it). The blocking night for a count uses
  `money_ledger_shared_last_night_not_voided` (as the ledger decides), which differs from the old scan only for books
  not ordered by night. The nearly-full warning counts the 262,144-byte text pool (BF1), so it fires earlier on text
  bytes than the old tool. `NOT_BOOKED` is an error except "no receipts" and "no cash"; broken answers print `Not
  added`, `Not voided` or `Not recorded: the change could not be recorded.` per tool.

## Notes from T643g

- T643g (fe3deba): Money's `view_cash_books`, about 1,245 module lines (port.md estimated 860), stateless, 9 result
  files, 78 tests; the old expected strings ported, the 400-entry story reproduced byte for byte; fuzz 223 s locally
  (the model checks the whole summary and each list line's skeleton, not each full line); four guard mutations
  each fail a directed test, two of them also the fuzz; a fifth is equivalent.
- Argument and internal-failure texts get their line feed here (`ask_cash` emits none). Anything the old tool never
  met (a tool outside 3..6, an unknown outcome, a bad tail length, a `READ` with a tail, a range over 366 nights or
  outside 0..47,481, a field past its range, a missing selector or scratch) prints `the cash ledger is not
  available.` with `isError`. The nearly-full warning counts the 256 KiB text pool (BF1). The module uses 6,688
  bytes of scratch (512-byte frame limit).

## Notes from T644b

- T644b (561d5e1): Money's `pos.changes`, stateless (reads `pos.menu` through `items`), about 1,630 lines, 11 result
  files, 136 tests; handles the five requests, the four results and the three category-list inputs (`put_group`
  stays with `items`); fuzz about 80 s; twelve guard mutations each fail a directed test and the fuzz; shape E tests
  on all four result inputs.
- **For T644d/e:** a request ends in `answered_products` or `answered_categories`, emitted last; the old `NO_CHANGE`
  is `UNCHANGED` with `reason` `NO_CHANGE` (the `rejected` fact still stored); a missing menu answers `BROKEN` with
  `pos_ask`'s text. A stored `rev` at `UINT32_MAX` is refused with `CHANGES_FULL` (the old code wrapped to 0); a
  stored item `n_groups` above 4 is read as 4. A non-zero reserved word in a result is T3's unknown value (closes the
  waiting change); the layout check refuses such a record at delivery, so only a direct test reaches it.

## Notes from T645c

- T645c (c272b43): Money's `payreq`, about 976 module lines, 10 result files, 93 tests; fuzz about 80 s on the farm;
  six guard mutations each fail a directed test and the fuzz. Reads `money.sales_shared` and `money.ledger_shared`
  besides the row's dependencies (the card gap and the link prediction need them). Sent back once: its own card-gap
  copy is replaced by `cardpay_gap` (T645a; the border check accepts the call). A gap past int64 is now capped, not
  "no gap": `gap_on_a_stored_viva_amount_past_the_limit_is_refused` and `…_card_total_past_the_limit_is_refused`
  expect one raise of INT64_MAX (names kept).
- `link_reasons` predicts what `invoices` (T646a) decides; the README states the rule. **For T646a:** check it
  against your module. Invoice ids 0 or above 8192 answer UNKNOWN and nothing goes to Invoices. `notify.opened` marks
  the pair raised even when nothing is pending (the converter delivers opened notifications for old raises); the
  pending table holds 32 raises, nothing is raised when it is full. Answers set `module_reason` and leave `refusal`
  0; without the bank book the answer is BROKEN / NOT_RECORDED; a malformed `call` is dropped (AF2). Overdue is a
  date check (D11). Two required test names were over 64 characters and were shortened.

## Notes from T643f

- T643f (bee123e): Money's `view_money`, 761 code lines, stateless, no scratch; reproduces every `moneytool` reply
  text of `get_night_income`, `list_income` and `set_night_forecast`; 7 result files, 66 tests; fuzz about 6 minutes
  on the farm against a model from `moneytool` (1 input in 64 through the kit). No mutation check (stateless).
- Sums and differences saturate (T1); the percent halves both operands once the divisor reaches 2^53 (the old
  `rest*1000` wraps there; the text is the old one below 2^53 cents). An unknown head time counts as the epoch; the
  night of a set answer is clamped to 1970-01-01..2199-12-31; event names are raw bytes (D43); at most 8 events per
  night, a line names 4 and counts the rest. Answers the ask cannot give print `the money data is not available.`
  `sixty_two_nights_are_accepted_and_sixty_three_refused` renamed `…_listed_and_sixty_three_answer_broken` (the
  refusal text is `ask_money`'s).
- **For T650b:** the view reads `money.sales_shared` (819,232 bytes), `money.venue` and `money.forecast` on every
  answer, `BAD_ARGUMENTS` included; count it in the step budget (AW4).

## Notes from T671c

- T671c (05d5a24): `outside.status`, about 330 code lines, 6 result files, 61 tests (one per entry, eight entries,
  and `starts_empty_after_rt_started`); fuzz a few seconds (it found a `d1.ended` with an unknown operation and an
  APPLIED/FAILED verdict not flagged as a bad answer, fixed); eight guard mutations each fail a directed test and the
  fuzz. No header was given: the header, state and the selectors `outside_status_adapter_of` and
  `outside_status_line_of` are the agent's; the success/failure rules for `ended` records are in the README.
  `rt.started` empties the status but keeps an open call (D14).
- **Differences from the old status (for T675b and the Outside parity cases T678, to accept or close):** d1's
  `skipped` accumulates across pages (the old status showed the last completed pull per stream; exact equality needs
  the pull total in the catalog); a viva `SALES` `TOO_LARGE` that the old code absorbed by halving the window is a
  failure here; an iCash re-login turned UNAUTHORIZED past its limit is not visible; a receipt skipped after three
  failed fetches is not counted. Each needs a sync module's own state, which a fold-only module cannot read; the
  sync tasks (T672a, T673a, T674a) may carry them in their `<sub>.ended` if the status must match.

## Notes from T672a

- T672a (6e57fa9): Outside's `icash_sync`, 1,471 lines, 15 result files and 186 tests, plus 8 catalog tests. The
  agent stopped once on two gaps; the lead ruled BG. `outside.icash` grows by `icash.listed`, `icash.queued` and
  `icash.refusal_text` (13–15, nothing moved).
- Changed catalog expectations (BG): the past-the-last-kind check is `ICASH_REFUSAL_TEXT+1`;
  `lock_ends_with_the_head_of_thirteen_hashes` is `…_sixteen_hashes`; the border test's internal list grew from 3 to
  6; the no-time/no-secret loop covers the three new entries.
- Fuzz: through the kit it ran 144 runs/s (each kit step checksums 770 KB of copies twice), so it calls the
  handlers through a small host of its own that checks the emit table and each output's layout and values; the
  kit path is covered by the directed tests (accepted). It runs in about 7 s. Eight guard mutations each fail a
  directed test and the fuzz.
- Scene timings are one second later than the old ones (a count set outside a tick starts at the next tick); a
  malformed listing is dropped; a result is emitted before `icash.ended`. **For T676b:** `sync.run_wanted` is
  fold-only here and must be bound. **For T672c/T672d:** emit `icash.refusal_text` before `outcall.result` and
  `icash.listed` per chunk (BG1–BG3).

## Notes from T647b

- T647b (f9fcfa2): Money's `recon`, 1,425 module lines, 12 result files, 99 tests; fuzz about a minute on the farm
  against a plain-C model (1 run in 64 through the kit); six guard mutations each fail a directed test and the fuzz
  (the sum-overflow guards are unreachable by the fuzz, since the fold caps amounts at 10^10; directed tests cover
  them).
- The catalog has no recon request kind, so the old reactor's decisions are pure functions `recon_member_check` and
  `recon_dissolve_check` taking a draft of up to 1,024 facts. **For T648a/T648b:** call them. **For the wiring:**
  the caller passes each bank line's facts (T647a) and the closed months (T647d).
- Notes and dissolve reasons arrive whole (D10), so the old text-part codes 12 and 13 are never returned; a missing
  text comes only from the converter; a text to a slot that already holds one is ignored. New refusals: money dated
  outside 2000–2099, and a text with a control byte. Signatures changed (`recon_matches_of` takes a `recon_ref`;
  `recon_transit` lost two NULL-only arguments; open money is `recon_open_cash` then `recon_open_line`). The replay
  test expects 15 events and 4 rejections (old 17 and 5: no text parts).

## Notes from T647c

- T647c (d9376de): Money's `fiscal`, 1,280 module lines, 11 result files, 109 tests; fuzz about 95 s on the farm;
  ten guard mutations each fail a directed test and the fuzz.
- **For T647d:** fiscal folds `books.monthend_closed` and `books.monthend_reopened` itself into one bit per month for
  2000–2099, checking only that the day is a valid first of a month; monthend must agree.
- Requests are answered with `books.answered_devices`: `added` is 1 for any request with device 0, even a refused
  one; out-of-range values are written as 0; `refusal` and `figures_given` are unused; a missing book answers
  BROKEN. A nonzero fixed field (vendor, register, mirror, serial, memory) overrides the held one and can be
  refused FIXED; the `given` bits cover label, POS register, from and to. The field `ok` is `in_order` (no
  two-letter names); `two_commands_and_three_facts_are_declared` renamed `two_requests_and_…`.

## Notes from T644d

- T644d (0a7ee82): Money's `view_products`, 753 module lines, 9 result files, 76 tests; fuzz 404 s locally; nine guard
  mutations each fail a directed test, seven also the fuzz (the budget `>` to `>=` edge and the head line of a
  failed category change are caught only by directed tests, accepted as before).
- Replies have no closing line feed (the old `postool` wrote none; the ledger and shift views add one because their
  old tools did). `get_product_change` for a product the menu no longer holds answers the broken text with
  `is_error` (old: nothing; no live chain reaches it). Only combinations the ask and `changes` can emit are accepted;
  others give the broken text. `BAD_ARGUMENTS`/`BROKEN` tails are written unmasked (the asks echo no user bytes);
  user texts use `ROWS_MASK_SPACE`.
- **For T650b:** a 400-product list makes a reply tail of about 60 KB; the bench needed `step_bytes` 131,072. Size
  Money's step for this `call.reply`. **For T644e:** follow the same choices for the category tools.

## Notes from T647a

- T647a (e92c6fc): Money's `books.bankbook`, 1,838 code lines (port.md estimated 1,280), book 2,558,048 bytes with a
  1 MiB text pool; 13 result files, 88 tests; fuzz 336 s locally (the farm left it queued); seven guard mutations:
  six fail a directed test and the fuzz, the T1 clamp on the line count fails two stored-value tests only (the fuzz
  never stores counts past the arrays).
- Voids: the module exports the decision functions for the planner (T648b) and folds `voided`; it handles no void
  request. An update to a held statement only replaces its file (no "changed" refusal); attaching a file to a voided
  statement is allowed and emits `statement_set` with `void_reason` 0 while the fold keeps the void (as the old
  module). Texts arrive whole: invalid UTF-8 is left out quietly; a control byte or a party account not upper-case
  letters and digits stops that text and the ones after it. An IBAN left out of a change keeps the held one.
- **Closed months, three readers:** bankbook keeps its own list of up to 240 months, fiscal (T647c) a bit per month
  2000–2099, both from `monthend_closed`/`monthend_reopened`. **For T647d:** the owner of those facts must agree with
  both readings (same months, first-of-month days); report any case where they would differ.

## Notes from T646a

- T646a (acd07b4): Money's `invoices.invoices`, 1,136 module lines, 9 result files, 78 tests; fuzz 352 s locally
  (the farm took about 13 minutes); sixteen guard mutations each fail a directed test and the fuzz (the fuzz presets
  raw records, squeezes the pool, sends well-formed readings).
- Text that is not valid UTF-8 is refused BAD_FIELD; TEXTS_FULL counts text that fits a record's existing slot; the
  top-up of missing texts applies to files only; an unlink involving a cancelled request answers with no request
  number; `INVOICES_FIXED_*` sizes live in `src/invoices_glue.h` (the catalog has no `_BYTES` constants).
- `payreq`'s `link_reasons` (T645c) matches in rule and order (UNKNOWN, unchanged if paid by this request,
  NOT_PAYABLE, ALREADY_LINKED); invoices also checks UNUSABLE (a cancelled request) before ALREADY_LINKED, which a
  just-created request cannot be. **For T650b/T650c:** invoices answers UNKNOWN when the referenced request is not
  yet in `money.bank`, so `payreq` must emit `bank.payreq_added` before `invoices.set_payment` in the same step
  (runtime rule 1 then folds it first); check it in the wired application.

## Notes from T675b

- T675b (312860d): Outside's `sync_view`, 350 module lines, 8 result files, 48 tests; fuzz 208 s locally; four guard
  mutations fail a directed test and the fuzz, two (the skipped-records rule, the time clamp) a directed test only.
- Adapter names `pos`, `access`, `website`, `viva` (a systems bit is the adapter index); change counts: `pos` from
  `outside.money` (changes plus categories, saturating), `website` from `outside.venue`, `access` and `viva` 0.
  Texts that cannot occur (the unbound error, "no outside systems are connected") are not printed; a broken stored
  answer gives `Failed: the sync status is not available.` as an error.
- **Differences for the Outside parity cases (T678), old and new text in the README:** T671c's four (d1 skipped
  accumulates, viva `TOO_LARGE` is a failure, iCash re-login and skipped receipts not visible); counts are read live
  at answer time, not at the sync module's last tick; the old "not available"/"no systems" texts no longer occur.

## Notes from T673c

- T673c (ef108ee): Outside's `d1_parse`, 1,929 module lines, 15 result files and 105 tests, plus 4 catalog tests;
  fuzz `d1_parse_fuzz` and `d1_values_fuzz` pass on the farm (154 s locally); nine guard mutations (`resv_valid` and
  the BH2 claim check among them) each fail a directed test and the fuzz.
- BH1: `d1.parse_slice` (kind 8205, 56 bytes) appended to `outside.d1` (lock head 13 → 14); each tick emits one and
  the next slice is read in its own step; a 200-row series page walks from its blob (inline it is `BAD_ANSWER`).
  BH2: a table of the last 4 calls; an operation outside 1..7 is not claimed.
- The 11 per-put folds of 4.7 are replaced by a refusal range from a step's input to its closing `parse_next` or
  `result` (it kept the module under 2,000 lines). Between slices it also covers other modules' records numbered in
  that gap, whose routed refusal makes one more read: 4.7's "a cost of one page and never a wrong state". The ranges
  assume a step's outputs are numbered right after its input, as the kit does. Two ranges are kept; refusals of
  check or push puts pull nothing again.
- Moved to `d1_request` (T673b): the text parts, e-mail, manage-token and key-text cases. Brands come from the
  instance's initial state; a FAILED reason rides in the change result's `reserved_tail`; `phase` is always 0.

## Notes from T647d

- T647d (96eda12): Money's `monthend`, 928 code lines, 11 result files, 76 tests; fuzz about 1 m 40 s on the farm
  against a plain-C model; ten guard mutations each fail a directed test and the fuzz.
- No close handler here: the close request carries only the month and its figures belong to `monthcheck`, so the
  module exports `monthend_close_check` (**for T647e**) and `monthend_closed_months` (for recon's caller). Confirm
  and reopen answer on the status view, set-class on the P&L view; a withdraw's answer names the action withdrawn;
  the old class case for a set `reserved2` is now a wrong EIK length.
- Closed months: monthend accepts a first of a month in 2000-01..2099-12 not after the step's local month, with a
  person, a known time and (reopen) a note of 1–56 printable characters. `fiscal` and `bankbook` take any first of
  a month in 2000–2099, so they differ only on facts monthend never emits (it counts them rejected). Monthend keeps a
  row for every month ever closed and refuses a 241st (bankbook counts only months closed now; fiscal has no limit):
  twenty years of closes.

## Notes from T613a

- T613a (e35bbaf): Venue's `contracts`, 1,997 code lines (limit 2,000), 14 result files, 97 tests; twelve guard
  mutations: eleven fail a directed test and the fuzz, M9 (the fold's underflow guard) a directed test only (the
  handler refuses first).
- **Fuzz over the 10-minute standard under load:** `-seed=1 -runs=200000` is clean, 8 to 15 minutes locally depending
  on machine load (final run 11 m 26 s with nine agents building); trimmed four times. Accepted by the lead, as
  T612a's; listed for the owner below.
- All computations live here (findings, fingerprint, staffing, coverage, holidays, norms) for `labourwatch`,
  `ask_labour` and `view_report` (**T613b–d:** use these selectors). Coverage reads `venue_money`. `approve` refuses
  an unknown or non-positive step time as `BAD_FIELD` and more than 256 rows as `FULL`; a schedule row starting
  before 0 is refused; stored time arithmetic is clamped. **For T613e:** `answered_records` fields are in the README
  (`shifts` 1 when a contract is new).
- Changed old-test readings: `without_the_fiscal_slice_every_register_is_incomplete` expects `contracts_coverage`
  without a money copy to answer false; the old `put_planned` cases test the fold of `planned_set` and `approve`
  (the approval carries the month's rows); `a_gap_or_a_row_out_of_order_is_staging` is `STAGING` on `approve`.

## Notes from T644e

- T644e (066fd56): Money's `view_categories`, 750 code lines, stateless with a 2,048-byte scratch, 8 result files,
  57 tests; fuzz 222 s locally (1 input in 16 a big menu aimed at the two long lists); ten guard mutations each fail
  a directed test, nine also the fuzz (the budget `>` to `>=` edge only directed, as in `view_products`).
- `UNCHANGED` only for `update_category`; `remove_category` takes `DROPPED`, `REFUSED`, `NOT_REMOVABLE`; other
  pairings give the broken text. `NOT_REMOVABLE` needs a reason 1..4 and a category the menu holds (the old tool
  refused an unknown category in the argument check). `list_categories` has no text budget (as old); the two
  product lists keep the old 24,000-byte budget (128 reserved), both edges pinned. Cyrillic back-office text is
  written as octal escapes (the border check rejects non-ASCII source).

## Notes from T645d

- T645d (0073b43): Money's `bank_ask`, 895 module lines, 6 result files, 61 tests; fuzz 369 s on the farm (about
  100 s locally; up to 12 stored fields set to extremes before each call; 1 input in 256 through the kit); sixteen
  guard mutations each fail a directed test and the fuzz.
- Reads `money.ledger_shared` (a voided cash payment) and `bank.wallet` (`beneficiary_id`) besides the row's
  dependencies. An IBAN mismatch refusal carries the invoice's IBAN as text and the request's in `iban`. Refused
  here as `NOT_VALID` with `payreq`'s reason code (the old code sent them on): a stored beneficiary IBAN shorter than
  15, a default paid day outside 2000–2099. An unknown call time counts as 1970; the card range is clamped to
  2099-12-31; tools 6 and above and non-object arguments answer BROKEN; an unknown stored request status reads as
  cancelled (as old).

## Notes from T672c

- T672c (f797663): Outside's `icash_parse_menu`, 1,935 module lines, 12 result files and 107 tests, plus 3 catalog
  tests; fuzz 200,000 runs clean; six guard mutations each fail a directed test and the fuzz (the room mutant only
  after the fuzz gained pages of valid rows, since a second guard turns the overflow into a MALFORMED result).
- BH1: `icash.parse_slice` appended (lock head 16 → 17); changed catalog expectations:
  `…_sixteen_hashes` → `…_seventeen_hashes`, the internal list 6 → 7, `icash_values_fuzz` `OWN_ENTRIES` 8 → 9.
  BH2: a go table of 4 entries; BG2: `icash.refusal_text` only for `CHANGE_REFUSED`; a login is judged from capture
  rules 1 (`status`) and 2 (`error_message`); `phase` is 0; a walk's result has `retry_after_s` 0.
- Weak points, accepted for iCash (pages are at most 100 rows, two slices; one call in flight per service): every
  slice re-parses the page from its start (work grows with the square of the page over up to 13 slices); with two
  budget guards a budget bug shows as a malformed page, not a crash; a fifth go overwrites the oldest silently.
  **For T672d:** resume each slice at its stored offset rather than re-parse, if the receipts pages are larger.

## Notes from T613b

- T613b (5781005): Venue's `staff.labourwatch`, 568 code lines, 7 result files, 47 tests; fuzz about 2 minutes on the
  farm (63 s locally; the model reads `contracts`' public functions, never `labourwatch`); thirteen guard mutations
  each fail a directed test and the fuzz.
- The raised set stores whole (kind, 16-byte subject) pairs, up to 2,048 (Front's `NOTIFY_CAP`), answering exactly
  what the old `notify_raised` did (a labour subject has no fixed range for a bit-per-day set). A subject not in the
  expected layout counts in `n_ignored`; nothing is raised while all 32 pending slots are full; `notify.opened`
  marks a pair raised even when not pending (as payreq). The eight old watch tests are kept by name: they feed back
  Front's `notify.opened` before the next tick, and "final up to a date" is the night's `final` mark. Two required
  test names over 64 characters were shortened as T645c's. **For T616b:** wire it into Venue's system.

## Notes from T647e

- T647e (2cc83b8): Money's `monthcheck`, 1,526 code lines, 12 result files, 93 tests; fuzz 558 s on the farm with
  build and queue (about 220 s locally; direct path only, the kit path by directed tests); seven guard mutations
  each fail a directed test and the fuzz.
- After T647d it reads `books.book` (bankbook) and `books.months` (monthend) instead of folding them, uses
  `monthend_close_check`, and owns the `books.monthend_close` handler; its own state is only the raise book (43,336
  bytes). Close: a call that does not hold gets no answer; a set `reserved` is `BAD_FIELD` before monthend's check;
  a month entirely before the books is `BAD_MONTH` with no item list; open items are `NOT_MARKED` with `not_ready`
  (bit 0 is item 1, items 1–8); the checklist is checked before `TOO_EARLY` and `FULL` (old order); an uncomputable
  checklist or figures answer `BROKEN` with no rejected fact (not reached by the fuzz).

## Notes from T673a

- T673a (fa126a0): Outside's `d1_sync`, 1,038 code lines, 12 result files, 120 tests; fuzz about 1 s locally (up to 12
  stored records with extreme values first; plain-C model); ten guard mutations each fail a directed test and the
  fuzz. Follows `icash_sync` (T672a).
- `since_utc` (a data time in 4.7's table) is in the old code the start of the call in flight; it is the 120 s
  give-up count here. One call per tick (the old "chain every call in one instant" cases wait one second longer); a
  stale call ends `TIMEOUT` with a back-off (the old code started a new call); not configured stops calls until
  `sync.run_wanted` or a restart (4.7 lists no retry for d1); a restart clears all but the open call and its record
  of sent changes, so the table is read again and a waiting change starts with `CHECK`.
- The five-unsure round limit and spotting a reservation deleted outside live in `d1_parse` (checked by the lead:
  `D1_PARSE_PUSH_ROUNDS_MAX` 5, the missing-row drop, as the old `d1wire_finish.c`); the forward of `FAILED` and the
  reconcile calls are tested here. A website `FAILED` with an empty reason would make a `resv.fail` Venue rejects
  (only a corrupted answer can).

## Notes from T673b

- T673b (6574cf0): Outside's `d1_request`, 798 module lines, 7 result files, 56 tests; fuzz 140 s locally (1 input in
  32 through the kit, about 30 ms each under san); twelve guard mutations each fail a directed test and the fuzz.
- Sent back once: it used service 2 (the old d1 adapter number). **The service is per `outcall.queue` instance and
  each connector subsystem has its own queue (host D14, 3.8), so every connector uses service 1** (`d1_sync`,
  `icash_sync`, Front's key fetch). Now `D1_REQUEST_SERVICE` 1; the refuse test's wrong service is 0 (and 2).
  **For T672b, T674a, T674b:** service 1. Lead fix: `d1_parse`'s test bench `BENCH_SERVICE` 2 → 1 (the module
  checks no service; cosmetic).
- Every build failure answers `outcall.result` REFUSED (as the old builder). The old account, database, token,
  key-length and brand checks are gone (the driver fills the secrets; a manage key of the wrong length is used as
  given). `a_three_part_note_is_sent_whole_from_part_zero` now means a long note (up to 1,023 bytes) goes whole. The
  16,384-byte body limit is unreachable (`outside.venue` caps stored text lengths); a test proves the largest fit.

## Notes from T646c

- T646c (76cf0ae): Money's `invoices.ask`, 992 module lines, 5 result files, 37 tests; fuzz 296 s locally (the farm
  held the final version over 14 minutes; stored `money.invoices` records with extreme values are folded through
  that module's own folds before each call); twelve guard mutations each fail a directed test and the fuzz.
- `[]` as arguments answers BROKEN (old: "arguments: give a JSON object."), as the other asks; with a selector
  missing the argument checks run first, then BROKEN (as old); a tool from 9 up answers BROKEN on `answered_list`;
  `get` by md5 resolves here (the first invoice with that checksum, or 0). **For T646d:** the list filters and cash
  candidates are passed to the view as given; the old reply, table, bind and example cases are the view's.

## Notes from T648a

- T648a (c4fc05e): Money's `books.rules`, 1,129 lines, 7 result files, 64 tests; fuzz 287 s locally (9–10 minutes on
  the farm with queueing); five window and limit mutations each fail a directed test and the fuzz.
- The module answers only `books.suggest`; planning is exported as functions. **For T648b:** call them for
  `books.apply_suggestions`; open amounts subtract a draft of members accepted in the same step; the old `apply_*`
  cases (matches made once, refusals, the 200 cap) are yours. `count` is the items in the range, `item` those with a
  suggestion; request fields are echoed when in range, else 0. A bad call or a nonzero reserved byte gets no
  answer; a missing read answers `BROKEN`. Equal bank lines tie-break by position; source 0 is bank lines; an amount
  outside its range counts as not given. The old month arithmetic for in-transit transfers is kept (a stored day
  outside 2000–2099 counts as in transit). **For T649b:** paging with `offset` is not checked here.

## Notes from T646b

- T646b (9c30a83): Money's `invoices.watch`, 563 module lines, 7 result files, 57 tests; fuzz 85 s locally; 19
  mutations, 18 fail a directed test and the fuzz, one (`time_us < 0` for `< 1e6`) equivalent (today becomes day 0
  and no due day comes before it).
- The raise book keeps one bit per invoice (8,192) and 32 pending slots; a title that is not printable raises nothing
  and ends that tick's scan (as old); nothing is raised while pending is full (a saturating count); `notify.opened`
  marks an invoice raised even when not pending (as payreq and labourwatch); a routed refusal is answered only for a
  nonzero seq from this system matching a valid pending entry. Two required test names over 64 characters were
  shortened as T645c's.

## Notes from T613c

- T613c (99c3e73): Venue's `ask_labour`, 1,028 code lines, 6 result files, 47 tests; fuzz 183 s locally (the farm took
  over 15 minutes); eight guard mutations each fail a directed test, seven also the fuzz (the rows' tie order only
  `a_double_booking_keeps_the_order_of_the_fingerprint`).
- Approval refused by rule findings answers REFUSED with no text; `shifts` carries the blocking findings, `minutes`
  the broken rules, and the view renders the list. Coverage: one night `{date, 0}`, a range `{from, to}`, default
  `{0, 0}`. A step time unknown or outside 2000–2099 gives no default month ("month: required."); non-object
  arguments get the internal-failure answer; end_date against start_date is the handler's (BAD_DATE, as old);
  approval sends at most 256 rows (a 257th answers store-full).
- **Known limit (recorded):** approval rows are ordered by start, person, position and slot only; a person booked
  twice at the same start, position and slot gives tied rows, and `contracts` requires strictly increasing rows, so
  that month cannot be approved. `assign` refuses such a booking (`TWICE`), so only a converted old state can hold
  one; ties are ordered as the fingerprint does.

## Notes from T613e

- T613e (2651498): Venue's `view_records`, 992 code lines, 10 result files, 79 tests; fuzz 468 s locally against a
  plain-C model; fourteen guard mutations each fail a directed test, thirteen also the fuzz (the budget `>` to `>=`
  only directed).
- The overlap refusal's old text names the other contract and the first shared day; the view reads them from
  `shifts` and `month_day` when set, else `the change is not valid (reason 4)`. Text 528: the view expects
  `REFUSED` reason 0 with the month and recomputes the blocking findings from state (falls back to 441 or 326). Any
  other tool gets the broken text; stored times outside 0..84,005 days are clamped. `shifts_of_person` orders ties
  by event, position, slot; the old tool by position, slot, event, so the view sorts again.
- **Gaps, fixed by the lead task T613f (below):** the schedule export's `approved_on` column is empty (the approval
  fact has no time, D11); the answer fields of the overlap refusal and of text 528 were read without `ask_labour`
  (T613c) merged.

## Notes from T645e

- T645e (d87d6ce): Money's `bank.view_card`, about 966 code lines (port.md estimated 680), 10 result files, 66 tests;
  fuzz 221 s locally against a plain-C model of the old `banktool` (it reads the owners' selectors and
  `cardpay_match_night`); ten guard mutations each fail a directed test, seven also the fuzz (the three exact-last-
  byte budget edges only `view_card_exact_test.c`, as the other views).
- "Tonight" from the head time (unknown counts as 1970), as `bank_ask`. A record the old tool never met prints `the
  bank tools are not available.` (a tool above 1, another outcome, a bad text length, a day outside 2000–2099, more
  than 62 nights, `dates_given` above 3, `include_archived` above 1, a missing selector or scratch). `INT64_MIN` in
  the difference text saturates to `INT64_MAX`; wallet amounts of `INT64_MIN` print whole (the old code overflowed).
  **For T650b:** wire the view's `reads` and `scratch`.

## Notes from T613d

- T613d (0a88177, resumed 2026-12-05): Venue's `view_report`, 1,655 code lines, 9 result files, 41 tests; fuzz
  505 s locally against a plain-C model. No mutation check: the view keeps no state; its guards are covered by
  directed tests and the fuzz model. The ported coverage case `without_the_fiscal_records_every_register_is_
  incomplete` is now `without_the_money_copy_no_night_counts` (README).
- Lead reading: every request value is range-checked before use (days 10,957..47,481 by `day_holds`, at most
  `VIEW_REPORT_MONTHS_MAX` months and `VIEW_REPORT_NIGHTS_MAX` nights); a missing selector or scratch answers the
  broken text.
- Whole tree at 04313e8: 2,319 result files and 19,226 tests per mode, all pass.
- Club request R-2 ("1 nights") needed no code: fixed by e34e863 on 2026-11-30 and deployed in 57b2879. R-1 is
  served by `pos add_category` (T272). R-5 (receipt lines and product mix) is planned for the new code (lane B).

## Notes from T672d

- T672d (7648f44, resumed 2026-12-05): Outside's `icash_parse_receipts`, 1,758 code lines, 9 result files, 80 tests;
  fuzz 308 s locally, now also over whole listing pages of 65 to 160 rows walked slice by slice. Eight guard
  mutations each failed a directed test and the fuzz (run by the first contributor, before the page extension;
  not re-run).
- Choices where the design was silent (README): a slice flushes its last chunk under 16 ids; the table of
  `outcall.go`s holds 4, a fifth overwrites the oldest; rows left after the 13th slice are MALFORMED and that
  slice's puts stand; `commands` of a resumed slice is rebuilt from stored progress.
- Lead reading: stored offset, rows and phase are range-checked before a slice is asked for; the slice counter
  saturates; `rt.started` closes an open walk and clears the go table (V1).
- **For R-5 (club request, receipt lines and product mix):** this parser emits `money.sales_receipt` only; the
  lines of a `get-operation` answer are read and dropped. R-5 adds a stored fact for lines and is designed after
  T676b (lane B).
- Whole tree at 4520453: 2,328 result files and 19,306 tests per mode, all pass.

## Performance lane (2026-12-05)

- The owner, 2026-12-05: "we seem a bit too slow and disk heavy than we should. I think we can have the same
  reliability for less resources". A fourth lane measures and proposes; `plan/wave5/perf.md` (P701, e9cd1de) is
  its first report, tools in `tools/bench/perf`. No product code changed.
- Measured: 8.5 syncs a writing call (4.25 groups, two syncs each) against about 1 today, so 45 calls a second on a
  real file against 331 (the 22 of the phase 3 checkpoint included the runner's rest ticks); the request stored
  five times and the reply three; verifying replay 118 records a second, 98% of it a bytewise CRC over all
  1.47 MB of state about six times a record; idle 76 MB a day (the checkpoint's 90 MB scaled the COMMIT wrongly)
  and two syncs every second.
- Lead's order, product code waiting for the owner's go on the figures: P702 (word digest in the replay guard),
  P703 (`http.closed` rides in the next group), the tick change after its design (P704d, `perf-ticks.md`, which
  would overturn ruling G10), P705 (a reply stored once in Front), P707, P708, P709, P706 last (it touches every
  ask glue, so after the port's modules are written). P710 to P713 (file format 2, a call in one group) come back
  to the owner with measured figures after those.
- Whole tree at 3100359: 2,333 result files and 19,332 tests per mode, all pass.

## Notes from T613f

- T613f (5a19f5b, resumed 2026-12-05): `contracts`' fold of its own approval keeps the approval's local day from
  the head time (`contracts_approved_on`; the book grows from 280,864 to 281,824 bytes); `view_records` fills the
  export's `approved_on`. An overlap refusal now names the other contract in `shifts` and the first shared day in
  `month_day`; `ask_labour` answers it as REFUSED/OVERLAP with those fields (it was BAD_ARGUMENTS with ready text)
  and the view writes the old text. Text 528 needed no change.
- `contracts` is at 1,999 of 2,000 code lines; the lines were paid for in `contracts_valid.c`. Its fuzz took 668 s
  locally (over the 10-minute standard, as noted for T613a under "Open for the owner").
- Changed expectations: `a_step_older_than_the_last_is_handled` counts 2 approvals (a re-approval on another day is
  placed again, as the old tool did); five `ask_labour` overlap checks expect fields instead of text.
- Eight guard mutations each fail a directed test and the fuzz (the first-shared-day mutation only after a quarter
  of the fuzz's `set_contract` calls were aimed at held contracts).
- **Left:** `view_report` could print the old "approved <date>" line from `contracts_approved_on` (follow-up, with
  the labour parity cases T618c).
- Whole tree at 50b05ee: 2,335 result files and 19,343 tests per mode, all pass.

## Notes from T648b

- T648b (49a5a74, resumed 2026-12-05): `systems/money/books/planner`, the stateless module that answers the old
  `booktool`'s `apply_suggestions`, `match`, `unmatch` and `void`. 1,616 code lines; 8 result files and 41 tests.
  Fuzz against a plain-C model of the old tool (fee matches, voids, unmatches) plus wild requests after folds of
  extreme records; six guard mutations each fail a directed test and the fuzz (the mutated fuzz runs were local:
  machine load).
- **Apply stops at 64 records a step** (`EV_MAX_MOST`) and the answer's `item` says where to go on; the old cap of
  200 attempts is kept but 200 made matches no longer fit one step. **For T648d and the view:** a caller that wants
  the old behaviour calls again from `item`. **For T652 (parity):** an apply over more than 64 records is two calls.
- **Copies of the owners' rules:** `planner_predict.c` predicts payment links and paid marks with copies of the
  rules of `invoices` and `bank`. A link the owner would refuse is still sent, so the owner stores its rejection,
  and the member is marked `WARNED`. A change of an owner's rule must change the copy: **for T652**, a parity case
  per predicted refusal; a differential test against the owners' functions is owed (follow-up).
- The planner adds the reason member of a match itself; the note travels on that member, as `recon` requires.
- **For T648d (`ask_match`):** the old tool's argument rules (each needs a reason, a match needs money) are yours;
  the planner answers an `each` match without money `DONE` with count 0.
- Possibly wrong, as the old tool is: a line of exactly `INT64_MIN` is refused as "nothing open" (`HELD`), not as
  an invalid amount (the fuzz model reproduces it).
- Whole tree at a5efcb80: 2,343 result files and 19,384 tests per mode, all pass.

## Notes from T672b

- T672b (25c89f79, resumed 2026-12-05): `systems/outside/icash/icash_request`, the old iCash request builder as one
  pure module (736 code lines; 9 result files, 74 tests). On an `outcall.go` of service 1 it emits the signed
  `outcall.request`, or answers the go itself with an `outcall.result`. The signed head is a `lib/fmt/cred` template
  and the session id is the driver's (`TAKEN data.session_id`): `no_secret_in_any_event`.
- **Who logs in (the design was silent; the lead accepts the choice):** the request module. A go without a session
  emits its own `outcall.want` of `LOGIN` and is answered `REFUSED` with `SESSION_LOST`, which `icash_sync` counts
  as a relogin and tries again. A failed login is stored and reported once on the next go.
- **AE1:** the session opens and closes in the fold of `outcall.done`, an input. Accepted: the module emits nothing
  in reaction to a done, so a refused step loses no output. `rt.started` closes the session.
- New selector `icash.session` (72 bytes). **For T676b:** wire it. **For T678b:** classify it.
- Changed from the old builder: `ICASH_RECEIPTS_FROM` is gone (`from_utc` 0 means 7 days back); configuration and
  map checks are the host's; reserved bytes must be zero; dates bounded to 1970–2199; `NOT_CONFIGURED` ends the
  session. The README maps every old `icashwire` case to its test or the reason it has none.
- Eleven guard mutations each fail a directed test and the fuzz (two only after tests and a fuzz case were added;
  one guard was equivalent and removed). The final fuzz target ran its standard run on the farm only: locally the
  agents' 20 GB memory cap was full (the earlier version took 250 s locally).
- Whole tree at 34c49e62: 2,352 result files and 19,458 tests per mode, all pass.

## Notes from P702 (performance lane)

- P702 (2d3e2b1e): the state guard of `lib/rt/evstep` digests every state with a 64-bit word digest
  (`evstep_word_digest`: each word through a position-keyed bijection, summed, closed with the length) instead of
  the bytewise CRC-32C. Every byte of every state is still read before and after every call and fold. A change
  inside one 8-byte word is always found (proof in the README, every bit of every state tested through the real
  guard); a change across words is missed only by a 64-bit collision. The records' and the plan's digests stay
  CRC-32C. Nothing stored changes: no state digest reaches a file, a record or a lock.
- **Measured** (`perf.md` section 0, P replay, one core, best of five, machine loaded): verifying replay of the W1
  file 60.88 s → 5.61 s, **119 → 1,294 records a second** (10.8 times); `fold_only` unchanged. The word digest is
  now 63.6% of the verify time, CRC-32C of records and plan 14.3%: P708 (one guard per step, the used area only)
  and P709 (the stepping system's states) take the next factor. `perf.md`'s target is 25 times the P701 figure.
- `perf_digest_words` (FNV over words), which P701 timed, was not taken: two changes confined to the top bytes of
  two words cancel in it with probability 2^-8. `tools/bench/perf`'s digest comparison still times it; harmless.
- `runtime.md` 3.8 and its summary line updated by the lead (64-bit state digest).
- Nine mutations each fail a directed test. The digest fuzz compares with CRC-32C on random multi-word changes.
- Whole tree at bb19004b: 2,353 result files and 19,467 tests per mode, all pass.

## Notes from P722 (tick change, infrastructure)

- P722 (4dd34ea1): `lib/drv/loop` offers the held input of its FIRST driver before every delivery's `take`
  (`drvloop_offer_first`, after the held ticks). `drv` in `drvport.h` gains a last field `inlet` (NULL by default;
  only slot 0's is read), so the header no longer equals `host.md` 4.1's first block in that struct. Invisible
  today: the root's slot 0 is the console, which sets no inlet. **For P723:** the clock driver goes to slot 0 and
  sets `inlet`. **For P724:** the loop's own tick part goes; W6's guarantee is then this rule.
- Not pinned by a test: the order of a held tick against slot 0's held input inside one delivery (moot after P724).
- Five mutations of the order each fail a directed test; the fuzz models a first driver that holds.
- Whole tree at 889bc94f: 2,354 result files and 19,472 tests per mode, all pass.

## Notes from the T616b batch (T619a, T616b, T634b, T616c, T634c; finished as T616x)

- One branch, merged as one (AJ2): Front's table with seven families (T619a, T634b), Venue's system with five
  subsystems, three shared modules and five tick inputs (T616b), Front's system with `notify` (`alerts`,
  `notify_ask`, `notify_view`), `front.people` and its foreign catalog (T634b), and `apps/club/app` with 25 routes,
  seven tool tables and the plan sizes (T616c, T634c). A first contributor built it and left ten tool tests
  failing undiagnosed; a second diagnosed each before changing any expectation.
- **Figures:** Venue `step_bytes` 4,194,304 (largest bound: routed `call.request_1` 2,329,936; `rt.started`
  1,335,152; ticks 262,968 to 283,504; routed refusal 168). Front `step_bytes` 2,097,152 (bound 1,915,992).
  Marks F 10,576,176, S 14,778,712, D 25,165,824, P 39,944,536. `CLUB_PLAN_KINDS` 208 → 251,
  `CLUB_PLAN_INSTANCES` 22 → 44, routes 10 → 25. The replay template is 8,757,328 bytes (was 4,563,024).
- **Diagnoses (each was a test failure):** `tools/list` right after a start is incomplete while rows are still
  declared (ruling BN2, task T605g). The "identity transcripts differ" report was two `tools/list` answers a step
  apart, not nondeterminism: two runs give identical files. The one selector not at its initial content after a
  start is `front.people`: a `people.added` routed to Front, as port 2.3 and 7.1 say; the batch's class table was
  wrong and is now port 7.3's (7 compared, 3 derived, 26 starting empty; BN4). The converter's one delivery is that
  same copy. `perf_drive`'s sync count: ruling BN3.
- **No raise is stored:** no parity case (34, each on an empty and on the full seed), no bench case and no idle
  hour on the converted seed stores a `notify.raise`, `notify.opened` or `notify.rejected`.
- The four timeouts the first contributor saw were the bytewise state digest; after P702 the slowest target,
  `phase3_replay_test`, takes 2.4 s in release and 4.36 s under the sanitizers, close to the 5 s limit. **For
  P708/P709:** this target is the one to watch as states grow.
- `small.raw` regenerated by `parity_new sim` (README names the command; two runs give the same bytes): 134,120
  bytes and 430 records, was 42,248 and 178. The parity kits' simfs data area is derived: the push mark plus
  16 MiB of case files, 56,721,752 bytes.
- The `money` placeholder holds two stub instances (ruling BN1). **For T650b/T650c:** delete them.
- Not verified: where the replay test's time goes (`perf` cannot open events on this machine now); why the fourth
  connection's close of `perf_drive` waits 2 s (it looks like the socket driver's 2,000 ms drain).
- Whole tree at 671d360b: 2,354 result files and 19,500 tests per mode, all pass.

## Notes from T648c

- T648c (3f5f69ef, resumed 2026-12-05): `systems/money/books/ask_lines`, the conversation module of the old
  `booktool`'s line requests (1,046 code lines; 4 result files, 33 tests). The previous contributor's sources
  matched the old tool's order and texts and were kept; fixed: a 696-byte stack frame, a reader that failed with no
  text (now `BROKEN`), the `lines` default month clamped at 2000-01.
- House choices as the merged asks: arguments that are not a JSON object, a missing selector or scratch, and tools
  21 and above answer `BROKEN`; the missing-selector check comes before the arguments, as in the old tool.
- The fixed-field and label-taken refusals are `REFUSED` with no wording here. **For T649a (`view_lines`):** the
  words are yours, and so are the old reply-text cases, which were not ported here.
- **Own SHA-256:** `ask_lines_ref.c` is a one-block SHA-256, a port of the old `booktool_ref.c`, for the reference
  of a bank line of no known form (`lib/fmt/hmac` offers only the keyed function, over mbedTLS). Follow-up: a plain
  hash in the library when a second module needs one.
- Scratch 285,040 bytes, larger than `invoices_ask`'s. **For T650b:** size Money's scratch for it.
- Thirteen guard mutations each fail a directed test and the fuzz (two only after exact-boundary values were added
  to the model). Fuzz run locally, 198 s. Not covered: `ask_lines_refused`'s empty-text branch has no test; the
  fuzz's structured calls use one fixed world and one call time.
- Whole tree at this merge: 2,358 result files and 19,533 tests per mode, all pass.

## Notes from T674c

- T674c (b9814b84, resumed 2026-12-05): `systems/outside/viva/viva_parse` (1,863 code lines; 12 result files, 105
  tests) and `viva.parse_slice` appended to `outside.viva` (BH1; the lock ends with fifteen hashes). It walks Viva's
  answers in slices and emits the mirror inputs of `bank` and the call's `outcall.result`.
- **The token never reaches the module:** the driver captures `access_token` as a secret and `expires_in` as a
  plain number; a token answer gives only its lifetime (`the_token_body_never_reaches_a_record`).
- Brought to T672d's properties: a stored `parse_next` opens a walk only if it matches its call, phase, offset and
  row limits (anything else ends the call `LOST`, read again); the slice counter saturates at 255 and the 13th
  slice may not pause (rows left end the walk `MALFORMED`, that slice's puts stand); `rt.started` drops the walk
  and the go table but keeps the last range of puts, so a refusal routed back after a restart still pulls again.
- Choices where the design was silent: beneficiaries are re-read whole in each slice, because the list must be
  sorted (at most 128 entries, 4 slices); a fifth `outcall.go` replaces the oldest entry of the go table.
  **For T674a (`viva_sync`):** never have more than four Viva calls in flight, and say so with a test.
- Time: no counts, so no `fresh` mark; its need is 1 while walking; no `clock.wake` yet (tick tasks add it).
- Nine guard mutants each fail a directed test, eight also the fuzz (the slice handler's second row bound is now
  shadowed by the fold's check). The fuzz ran locally only: 200,000 runs in 571 s, close to the 10-minute limit.
- Whole tree at this merge: 2,370 result files and 19,642 tests per mode, all pass.

## Notes from P726 (tick change, infrastructure)

- P726 (e2c12096): `lib/rt/evwire` finding 10 gains its one exception (BK4, BM1): a handler BOUND (through a slot)
  to a record kind of another subsystem of its system passes exactly when every emit it declares is `clock.wake`
  of its own subsystem and it declares at least one. A slot both folded and handled that way passes
  (`a_slot_folded_and_handled_only_to_wake_is_accepted`: the shape of `sync.run_wanted` in the sync modules);
  anything else stays `slot-unresolved`. `evreach` and `evplan` accept the bind; the handler gets its own
  subsystem's view.
- **How the wake is recognised:** by name, since `lib/rt` may depend only on `lib/base`: the emitted kind is an entry
  of the subsystem's own catalog named `clock.wake` and listed by one of that catalog's libraries; findings 5 and 3
  then force the library's name to be `clock`. **For P720:** name the entry `clock.wake` in `clock_library`;
  nothing else. Open: a second library object named `clock` outside `lib/mod/clock/catalog` would be accepted; the
  catalog naming check of `tools/wave5-check` should refuse a second `clock` library (follow-up, with P720).
- **BM1 applies to binds only.** A handler row that names another subsystem's EXTERNAL kind directly, without a
  slot, is not refused today and Front's `ask` modules rely on it (host D36). The wake handlers of P741 onward use
  binds, so the exception covers them.
- Each of the exception's 11 conditions removed fails a directed test; the fuzz reaches the accept path.
- Whole tree at this merge: 2,372 result files and 19,657 tests per mode, all pass.

## Notes from T648d

- T648d (b620f608, resumed 2026-12-05): `systems/money/books/ask_match`, the conversation module of the old
  `booktool`'s matching requests (764 code lines; 4 result files, 31 tests). The previous contributor's sources
  followed the old order and texts and were kept; fixed: the default month follows `ask_lines` (unknown time counts
  as 1970, the month kept within 2000-01 to 2099-12; it answered "month: required."), `void` needs only the bank
  book as the old void did, and the test journal's size.
- The old tool's argument rules the planner left out are here: `each` needs a reason, a match needs money, at most
  32 items a match including the reason (a 33rd is refused), so `each` is at most 31 money items and 62 members.
  No request of this module can push the planner past a step.
- **Apply in steps:** the module keeps no state and sends only the month and the account; the planner's answer
  (`count` found, `item` processed) goes to the view; the caller goes on by calling `apply_certain_matches` again
  with the same arguments, and the matches already made drop out of the list.
- **OPEN, a defect of the design of apply (T648b's 64-record step), found here:** an item that FAILS during an
  apply stays a certain suggestion and comes first again on the next call, and each failure stores one
  `recon_rejected`, which counts against the step's 64 records. With 64 or more persistently failing certain
  suggestions at the head of a month, repeated calls never reach the items behind them; the old tool passed them
  within its 200 attempts of one call. Not verified end to end. Task T648f (design first): either the request says
  where to go on, or apply becomes a walk over steps that answers when it is done, or a failed suggestion is
  remembered so the next call skips it without a record; with the parity case `an_apply_passes_64_failing_items`.
  Until then T652's parity cases keep a month's failing certain suggestions below 64, stated in the case.
- Tools outside 5 to 9 are dropped (`ask_lines` answers 21 and above): **for T648e**, the three asks together must
  answer every tool of the family exactly once.
- Thirteen guard mutations each fail a directed test and the fuzz (225 s locally, a plain-C model of the old order).
- Whole tree at this merge: 2,376 result files and 19,688 tests per mode, all pass.

## Notes from T674a

- T674a (cbc9d969): `systems/outside/viva/viva_sync` (1,254 code lines; 13 result files, 149 tests), the pass plan
  of the Viva connector, the token's life and the raise after a day of failures. No catalog entry added.
- **The token:** held by the driver as a secret; the module holds its lifetime only (`token_never_in_an_event`). It
  is renewed on demand before an account call when its seconds left reach the margin; a 401 on the search drops
  it, a 403 keeps it. The first account call after a start is therefore TOKEN, then ACCOUNT_TXNS.
- **Never more than four Viva calls in flight** (`never_more_than_four_viva_calls_in_flight`): `viva_parse`'s go
  table holds four. `viva.started` is accepted only with the next call number.
- **Written to the tick rules:** counts lowered by `1 + missed`, level-triggered expiry, a `fresh` mark on every
  count or age set outside a tick step, and `viva_sync_need_s(state, reads, time_known)` with a test per gate.
  Counts set outside a tick therefore fire one tick later than the old cases (account off at 21,601 s, CONFIG at
  901 s, Retry-After at +121 s); a not-configured day makes at least 90 calls (the old case said 100). "None
  without configuration" was read as: need is none only without reads or with the asked table full; a
  not-configured module waits on its CONFIG count. While a pass runs, need is the smaller of the running and the
  idle period. The `rt.started` duty is in the fold (the open call and its CALL count are kept); the handler that
  posts the wake comes with the tick tasks. **For the tick task of `viva_sync`:** add that handler.
- **Fuzz runs are not repeatable by seed alone** (found here, true of every merged fuzz target): libFuzzer's
  comparison tracing records pointer values, which move with address randomisation, and its corpus reload runs by
  wall time. With `-use_cmp=0`, or with `setarch -R` and `-reload=0`, two runs are identical in coverage and
  corpus; the merged `icash_sync_fuzz` shows the same. Not a defect of a module. The repeatable command is
  `setarch -R <binary> -seed=1 -runs=200000 -reload=0`; the contributor brief (COMMON5) should name it for
  mutation checks, where a mutant must be caught by the SAME run.
- Thirteen guard mutations each fail a directed test and the fuzz (some only after inputs were steered to the token
  margin and an event's end). Not verified: the old case names in the README's "no counterpart" table.
- Whole tree at this merge: 2,389 result files and 19,837 tests per mode, all pass.

## Notes from T605g (no partial tool list, ruling BN2)

- T605g (b0be5151): until Front's `endpoints.table` holds every row of its `declare.table`, every request is
  answered 503 with `Retry-After: 1` and `mcpserve.serve` stays silent and routes nothing. One function,
  `endpoints_complete` (`lib/mod/endpoints/catalog`, target `:complete`), compares the two tables by content, not
  by hash; `http.route` and `mcpserve.serve` both call it. No catalog entry and no lock changed.
- `http.route`'s order: framing statuses, the clock's 503, the declaring 503, then 403/404/405. No caller can
  change completeness; it is decided again after every start. `the_two_modules_never_both_answer_nor_both_stay_silent`
  walks all 4,500 states of the pair.
- **How long a start answers 503:** a new log is complete at Front's 6th tick (about 6 s; about 14 s once Money's
  and Outside's families declare, 8 rows a step); a restart on a full log is complete at once; an upgrade with
  changed rows answers 503 until they are accepted. Not applied: 16 rows a step would lift Front's step bound from
  1,915,992 to about 2,178,520 bytes, above its `step_bytes` of 2,097,152. Decide after P714 (a step then reserves
  its own kind's bound) and with the tick change (declaring then goes on by wakes of 1, not dense ticks).
- **The parity runner** (`tools/parity/new`) rests turn by turn after every start and restart until the table is
  complete, at most 30 ticks, else the run fails with `E_SETTLE`; cases never see a 503. The people case's
  comparison of two tool lists became byte equality. The clubd `people_test` waits for completeness; the Front
  stand-in declares 38 tools and has its own tick input.
- Pins: `small.raw` 134,120 to 136,000 bytes, 430 to 450 records (folded 429 to 449); `new_clock` quiesced count
  stays 7. No transcript, answer or parity result changed.
- No `io.line` for the operator while declaring (it would change Front's step bound): a follow-up for the
  operator's view of a start (phase 5).
- Whole tree at this merge: 2,394 result files and 19,866 tests per mode, all pass.

## Notes from T648e

- T648e (c57a8281): `systems/money/books/ask_close`, the argument side of the old `closetool` (1,214 lines in the
  header and sources; 6 result files, 44 tests). No merged expectation changed.
- **The three asks answer every books tool exactly once** (`the_three_asks_answer_every_books_tool_once` calls the
  three real modules for every tool number): `ask_lines` tools 0 to 4 and everything from 21 up, `ask_match` 5 to
  9, `ask_close` 10 to 20.
- Every tool needs all four reads, checked before the arguments. Refusals that come from stored state answer
  `REFUSED` without words, with NEW refusal codes: 1 a label already taken, 2 a serial already taken, 3 a
  printed-only device; a change of a fixed device field uses the existing `FIXED` reason. A refused `reopen_month`
  keeps the reason text in the tail, as `monthend` answers. Errors that depend on state but read as argument
  errors ("no file N", "pos_register: not with mirror none", the device-change message) stay `BAD_ARGUMENTS` with
  their text. **For T649 (the views):** render codes 1 to 3 with the old words; not verified that a view does.
- Nine guard mutations each fail a directed test and the fuzz; the serial-overlap mutant first survived both and
  got a test (a serial used before the other device's first day) and a fuzz case. Fuzz 205 s, the last run local.
- Whole tree at this merge: 2,400 result files and 19,910 tests per mode, all pass.

## Notes from T674b

- T674b (7a206be2): `systems/outside/viva/viva_request`, the Viva request builder (463 code lines; 6 result files,
  42 tests). Stateless; it reads `viva.config` from `viva_parse`, so the request window and the parse window
  always agree. No catalog entry added; `viva_sync` left no gap (the module never logs in by itself).
- Credentials and the bearer are templates the host fills (`token_never_in_an_event`, `no_secret_in_any_event`).
  Sales, wallets, beneficiaries and the account search go to a blob; the token call is answered inline. A `TOKEN`
  go applies the search's checks (page above 0, a valid window), because it carries the search's argument. An
  invalid configured start day refuses every operation, as the old builder did. Dates are limited to 1970 to 2199.
  The old key checks and configuration text are gone: a missing secret comes back from the driver as
  `NOT_CONFIGURED`.
- **Found: the token cannot reach the host that needs it** (ruling BO): a captured value is bound to the host it
  was taken from (`accounts.vivapayments.com`), the search goes to `api.vivapayments.com`. Task T547c in the host;
  T677c depends on it. Until then the account search of the new Outside ends `NOT_CONFIGURED` against a real driver.
- Six guard mutations are each caught by the same repeatable fuzz run (`setarch -R … -reload=0`, 39 s); a seventh
  (the budget cap) changed no behaviour and was dropped: the cap is unreachable behind the window checks (say so in
  T676b's README or remove it there).
- Not verified: real Viva endpoints; the production wiring of the `viva.config` read (T676b).
- Whole tree at this merge: 2,406 result files and 19,952 tests per mode, all pass.

## Notes from P714 (performance lane, ruling BN3)

- P714 (11d50150): a step reserves, checks and limits itself by the bound of its own start kind plus the refusal
  record, not by its system's `step_bytes`. One function, `evstep_reservation(plan, system, kind, routed)`
  (`evstep.h`), is used by the engine's room check, input check and reserve limit and by the host's group check
  (`the_host_and_the_engine_reserve_the_same_bytes`). A plan not built strict, or a kind without a bound, keeps
  `step_bytes`. runtime.md 3.8 and 9.1 are edited by the lead in the same push.
- **Measured** (the bench of `tools/bench/perf`, figures at the end of `lib/rt/evhost/README.md`; machine load 10
  to 144, so times are rough, counts are exact): syncs at start 58 to 42; one second of ticks 10 to 2; a call alone
  (`people.update`, `reservations.book`) 10.5 to 8; four calls together about 7 to 3.5 each; four together on a
  real file 96.5 to 181.5 calls a second.
- A file written before the change replays after it and the reverse (a test of both); the crash points of fuller
  groups are covered. The demo's pinned write points fall 40 to 28 (its 8 crash targets cover 3 points each; their
  test names changed). Two `evstep_args` tests and one `evhost_order` test moved to the new limits.
- `perf_drive`'s wider-group test now checks EQUAL syncs: "fewer" held only because Venue's `step_bytes` (4 MiB)
  equalled the club's group, so no step could join a Venue step. Groups now close at the 8-step limit
  (`group_steps`), never for lack of bytes; Venue's largest reservation is 2,330,016 bytes. **For P703 onward:**
  the next limit on grouping is `group_steps` 8 (five tick steps and three calls fill a group, and the fourth
  call's `http.received` waits for the next one), not bytes.
- Not done: `perf.py`'s `bytes` step leaves out the list and get samples (`parity_new sim` stops on them, before
  and after alike): a defect of the bench, for P705. The area scans are unchanged and wait for P708.
- Eight engine and host mutants and three of the shared function each fail a directed test; both fuzz targets pass
  on the final code (evstep 188 s, evhost 227 s, local).
- **For the tick design:** recount the idle day and the isolated call of `perf-ticks.md` section 9 with these
  groups (BN3 said so).
- Whole tree at this merge: 2,411 result files and 19,974 tests per mode, all pass (five new test targets).

## Notes from T617b

- T617b (ed995b0f): `tools/dump/old` prints Venue's feedback, shifts and contracts (4 result files and 36 tests
  more; 88 in the package). No merged expectation changed.
- **The Venue families are printed only when asked:** `dump_old_families(writer, DUMP_OLD_VENUE)` before
  `dump_old_run` or `dump_old_print`. The default run prints exactly what it printed before, because merged golden
  texts are pinned to it (`golden_old_test` of `tools/dump/new`, five `people_old_*` cases). **For T617c:** set the
  flag on the writer. `dump_old_config` did not get a field, since other packages initialise it by position.
- **No labour line.** `labourwatch`'s raised set has no old state of its own: the old raiser asks `notify_raised`
  of the notify slice. Its old side is the notify dump (T635b); T617c derives the new set and compares with that.
- `approved_on` is a derived key: the new approval stores the local day, not `decided_utc`, so the old side prints
  the day computed from it. Shifts staging is not printed (old side only; the converter joins staged rows into the
  committed set); contract staging is state on both sides and is printed.
- No fuzz target and no parser of its own: the dump reads only logs the old code wrote. Not verified: the new
  side's lines against a real T617c dump; a log of real size.
- Whole tree at this merge: 2,415 result files and 20,010 tests per mode, all pass.

## Notes from T649a

- T649a (4150838e): `systems/money/books/view_lines`, the reply texts of the listing tools of the books family
  (the tools `ask_lines` answers `READ`); 1,612 lines in the header and sources, 9 result files, 71 tests. No
  merged expectation changed. It answers nothing for a tool outside its set (a test).
- Choices where the design was silent: all three selectors and the scratch are needed, else the broken text;
  `text_bytes` must equal the tail length, else the broken text; tool 4 checks its query (source, status, account,
  a window under 62 days, offset); an empty text tail gives "the bank books are not available."; a refusal ends
  ". Nothing changed." when its words hold a ';', else "; nothing changed."; the text budget is 24,000 bytes; a
  `stopped` field above 3 prints an empty name. **For T649b to T649f:** the same endings and the same budget.
- **A copy of an owner's rule:** whether one match is in transit is decided privately (`view_lines_transit.c`, walk
  cap 32, same month window, pairing before opposite), because `recon` exports only the month's report
  (`recon_transit`). Owed, with the differential test of `planner_predict.c` (T652): over generated books, the
  matches the view calls in transit give exactly `recon_transit`'s count and sum for the month.
- Cash settled with an invalid direction counts as an amount in `recon` and as 0 in the view, as the old tool did.
- Six guard mutations each fail a directed test and the fuzz (31 s locally, a plain-C model of the old reply;
  repeatable with `setarch -R … -reload=0`). A first mutant survived: it removed a voided shortcut that `recon`
  makes redundant; the shortcut stays (a dead guard, named in the README).
- Whole tree at this merge: 2,424 result files and 20,081 tests per mode, all pass.

## Notes from T617c

- T617c (75281cd3): `tools/dump/new` prints Venue's feedback, shifts, contracts, labour and Venue's money facts; on
  a converted seed the old and the new dump are byte-equal (`old_and_new_dumps_equal`). 8 result files and 43
  tests in the package; no merged expectation and no golden file changed.
- The Venue lines print only with `DUMP_NEW_VENUE` in `dump_new_config.families`, as on the old side (T617b); the
  default output is unchanged. `dump_new_row` gained the field `printed` (the counts line its printer always
  prints, or NULL for starting-empty rows and the two Front rows).
- **Lines left out of the comparison are named by exact key, from the classification** (`dump_new_no_old_keys`,
  `dump_new_has_no_old_line`): `labour.raised`, `labour.counts`, `money.venue_night`, `money.venue_hour`,
  `money.venue_device`, `money.venue_counts`. Any other line is compared
  (`only_lines_classed_without_an_old_line_are_left_out`). **For Money's old dump (T65x):** move the
  `money.venue_*` keys to "compared" when the old side prints them.
- BN4 corrected: Venue has five such selectors, not six (`feedback.book`, `staff.roster`, `staff.contracts`,
  `staff.labourwatch_raises`, `venue.money`), each now with its printer; the sixth BN4 counted was probably
  `people.seed`, a starting-empty row printed as an `initial` line. `notify.list` and `front.people` stay for T635c.
  The classes test finds Venue's 24 selectors by walking the club application's plan.
- Labour: `labourwatch`'s raised set is derived and compared with the notify side built from the merged
  `systems/front/notify` selectors (no notify dump line exists until T635b and T635c).
- Not verified: logs of real size; the owner's real log.
- Whole tree at this merge: 2,426 result files and 20,096 tests per mode, all pass.

## Notes from T648g (ruling BP2)

- T648g (820d6be2): `systems/money/books/planner`, 9 source lines added and 3 removed. The room test of an item
  counts `recon_member_added` alone; `planner_rejection_answered` stores a `recon_rejected` only while fewer than 64
  were stored in the step, after that the outcome word is kept and nothing is stored. The step bound of apply is
  unchanged (47,872 bytes before and after, `the_step_bound_of_apply_is_unchanged`).
- Shown: `an_apply_passes_64_failing_items` (63 lines at the 255-match limit, then 10 good ones: one call makes the
  10; at the parent commit five calls made 0 each: the livelock); `rejections_take_no_room_from_members` (4
  failing, then 32 made; the parent made 30); `a_rejection_past_the_64th_of_a_step_is_answered_not_stored`;
  `thirty_three_failures_no_longer_stop_a_32_member_item`; `an_incomplete_match_is_held_on_the_next_call`.
- Design fact added: a line beyond `recon`'s amount limit (over 10^10 cents) is also refused per item, persists and
  leaves good items behind; it stores a `recon_rejected` like the subject cap, so the rule holds.
- The fuzz model first applied the room test only to items that succeed; the planner was right (the room test runs
  before every item). Four mutants each fail a directed test and the same repeatable fuzz run (47 s).
- Owner (BQ5): 32 matches a call accepted. **For T649b:** `count` above `item` prints today's continuation line.
- Whole tree at this merge: 2,427 result files and 20,102 tests per mode, all pass.

## Notes from T547c (ruling BO)

- T547c (fcf27c29): `lib/fmt/credfile` reads a `<LABEL>_TAKEN_HOSTS` line whose secret is absent as a passage
  (`CREDFILE_PASSAGE`, `credfile_passage_at`); `lib/drv/secrets` adds `secrets_taken_for_host` (the value taken at
  the asked host first, else the one taken at its single giver); `lib/drv/https` changes one call
  (`https_fill.c`). No memory added. A file is refused when a host heads two passages or receives from two (each
  with its own text); "a host given twice" already covered a passage to itself. 48 tests in 6 directed files.
- Old files: a copy of the old parser fuzzed against the new one, 4 million inputs seeded from 254 test files: no
  difference except files holding a `_TAKEN_HOSTS` line without its secret (the new form). The harness is not
  committed (`/data/simple-cache/T547c/diff/harness`).
- Six guard mutants (taking host, named host, namespace separation, direction, the two load refusals) each fail
  directed tests and the secrets fuzz (417 s, repeatable form); the credfile fuzz catches the two load refusals.
- **For deployment (phase 6):** the club's credentials file gains one passage line for Viva. **For T677c:** the
  Viva account search reaches its host only with that line in the test's credentials.
- Whole tree at this merge: 2,431 result files and 20,133 tests per mode, all pass.

## Notes from T646d

- T646d (7b1c88ce, resumed after the crash of 2026-12-05): `systems/money/invoices/view_list` (18 sources, 1,951
  lines; 9 result files, 75 tests). The earlier contributor's `src/` was kept unchanged after review against the
  old `invtool`; 21 limit findings in the tests were fixed; README, mutation script and six directed tests added.
- **Size:** 1,951 lines against the design's estimate of 820, under the 2,000-line module cap with little room.
  **For T650b and later changes:** a feature added to this view must split it first.
- Twelve mutations: nine fail a directed test and the fuzz (five only after new tests or fuzz inputs); two only a
  directed test (the 512-group cap and the nearly-full line: the fuzz world holds at most 14 records); one is
  equivalent (the saturating sum cannot overflow 64 bits with at most 8,192 32-bit values) and is dropped.
- Not verified: text parity beyond the ported cases; the reading and file cases belong to `view_files` (T646e).
- Whole tree at this merge (21e5fb4f): 2,440 result files and 20,208 tests per mode, all pass; merge check 5 of 5
  against `origin/main` and `HEAD~1`. The lead's verify script refused the push because the lead gave it the wrong
  expected counts (2,436 / 20,177, the contributor's base instead of the tip); the merge reached `origin` with the
  next plan commit (d40f83a2), whose message names these notes although they were missing from it.

## Notes from P720 (tick change, catalogs)

- P720 (aa568f90): `clock.tick` is `{missed, at_s, asked_s, reserved}`, a 16-byte fixed part (64-byte record);
  `clock.wake {after_s, from_s}` (no range) is an entry of `clock_library`. Every catalog that lists `clock` (17,
  found from the code, as the design counted) appends `&clock_wake_entry` after its last entry with a kind constant
  `<SUB>_CLOCK_WAKE`; the club's `placeholder.idle` catalog got it too (no lock). Each catalog has a `<name>_wake_test`
  (the two contract tests) on a shared kit, checked against a committed copy of its lock from before the change.
- **The one changed entry:** `clock.tick`'s hash changes in all 18 locks, a change of an existing entry that the
  tick design makes on purpose (revision 4, section 3; rulings BK, BL). `evlock.py grows HEAD~1` reports it (the
  merge check against `origin/main` passes: `main` has no such catalogs). Nothing is deployed and every committed raw
  file was regenerated; no other entry moved (`no_listed_kind_moves`).
- Until the clock driver (P721, P723) the loop writes `at_s` and `asked_s` as 0 (`drvloop_ticks.c:44`).
- Moved, measured: `CLUB_PLAN_KINDS` 255 → 264, `DEMO_PLAN_KINDS` 25 → 26, `DEMO_SERVED_PLAN_KINDS` 75 → 77,
  `TALLY_BENCH_KINDS` 16 → 17; Front's step bound 1,915,992 → 1,916,000; Venue's tick bounds +8 each (calendar and
  feedback 262,976; people 283,512; reservations 263,216; staff 263,280); twelve positional tick initializers in
  tests became designated; `small.raw` 136,000 → 131,392 bytes, still 450 records (+632 bytes of ticks; the rest is
  P714's grouping: 46 groups instead of 177).
- `drvloop_tick_test`'s "a tick into a system that does not declare it stops the loop" held only because the old
  tick was shorter than the target's payload; it now sends into a 24-byte kind
  (`a_tick_into_a_kind_of_another_size_stops_the_loop`). The name-based check is P723's
  (`a_tick_binding_to_a_kind_not_named_clock_tick_stops_the_start`, added to its row).
- `tools/evlock.py` refuses a library named `clock` outside `lib/mod/clock/catalog` (`clock-library-elsewhere`,
  the P726 follow-up), with tests in `tools/tests/test_evlock.py`.
- Regenerating after a later catalog merge: `evlock.py write` on each catalog; `small.raw` with
  `parity_new sim tools/bench/phase3/tests/data/small.case - <transcript> tools/bench/phase3/tests/data/small.raw`.
- Whole tree at this merge: 2,458 result files and 20,254 tests per mode, all pass.

## Notes from T675a

- T675a (aec5b99e): `systems/outside/sync/sync_ask`, the only ask module of the sync family, for both tools
  (`get_sync_status`, `sync_now`); 6 files, 209 code lines (estimate 120); 5 result files, 41 tests.
- **No broken outcome:** `sync.answered` has three outcomes and its lock fixes them, so a broken call (no scratch,
  unknown tool, wrong tail length, arguments not a JSON object) answers `BAD_ARGUMENTS`; `sync_view` prints it as the
  old "Failed: the sync status is not available." (the same text as for a broken answer). Scratch is checked before
  the arguments (they cannot be read without it; unreachable in a wired system).
- **The four systems:** `pos` → iCash, `website` → d1, `viva` → Viva, each by `sync.run_wanted`; `access` → Front's
  key fetch by `signin.fetch_now` (reason manual). **For T676b/T676d:** that outlet goes to Front; the routes of 4.8
  must carry it.
- **For T676b:** the module needs a scratch of 262,400 bytes (`_Static_assert` in `sync_ask.h`).
- Mutation: 11 guards, each failing a directed test; the fuzz catches all but the scratch-size check (the fuzz always
  supplies the full scratch).
- Not verified: behaviour in the wired application (no Outside system yet).
- Whole tree at this merge (2c6348d6): 2,463 result files and 20,295 tests per mode, all pass.

## Gate dry run on wave5 (2980fc71), 2026-12-05

The gate session's lane 3 ran the gate's static checks on a clone of wave5 (findings kept privately by the lead).
What Simple fixes, and where:
- **T695a (new, one Sonnet task, small; renamed T700a by ruling BU3):**
  1. `apps/demo/root`: `crash` and `echo` stop exporting `gate//ctest:ctest` (refused on purpose: it carries the test
     runtime into products). They become header-only helpers under `tests/`, with their `.c` files in each `c_test`'s
     `srcs`, as `lib/io/posix_fs/BUCK` does on `main`.
  2. `apps/demo/exit/BUCK`: the `c_perf` load and call go (a product cannot declare a perf target; the gate writes
     perf rows in its own policy). `perf/demo_perf.c` stays; its README says what it measures (the demo application's
     load path `:load` over the simulated clock and files, sizes 1,000 and 4,000, seed 1, digest of the states) so the
     gate can write the row.
  3. Seven test tokens that look random become placeholder tokens of dictionary words (no comments in Simple):
     `systems/outside/d1/d1_request/tests/` (three), `systems/outside/viva/viva_request/tests/viva_request_secret_test.c`,
     `lib/fmt/cred/tests/cred_forms_test.c`, `lib/fmt/cred/README.md`, `lib/drv/https/tests/https_turn_test.c`.
     Every test keeps its meaning (a token's length or alphabet that a test depends on is kept).
  4. `systems/money/invoices/invoices/tests/invoices_property_test.c`: no `LLVMFuzzerTestOneInput` in a `c_test`; the
     test calls a plain function, the entry point lives only in the `c_fuzz` target.
  5. `systems/money/books/planner`: `fuzz_check_sound` moves from `tests/planner_fuzz.c` into the `fuzz_model`
     library (a library cannot depend on a fuzz target).
  6. `lib/rt/evcat/tests/fixtures/runtime.lock` (a symlink; the gate refuses every symlink) becomes a copy, with a
     test that it equals `lib/rt/evdecl/runtime.lock` byte for byte.
- **`lib/drv/root` is 1,387 lines; the gate's driver cap is 1,000.** P723 adds the clock to it: **P723 splits the
  root first** (by what it does: start, slot table, turn), each part a driver under 1,000, before adding the clock.
- **Near the module cap by the gate's count** (which runs lower than `evlimits.py`; the gate's decides):
  `venue/staff/contracts` 1,999, then nine modules from 1,738 to 1,968 (`lib/fmt/cred`, `money/books/catalog`,
  `outside/icash/icash_parse_menu`, `outside/d1/d1_parse`, `outside/viva/viva_parse`, `money/books/bankbook`,
  `money/pos/items`, `outside/icash/icash_parse_receipts`, `venue/reservations/resv`). **Any change that adds lines
  to one of them splits it first.**
- **Denied libc calls:** 66 in 36 targets, outside tests and tools only in `lib/drv/root` (`open`) and the old
  `lib/io` drivers. The old drivers go in phase 6; `lib/drv/root`'s `open` is for P723's split to remove (through the
  file port) or for the owner to sign as an exemption.
- The gate is adding two scope-file forms for Simple: several applications each with its own cap, and a table kind
  for a system's `system/`, `foreign/` and `shared/` packages.

## Notes from T676b

- T676b (28b4ef0f): `systems/outside/system` declares Outside: four subsystems (5, 4, 4 and 4 instances; `sync` is
  slot 3's call module, AP2), three shared modules, the three `outcall.queue` instances (`initial` names system 3),
  10 inputs and 3 outlets of 4.8, and three fold-only binds of the `sync.run_wanted` slot (`icash.sync`, `d1.sync`,
  `viva.sync`). Scratch 262,400 bytes (`sync_ask`); `inbox_inputs` 4, `inbox_bytes` 196,608.
- **`step_bytes` is 1,048,576, not 4.8's 2,097,152:** the largest bound is the d1 tick, 694,856 with the reservation
  (AU2: the next power of two). 4.8's figure was an estimate; the pinned bounds in `outside_bounds_test` decide.
- Strict build with generated stand-ins for Venue, Money and Front (club order; Outside is system 3); routes both
  ways; `signin.fetch_now` reaches Front's `mcp` and Front's catalogs allow it. **For T676c:** the real Front handler.
- **No `initial` for `d1.brands`, `viva.config`, `icash.tills`:** they hold the venue's configuration, which this
  public repository cannot carry; they start unconfigured. **For T676c and the deployment (phase 6):** the club
  application fills them from the host's configuration (never from a committed file).
- `calendar.drop_event` and `calendar.drop_series` are in `outside_foreign` but no Outside module emits them, so no
  route (an unfed route fails the plan). **Open:** which old behaviour they served; checked in T676c's parity.
- `evwire` strict mode does not report a missing `declare.row` route (known since T605f); pinned by a test here.
- Whole tree at this merge (68836cb0): 2,469 result files and 20,338 tests per mode, all pass.

## The gate's BUCK kit on main (rulings BR1, BR3), 2026-12-05

- `main` dd9407c6 (on 3e3d6608): the gate's kit wrote 59 BUCK files and nothing else (every value a plain list; the
  1,138 missing direct deps of 468 targets). Checked by the lead on a scratch worktree before the push: the diff
  equals the kit's expected diff byte for byte; a second run changed nothing; release and san build and test of
  `//...` gave 777 result files and 7,493 tests, all passing, before and after; `buck2 targets` lists the same 4,681.
- **For wave5:** the same kit at a quiet point, with a pairs file made at that tip (`deps-list.sh`), verified the same
  way; then `git merge origin/main` into wave5 (main's BUCK changes conflict with nothing on wave5 that the kit has not
  already rewritten the same way; resolve any conflict by re-running the kit). Until then new BUCK files on wave5 may
  still use names and `+`; T695a and later tasks write plain lists.

## Notes from T635a

- T635a (c7ab7d53): `tools/convert/front` converts the old notification records (2,332 lines; 6 result files, 64
  tests). Old rejected → `notify.refused` by command (0x0B00 → request 1, 0x0B01 → request 2); a note whose parts are
  cut off stops with `CONVERT_MAPPING`, field `note_incomplete` (never written short); a pool overflow stops with the
  pool name, `in_tail`, used plus length (BF1); the old rejection of a raise (BC1) has no new record and cannot be
  converted.
- **One rule in one place:** the converter's own part-order and part-total guards were deleted: `textparts_apply`
  refuses both (`follows`; the note buffer is exactly the done's `note_len`) and the converter maps its refusal to
  `note_part`, each with a directed test. `last_part_exact` stays. Mutation: 15 mutants, each killed by a directed
  test and the repeatable fuzz run (`setarch -R … -seed=1 -runs=200000 -reload=0`).
- Not verified here: T636a's "raises nothing new in a day of ticks".
- Whole tree at this merge (e09066d7): 2,475 result files and 20,402 tests per mode, all pass.

## T650d and T676d parked (2026-12-05)

- `task/T650d` (843e7cb9, Front's system only): Front's table with all 15 families and 99 actions (rows from the
  golden files, one `<family>_rows_equal_golden` each), slots 1 and 2 bound to `call.request_2` and `call.request_3`,
  `mcpserve_slots_bind_the_present_systems`, `a_bound_slot_without_its_system_does_not_plan`; Front's measured step
  bound 1,916,000 → 2,047,104 (`step_bytes` 2,097,152 stays). Its own package is green.
- **Not merged alone:** Front's table is static, so declaring the Money and sync families makes the club application
  need their tool tables and routes; 86 tests in `apps/club`, `tools/parity` and `tools/bench` fail until the club
  wires Money and Outside. **Ruling (AJ2, as the T616b batch):** T650d/T676d merge in ONE batch with T650b (Money's
  system), T650c and T676c (the club's routes, tool tables and pins, every raw file regenerated, BF2). The batch starts
  when Money's last modules are merged (T645f, T646e, T649b to T649f).
- The table test `only_families_of_present_subsystems_are_declared` becomes "every declared family is a golden one, in
  golden order" once all 15 are present.

## Notes from T649b

- T649b (f1105532): `systems/money/books/view_match`, the replies of `ask_match`'s tools 5 to 9 (match, unmatch,
  suggestions, explain, void); 24 sources, about 1,500 code lines.
- **One in-transit rule:** `recon_match_in_transit(book, match)` in `recon.h` shares `recon_transit`'s walker;
  `match_in_transit_agrees_with_the_month_report` checks over generated books that the matches it calls in transit
  give exactly `recon_transit`'s count and sum, and the recon fuzz compares them too. `view_lines`' private copy
  (`view_lines_transit.c`) is deleted; its tests passed unchanged (the copy agreed). This is the differential test
  owed by "Notes from T649a".
- The fuzz model (plain C from the old reply code) produces the full text of every outcome of the four tools and
  compares byte for byte (some inputs seed 260 lines to reach the text budget). Nine mutants, each killed by a
  directed test and the repeatable fuzz run.
- `view_match_words_test`: 15 planner refusals and 16 recon rejections byte for byte from the old `booktool`. Two
  texts were wrong and are fixed: unmatch and void NOT_RECORDED print "Not dissolved: the change could not be
  recorded." and "Not voided: the change could not be recorded.".
- All six reads plus scratch are required for any non-text outcome (else the broken text); BROKEN with no tail gives
  the broken text; night and payee of "explained by reason" come from the stored reason member.
- Whole tree at this merge (59a3ee77): 2,480 result files and 20,443 tests per mode, all pass.

## Notes from T695a (renamed T700a by BU3)

- T695a (e4f5aba6) did the six items of "Gate dry run on wave5": `crash` and `echo` are header-only test helpers;
  `demo_perf` is no `c_perf` target (`demo_perf_is_repeatable` compiles and runs it twice at 1,000 asks, with
  `gate//ctest:perf`; the README says what it measures); the https fixture token is `alpha-token-with-some-words`;
  the invoices property body is `invoices_check_input` and only `invoices_fuzz.c` holds the fuzzer entry;
  `fuzz_check_sound` is in `fuzz_model` (`tests/planner_fuzz_sound.c`); evcat's `runtime.lock` fixture is a regular
  copy and `fixture_runtime_lock_equals_evdecl` compares it with a `c_embed` of evdecl's lock (shown to fail on a
  changed byte). No symlink is left in the tree.
- **Known-answer vectors stay fixed** (lead): the d1 contract token (`d1_request_book_test.c:8`,
  `d1_request_config_test.c:9`, `d1_request_text_test.c:22`), the cred forms vectors (`cred_forms_test.c` 15, 73, 75,
  94, 178, 180, 281, 283, 295) and the viva Basic forms (`viva_request_secret_test.c` 6, 7). Recomputing them in the
  test would lose the compatibility they pin. The gate accepts each hit by an owner-signed `suppression` approval
  kept in the gate's approvals (scope `<path>:<line>-<pattern>`; a moved line needs a new signature), listed by the
  gate at registration. **Do not move these lines without telling the lead.**
- Whole tree at this merge (feaf51e9): 2,482 result files and 20,445 tests per mode, all pass.

## The gate reads Simple's catalogs (owner's choice (c), 2026-12-05)

- The C gate adopts `evcat`'s canonical text as its entry hash and Simple's lock text as its lock format, and reads
  the `ev_field` / `ev_entry` / `ev_catalog` initializers under gate-owned spelling rules (literals, enumerators,
  unary `-`, `+`, `*`, `sizeof`, `offsetof`, the count idiom). Every lock must be reproduced byte for byte by the gate.
- **Contract from now on:** the type and member names of `ev_field`, `ev_entry` and `ev_catalog`, and the lock text
  format, are a gate contract. A task that renames them or changes how a lock is written STOPS and asks the lead,
  who tells the gate session first. Catalog initializers use only the spellings above (no function calls, no macros,
  no other expressions).
- Later the gate's `catalog` judge may replace `evlock.py check` and `grows` in `tools/wave5-check.sh`.

## Notes from T651a

- T651a (ca58ddda): `tools/convert/money` converts the old money, pos and bank records (14 result files, 88 tests;
  every old kind listed in its README with its new records or why none). One text stage per family; a ledger text
  part in a later group stops (`text_without_record`); a payment request with `reason_len` 0 stops (the old command
  and the new fold both refuse it); a reason cut at a group's end gives `text_missing` 1 and a later
  `bank.payreq_reason_set`; the pool check (BF1) counts every text byte before the fold; night figures only for nights
  the log touched.
- **BT1 done here:** `pos.imported_call` removed from `money.pos`; `POS_CLOCK_TICK` 8227, `CALL_ASKED` 8228,
  `CALL_REPLY` 8229, `DECLARE_ROW` 8230, `CLOCK_WAKE` 8231 (one down each); `pos.lock` rewritten; the test golden
  `pos_before_wake.lock` renumbered. `evlock grows HEAD~1` reports the six lines at this merge, as BT1 allows; the
  gate's catalog test pins to this merge (the last deliberate change to an existing entry; appends only from here).
- **Differential, by pinned digest:** old and new sales libraries define the same global names, so no binary links
  both. Over 300 logs from the fuzz's generator (1,510 nights, 177 non-empty hour cells) the old code's night
  figures (`money_old_nights_test`) and the converted figures (`money_real_test`) give the same pinned digest. The
  fuzz checks that figures exist exactly for the nights the log touched (it cannot run the old code).
- `money.foreign` is left out of the converter's app (the wiring check refuses it without owning modules).
- Whole tree at this merge (8f0e5354): 2,496 result files and 20,532 tests per mode, all pass.

## Notes from P721

- P721 (2ec510d6): `lib/drv/clock`, the clock driver, dense mode (328 product lines; 7 result files, 54 tests; 496
  bytes of static memory, 24 per binding, both pinned). Every test name of the row, `dense_mode_writes_at_s_and_
  leaves_asked_s_0`, and one test per rule D1 to D6. The test kit runs the real host and loop with the driver in
  slot 0. Fuzz: a plain-C model of D1 to D6 checks every tick field for field and the m2 sum (`1 + missed` per
  process); wakes arrive while a tick is held and in the delivery that pushes it. 15 mutants, each killed by a
  directed test and the repeatable fuzz run.
- **For P723 and P724:** `drv` has one inlet, so the loop offers only one held tick before each take; other held
  ticks are pushed at the driver's own turn. In dense mode a binding's first tick counts second 0 itself
  (`missed = N`), so totals match the loop's. Seconds stop at `UINT32_MAX` (no ticks after; the loop kept ticking).
  A wake of an unknown kind or wrong length makes `take` answer false, which stops the server as a wiring defect.
  A binding is `{system, tick_kind, wake_kind}`, the wake in the tick's scope. `drvclock_holding` added (5.2's cover).
- Whole tree at this merge (c76fb60d): 2,503 result files and 20,586 tests per mode, all pass.

## Notes from T646e

- T646e (83e452ce): `systems/money/invoices/view_files`, the replies of `invoices.answered_files` (tools 0 to 2:
  `submit_file`, `list_files`, `submit_reading`); `view_list` keeps 3 to 8. Reads `money.invoices`,
  `money.ledger_shared`, `money.bank`, `money.venue`; no state, no scratch. An answer of its kind for another tool
  gets the family's "not available" text (every call gets a reply), as `view_list` does; a test hands every tool and
  outcome to the view that owns its kind and gets exactly one reply.
- **The first helper library (BU1):** `systems/money/invoices/invoices_lines` (627 code lines: line, checks, pay,
  text, names; writes through a `rows` builder) replaces two identical copies; `view_list` 1,951 → 1,322 lines with
  its tests unchanged. `tools/evborders.py`: kind `helper` (has `<name>.h`, no `src/<name>_glue.c`, no `ev_module` in
  its sources, comments and strings stripped); findings `helper-used-outside`, `helper-depends-on-module`; mutable
  state in a helper is left to review (no cheap check).
- Texts travel whole: the old "not recorded completely" line follows the answer's `TEXT_INCOMPLETE` flag; the
  nearly-full warning after a known file follows `TOPPED_UP`. Mutation: library 6, `view_files` 16, `view_list` 10,
  all killed by directed tests; the fuzz misses one in each view (covered by a directed test).
- Whole tree at this merge (44022a97): 2,512 result files and 20,668 tests per mode, all pass.

## Notes from T649c

- T649c (b1c5e319): `systems/money/books/view_status`, the replies of tools 10, 11, 19 and 20 (1,189 module lines;
  7 result files, 50 tests). The books tool split, found from the old code: `view_status` 10, 11, 19, 20;
  `view_devices` 12 to 15; `view_pnl` 16, 17; `view_export` 18 (`view_lines` 0 to 4 and 21 up, `view_match` 5 to 9).
- Every subsystem fact comes from a public function. Fuzz with a full-text model (1 in 5 inputs renders an injected
  checklist); 15 mutants, each killed by a directed test and the repeatable fuzz run.
- Choices: BAD_MONTH on a close says "is before the books" when `ready_day` is set, else "has not started yet"; the
  "can be closed from" date is the answer's `ready_day` (the old view's fallback is `ask_close`'s now); a DONE close
  with no stored month row gives the broken text; the UNKNOWN-item-to-module-name mapping is the view's own words.
  `aligned_lines_follow_the_column` here checks no leading or doubled spaces (no status text is padded).
- **Follow-up (phase 5):** the venue's base offset (7200 s, with EU summer time applied by `eutime`) is a constant
  in about ten new modules (`VIEW_STATUS_UTC_OFFSET_S`, `ALERTS_`, `ICASH_*`, `VIVA_SYNC_`, `SYNC_VIEW_`,
  `VENUE_CALENDAR_` ...), as `CLUB_UTC_OFFSET_S` in the old code. It should be one constant every module reads.
- Whole tree at this merge (04ddbe6a): 2,519 result files and 20,718 tests per mode, all pass.

## Notes from P703

- P703 (5102361d): a may-wait input (Front's `http.closed`, marked by the club) waits in one 64-byte slot per system
  in host memory, OUTSIDE the inbox (BS2 choice (a): a push that finds the inbox full is refused before any group
  runs, so (b) could not hold). Any later input of its system makes the system ready and comes after the slot in the
  same group; a larger marked input goes to the inbox, ready at once. At most one waits per system; `evhost_close`
  writes it; nothing new is recovered after a crash (`mcpserve_calls_on_started` and `sock_restart` treat every open
  connection as closed). The wait is bounded by dense ticks today; after P751 by BS's 1,000 ms rule and the loop's cap.
- **The space reserve's one place:** `evhost_drain_bytes(config)` (one more `step_bytes` per system with a mark);
  `lib/drv/root` and `tools/bench/phase3` call it instead of their own formulas. Club D 25,165,824 → 27,262,976,
  P 39,944,536 → 42,041,688 (phase3 plan line and `PARITY_NEW_PUSH_MARK` moved with them).
- **Figures** (250 calls, real files): one call alone 8.00 → 6.00 syncs a call; four together 2.04 → 2.03.
- **Open, for P703b (lane G next):** `perf_bench sim` with 16 MiB groups no longer starts (the push mark exceeds
  hostsim's 48 MiB simulated disk); six of ten guard mutants survive the evhost fuzz (it checks only that nothing
  waits too long).
- Whole tree at this merge (b956ccff): 2,522 result files and 20,746 tests per mode, all pass.

## Correction (lead, 2026-12-06): `lib/io` does not leave in phase 6

"Gate dry run on wave5" said the old `lib/io` drivers go in phase 6. Wrong: section 9 deletes `systems/club/**` and
the tools that link it (`tools/parity/old`, `tools/bench/phase3`, `tools/dump/old`), and T699a only `lib/` modules
with no reverse dependency. Every `lib/io` package is still used by new code (`lib/drv/root`: httpsx, posix_clock,
posix_fs, posix_listen, posix_net, posix_rand; `lib/drv/socket`: posix_listen; posix_fs: osal; httpsx: cabundle,
tls_stream; rs256: `lib/fmt/keyset`, `lib/edge/tokencheck`). So their gate findings (denied libc calls included) are
to be fixed or exempted by the owner, as any other code's.

## T649e merged (books `view_devices`, tools 12 to 15)

- Venue's fiscal-register rule of VAT groups is called through its owning module's public function
  `fiscal_register_groups_vat` (one rule in one place); the view holds no copy.
- The view maps each of its four tools to one reply builder in one const table; a call for a tool the view does not
  own gets the broken-text reply, never silence.
- Case (b), a month with no device rows, walks the month as the old code did and answers the old text byte for byte.
- Verified on wave5 after the merge: 2,529 result files, 20,800 tests in each of release and san, all pass.

## Notes from P703b

- The perf bench sizes its simulated disk from the configuration it runs: the push mark (`hostsim_push_mark`:
  `root_push_mark` plus the `evhost_drain_bytes` reserve) plus the loaded file plus 16 MiB for the run; it opens for
  every offered group size, 4 to 16 MiB (`sim_opens_for_every_offered_group`; 3 is refused; the usage text said 2).
  The old fixed 64 MiB disk was the real limit (P703's note named hostsim's 48 MiB).
- Figures unchanged: 6.00 syncs a call alone, 2.03 four together (sim and real files, 250 calls).
- evhost's fuzz has a plain-C model of BS and BS2 (`tests/fuzz_model.c`, `fuzz_fill.c`) and compares every written
  group, `evhost_close`'s included; all ten guard mutants fail a directed test and the repeatable fuzz.
  `ASK_TAIL_MAX` (test kit) is 64 so a marked input can exceed the 64-byte slot.

## Notes from T649d

- Books `view_pnl` (the old `closetool` P&L) reads nine selectors, all required by its wiring, so the old
  "Not available" lines cannot occur in the new code (a read the host guarantees).
- `monthcheck` exports both invoice-month rules (BT2): `monthcheck_invoice_month` and `monthcheck_invoice_month_issued`
  (the old `closetool` rule: tax day, else issued day, else 0), and `monthcheck_invoice_counted` (read, not proforma,
  issued month equal to the month asked), which T649f uses.
- A reply past the text limit is flagged as overflow; a stored class above 9 counts as none; the class tail must be a
  9 or 13 digit EIK. Saturating sums keep the old order of addition; the fuzz model repeats it.
- Its formatters are private copies until T701b switches it to `lib/view/words`.

## Notes from T635b and T635c

- The notifications family is in both dumps: old `notify.record` and `notify.counts` behind `DUMP_OLD_NOTIFY` (the
  default run unchanged); new lines from `notify.list`, and `front.people`'s two remaining selectors of BN4
  (`front.person`, compared with the owner's `people.person`; `front.people_counts`, no old counterpart) behind
  `DUMP_NEW_NOTIFY`. Old and new are byte-equal on a seed converted with `tools/convert/front`; `golden/notify.dump`
  is the old side's dump of that log.
- Counts: new `rejected` is the list's `n_refused` (the converter maps old `rejected` to `notify.refused`); old
  `ignored` adds the note slice's count; only the note's text is compared, not `note_len`.
- T617c's open comparison is closed: `labourwatch`'s raised set is compared with the notify lines.
- **For T691a (the convert check on a real-size log):** the old notes slice keeps a note for a second `done` of the
  same notification (which the list ignores); the new list does not. A real log should not have one; if the real
  dump shows it, it is this old defect, to be added to port.md Appendix B, not fixed in the new code.

## Notes from T701a

- `lib/view/words` (ruling BU2) is the one formatter library of replies: date, month, time, clock, hours and minutes,
  count, euro, signed amount, code/sum/money (booktool) and money with a blank code (closetool, two functions because
  the old texts differ), UUID, cents as text. Every listed view uses it (plus sync_view, bank_ask, ask_labour,
  ask_shifts); 1,479 lines of private copies removed for a 224-line library. Kept apart because their output differs
  from every library form: card money, shifts pay, the unclamped day copies (reservations, ask_shifts), calendar's own
  clock, the arrival clock, the weekday tables, invtool's money form (in `invoices_lines`). A view that held a lower
  instant bound keeps it in a one-line wrapper, with a test that its output equals the library's for every input.
- One byte of a value cell in the reply builder (the cell's key, ignored by the text renderer) now names the
  amount's key where a view wrote the currency code under a second key: the stored `call.reply` tail differs in that
  byte; the text is the same.
- Mutation: view_status's `noun` and `clamp` and invoices_lines' `singular` mutants moved to `lib/view/words`'
  script (its README table says which covers which).
- T701b switches the views merged with private copies since (view_pnl, view_devices) and those in flight (view_export,
  view_requests).

## Notes from the batch of 2026-12-06 (P727, P716, T618a, T618b, T651b, T645f, T649f)

Verified together at 838159d6: 2,646 result files and 21,274 tests in each of release and san, all pass.
- **P727** (runtime test kit): `evtest_kit_config.need` (NULL by default) checks a module's `need` against what it
  posts on every tick and start (the tick design, BI/BK); 19 guard mutants, each killed by a directed test and the
  fuzz. The hook runs after `evtest_kit_step` and `evtest_kit_start`, not after `evtest_kit_deliver`.
- **P716** (BW4): the guard reuses the previous guard's state digest where only engine code ran between, and the plan
  and step-byte digests use the word digest (record seals stay CRC-32C, they are stored); a four-lane digest gave
  nothing (the compiler already vectorizes). Verify of W1: 18.64 s to 11.03 s (1.69 times). Every check is made on
  the same bytes at the same point; no merged test changed. P714's `w1.raw` no longer replays at e23ce93f (catalog
  changes since); W1 was made again from the same case and seed.
- **T618a, T618b** (parity cases, calendar and shifts): 110 and 75 old tool tests settled (module test, case block,
  or unreachable with a note); old and new transcripts and dumps equal after every case; no accepted difference.
  The converter refuses a stored calendar status above 4 (`CONVERT_RANGE`), so the old `every_status_has_its_word`
  is checked for 0 to 4 only.
- **T651b** (books converter): invoices compared directly with the old code on 120 seeds; bankbook, recon, fiscal
  and monthend by pinned digests (global names clash). A pool stop is named only when the refusal equals the pool's
  free room; an EIK or BIC announced but never arrived stops the conversion (`eik_never_arrived`,
  `bic_never_arrived`; ruling O: the old "problem" state is never lost).
- **T645f** (bank `view_requests`): the bank helper `bank_lines` holds only bank-domain helpers (limit, not-shown,
  saturating sum, the old clamped instant that differs from `words_put_time`, the account label from plain values);
  plain formatting goes through `lib/view/words`.
- **T649f** (books `view_export`), after two stops: the books facts are public functions of the modules that own the
  data (`bankbook_account_label`, `fiscal_device_label`, `fiscal_reports_held`, `monthend_class_held`,
  `monthend_waived`, `monthend_fiscal_waived`); `books_labels` (BU1 helper) formats them; `view_lines`, `view_match`,
  `view_status`, `view_devices` and `view_pnl` switched (and to `lib/view/words`: T701b is done with T645f's bank
  views). `view_export` is 1,410 code lines against the port's 780 (the old export alone is about 1,000; not
  compressed to meet the budget). The fuzz found undefined behaviour (arithmetic on NULL for an empty invoice
  number), fixed. The invoice kind names are now in two places (`invoices_lines`, `books_labels`): T705a moves them
  into `money_invoices`.

## Notes from T651c, T650b and T618d

- **T651c** (old dump, Money): `DUMP_OLD_MONEY` (flag 4) prints money, cash, pos, bank, invoices, books (bankbook,
  recon) and monthend after notify and before sync; the default run unchanged. Lines sorted by key, never by slot.
  Left out, with the README's reasons: reserved bytes, ring positions and slot indexes, text-pool layout, the ledger
  `order` array, the match book's derived `*_allocated`/`*_unbalanced` arrays (the per-month unbalanced count is
  printed), the invoice IBAN table index (the stored IBAN is printed). The raised sets of `payreq`, `watch` and
  `monthcheck` are compared through the notify dump (as T617c did).
- **T650b** (Money's system): five subsystems (money 10, pos 7, bank 8, invoices 7, books 18 instances), five shared
  modules, `money_foreign`, `call_2_module` per subsystem; BU1 helpers not instanced. No 4.5 limit exceeded (books
  18, at most 9 reads a module, 5 shared modules). The largest bound is the routed `call.request_2` at 3,857,016
  bytes, so `step_bytes` is 4,194,304 (4.8 said 8 MiB). **For the performance lane:** a Money call step reserves
  almost a whole 4 MiB group. Strict wiring does not report a missing `declare.row` route (a known gap, pinned).
- **T618d** (feedback cases): 103 old `reqtool` tests: 79 case blocks, 17 module tests, 7 unreachable; no accepted
  difference. Full comments and history (4,096 steps) are left to module tests (a case holds at most 4,096 steps).
- Verified at 66fd3d27: 2,691 result files and 21,434 tests in each mode, all pass.

## Notes from T705a

- The invoice kind names are held once: `money_invoices_kind_name(uint8_t)` in the shared module (NULL and length 0
  for kind 0 and past the table). `invoices_lines_kind_name` returns it unchanged; `books_labels_invoice_kind_word`
  keeps its empty non-NULL text for kind 0 and past the table; `invoices_ask` parses a kind by the same table (exact
  case, no aliases, as the old parse). Kept apart on purpose: the tool table's JSON enum (pinned to the golden
  `tools/list`), the test models (a model never calls the code under test), and the old `systems/club` copy.
- Its branch committed two libFuzzer crash files at the root (from a mutation run); removed at merge (03f3c0f0),
  the root now ignores libFuzzer artifacts, and COMMON5 sends fuzz artifacts to scratch.
- Verified at 03f3c0f0: 2,692 result files and 21,440 tests in each mode, all pass.

## T679a: venue configuration at start

Design written before the code (deploy rehearsal D750 found that `icash.tills`, `viva.config` and `d1.brands` stay
unconfigured; "No `initial` for `d1.brands`" above and T676b's note left the filling to the club application).

- **What is read.** At start the root reads, by value and only as local values (`secrets_local`: keys without a host
  line), `ICASH_DOOR_REGISTERS`, `ICASH_BAR_REGISTERS`, `ICASH_CASH_PAY_TYPES`, `ICASH_CARD_PAY_TYPES`,
  `ICASH_TIP_ITEMS`, `VIVA_TILL_TERMINALS`, `VIVA_SALES_FROM` and `D1_BRAND_1` to `D1_BRAND_8`, with the old formats
  and refusals (`icashwire_config.c`, `vivawire_config.c`, `d1wire_config.c`; icash.md 10, d1.md 2). The parsers are
  the club's (`apps/club/venue`, composition: the keys are the club's, `lib/` stays generic). `ICASH_RECEIPTS_FROM` is
  not read: T672b dropped it from `icash_request` (its README, "Changes from the old builder") and no selector holds it;
  it only matters for a log without a sales mark, which a converted log has.
- **Events.** One new internal input kind per connector catalog, appended (catalogs only grow; each lock produced
  again with `tools/evlock.py write`, `evlock grows` accepts an appended entry): `icash.tills_set` (224 bytes, the
  layout of `icash.tills`), `viva.config_set` (72 bytes, the layout of `viva.config`) and `d1.brands_set` (8 bytes,
  `count` 0 to 8, then `count` records of 96 bytes, the layout of one `d1_parse_brand`). They hold venue
  configuration, never a secret. Outside's inputs go from 10 to 13.
- **Folds.** `icash.parse_receipts`, `viva.parse` and `d1.parse` gain one fold each, of their own new kind into their
  until-now constant selector: the whole selector becomes the event's value (the brands: the records, the rest zero).
  No `rt.started` fold: the configuration stays across restarts, so a replay of the log reproduces it.
- **The root (generic).** `root_config` gains `settings` and `setting_count` (the `reserved` slot): rows
  `{system, kind, selector, state_bytes, make}`. At step 2, after the access checks and the application's check, each
  `make` runs on the local values without a state: a refusal prints `<program>: the configuration value is invalid:
  <problem>` (the key and the rule, never the value) and exits 1 before any directory is touched. After the open and
  the issuer, each `make` runs again with the folded state of its selector and posts its event only when the value
  differs from that state (a restart with the same file posts nothing; a changed or removed key posts once). Each
  setting has its own inlet, retried every turn as the issuer's, and the start waits for them.
- **A missing key** gives the unconfigured value: all five iCash map keys absent, no terminals (every terminal a
  till) and no start day for Viva, no brand in a missing `D1_BRAND_n`; a key removed after a run posts the unconfigured
  value once. **Departures:** an invalid value refuses the start (the old app ran with that connector "not configured");
  a map with some but not all five iCash keys refuses the start (old: not configured); with no map at all the new iCash
  connector still calls (old: no call) and classifies no register, pay type or tip.

## Notes from P762

- P762 (sb1, 2026-12-12, on d47dd36f): one stored group per call. `evhost_config.links_in_group` (the club sets it)
  lets a system take a record routed to it earlier in the same group: evlink reads the group area after the synced
  end (`evlink_area`, the record copied into the target's window). The club's call goes from three groups (6.02
  syncs) to one (2.04); p50 per read 15.8 to 6.1 ms on a real disk (the 6 ms target waived by the lead), stored bytes
  3,758 to 3,669 a call.
- **Amendment to C9 and BY1 (lead, 2026-12-12):** an origin may sit earlier in the same group as its RECEIVED, because
  a group commits atomically. Still refused: an origin after its copy (`model_reports_an_origin_after_its_copy_in_the_same_group`,
  `an_origin_earlier_in_the_same_group_resolves`), an origin in a group that is torn or uncommitted at replay (only
  synced bytes are read: `a_reference_to_a_missing_origin_is_damage`), and an origin in a later group
  (`model_reports_an_origin_in_a_later_group`). The rule moved in `evlink_model.c` (recovery and replay) and
  `rawfile_resolve`.
- Ruling 2 of the lead: storing each reply once needs the rest of format 2 (P710c to P710i) and an offline rewrite
  of the live format 1 file; it becomes its own task after the cutover, with the converter and a rehearsal. Ruling 3:
  `tools/list` stays stored in full; deduplicating constant replies goes with format 2.
- Expectations moved: club syncs (fresh start 42 to 32, restart 32 to 20 (68 to 66 with 8 steps), restart after 120
  people 22 to 20) and crash points (84 to 64, 64 to 40: four write points a group fewer); perf drive's four first
  calls of a new caller: the ask and its `caller.known` run in the first call's group, so no call waits for a tick
  (2,000 to 0 simulated ms, 26 to 4 syncs; port.md Appendix B row 22). Parity: the invoices `held` case now equals the
  old side (its raise was stamped T+2 by the new host's grouping, now T) and is checked like any group; the
  notifications `held` case keeps one held line, now the second labour finding (old T+1, new T+2, the runner's tick);
  the iCash drift case's three accepted window starts and notice moved one second (kind 5, windows still overlap);
  the iCash and D1 crash sweeps now expect, at their first three points, the whole call lost with its uncommitted
  group (`check_lost`: answer `http 0`, nothing sent, nothing kept).
- **Client-visible note (lead, 2026-12-12):** a call's steps commit in one group, so a crash before that group's
  COMMIT loses the whole call, request included: nothing of it is stored, nothing is sent to an outside system, and
  the client gets no answer (the connection drops). A call is never half-applied. A retry of an unanswered call is safe
  for this window; one window remains: a crash after the COMMIT and before the answer leaves (the answer is an outlet,
  delivered after the COMMIT) leaves the call applied but unanswered, so a retry of a call that is not idempotent (an
  add) can apply it twice. Reads, updates by key and refused calls are safe to retry in both windows.

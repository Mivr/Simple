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
| 2026-12-02 | No task touches the deployed server, its log or its credentials. The proof of the data conversion uses generated logs of full size, not production data | The repository is public, and production is not part of this wave |

## Open for the owner

| Date | Question | What continues meanwhile |
|---|---|---|
| 2026-12-02 | The new binary has no `import` command; the converter of phase 5 covers its one use. Agree or keep it? | Everything; removal of old code is phase 6 |
| 2026-12-02 | Changing the idle conformance check to allow stored clock ticks (above) | Everything; the check is only run by the lead |
| 2026-12-02 | Five differences a client could see (`host.md` section 1.1): request bodies capped at 60 KiB instead of 64; the three MCP header values capped at 3,328 bytes together; a call id above 256 bytes refused; an "outcome unknown" answer after 100 seconds without a reply; up to four requests in progress at once. The reviews found none reached by today's clients | Everything |
| 2026-12-02 | An operator change at cut-over: every secret sent to an outside service needs a line naming the hosts it may go to; a secret without one is never sent | Everything; it matters only when the new binary is deployed |
| 2026-12-02 | The extra clock tick the old server pushes right after every writing request is dropped; watchers and connectors react up to one second later | Everything |
| 2026-12-02 | Whether house style becomes a gate judge or stays a script per repository (`plan/gate-events.md`, section 7) | Everything; it only affects where the check lives |

## Known limits found while building

| Date | Limit | What is done about it |
|---|---|---|
| 2026-12-02 | Raw event file: if the 40 bytes of the last group's COMMIT record are damaged on disk, that group cannot be told from a torn tail and is cut at the next open, although it was acknowledged. Damage anywhere else is detected and refuses the open (found by the implementer of `lib/rt/rawfile`) | Recorded. A second copy of the COMMIT, or a committed-up-to mark in another place, would close it; the runtime designer is asked for a proposal before the file format is used for real data |
| 2026-12-02 | Catalogs: a reserved field declared with a range that starts above zero makes every event of that entry fail the value check, and nothing refuses such a declaration (found by the implementer of `lib/rt/evcat`) | Recorded; a lint rule in `tools/evlock.py` is added with the next change of the check scripts |

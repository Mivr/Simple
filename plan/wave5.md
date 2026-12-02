# Wave 5: align the code with the target architecture

*2026-12-02 · status: frame written by the lead; the design files under `plan/wave5/` fill it in*

The target is [docs/architecture.md](../docs/architecture.md) as revised on 2026-12-02. What the gate will
enforce is in [gate-events.md](gate-events.md). This wave changes the code of the first application until it
has that shape. It adds no feature.

## 1. Goal and non-goals

- **Goal:** the first application runs on the target runtime: variable-size events with the 32-byte header,
  every event stored in one raw event file, four systems with mandatory borders, a host made of a core and
  drivers, HTTP and MCP served by pure modules from an endpoint table, and no tool code in the host: each tool's argument checks and reply texts are pure
  modules of the subsystem that answers it.
- **Reliability comes first.** A step is finished when it is proven, not when it compiles. Where speed and
  proof compete, proof wins.
- **Not in this wave:** new tools or behaviour, links between machines, the archive, workers, per-person
  encryption, deployment. What MCP clients see stays the same, tool for tool, unless a design file lists the
  difference and why.
- **Production is not touched.** No task reads from or writes to the deployed server. The cut-over to the new
  binary is the owner's decision and is not part of any task.

## 2. Rules for every task

These are stricter than the rules of earlier waves and replace them where they differ.

| Rule | Value |
|---|---|
| Function body | at most 20 lines and 20 statements; tests 30 |
| Parameters, nesting, cyclomatic complexity | at most 4, 3, 10 |
| File, line | at most 500 lines, 160 characters |
| Module | at most 2,000 code lines, tests not counted |
| Memory | static only; no allocation, no recursion, no variable-length arrays |
| Style | no comments, no macros beyond include guards, no one- or two-letter names |
| Purity | a module has no writable data, does no I/O and calls no other module; only drivers do I/O |
| Tests | every public behaviour has a test named after it; every parser and every `validate` has a fuzz target; every file format has a crash-point test on the simulated file system |
| Modes | every test passes in release and under the sanitizers |
| Public repository | no real name, address, host, key, amount or product list anywhere |

- **One task, one module, one worktree** under `/data/simple-wt/<TASK>`, branch `task/<TASK>`.
- **A task never weakens a check or an existing test.** If a contract cannot be met, the task stops and
  reports; it does not change the contract.
- **The lead merges.** Before each merge the lead re-runs the task's tests and the whole tree in both modes.
- **Workers run on Opus or Sonnet**, at most four at a time, and start no helpers.

## 3. Contracts that are already fixed

Taken from the design; a design file may refine them but not contradict them.

- **The event head** is 32 bytes: `len` (payload bytes), `kind`, `reserved`, `seq`, `cause`, `time_us`
  (design, section 4.1). The payload follows, aligned to 8. An event is at most 64 KB, head included.
- **A module has one entry point** and emits through `ev_reserve` and `ev_commit`. It reads state only
  through the view it is given. The product owns this contract header; once merged it is frozen.
- **A catalog entry** is a C struct for the fixed part, at most one variable tail, and a descriptor row. Its
  identity is the hash of its layout. Catalogs only grow; a lock file is checked in.
- **Every event is stored**, in one raw event file per host, before any reply leaves or any driver acts.
- **Four systems:** Venue (calendar, people, reservations, staff, feedback), Money (money, bank, invoices,
  books, pos), Outside (icash, d1, viva), Front (http, mcp, access, notify). An event that crosses systems is
  delivered in a later step.
- **A driver** takes a request event, does the I/O and pushes a result event. It parses nothing and decides
  nothing.
- **Tools and endpoints are declared by events** and served from the endpoint table.

## 4. Phases

Each phase ends with its exit check passing on the integration branch.

| Phase | What | Exit check |
|---|---|---|
| 1. Runtime | The contract header, catalogs with lock files, the sequencer with scopes and systems, the raw event file, replay | A two-system sample application runs, crashes at every write point in simulation and recovers to identical state; a replay re-runs every handler and compares outputs byte for byte |
| 2. Host | Drivers (socket, HTTPS client, clock, blob files, secrets) and the generic pure modules (HTTP, MCP, access, outgoing calls), the endpoint table, the argument and view libraries and the renderer | The sample application serves a declared tool over MCP in simulation, end to end, with no tool code outside its subsystem |
| 3. First subsystems | `people` and `reservations` on the new runtime and framework: one simple case and one with cross-field rules and state lookups | Their tools answer exactly as the old ones on the conformance cases; lines of code, events per second, nanoseconds per event and stored bytes per request are measured and written down |
| 4. Port | The other subsystems, one system at a time | Per tool family: same answers as the old code on the conformance cases; per system: no dependency crosses its border except through external events |
| 5. Data | A converter from the old log to the raw event file, and the lake writer | State rebuilt from the converted file equals state rebuilt by the old code from the old log, for every selector, on a full-size log |
| 6. Removal | The old runtime, the hub, the old composition root and the tool modules are deleted | The tree builds and passes without them; the binary serves every tool family |

Phase 3 is a checkpoint. If the measurements show the design costs more than it saves, the lead writes that
down with the numbers before phase 4 starts.

## 5. Branches

- **Integration branch:** `wave5`, cut from the branch that holds the revised design.
- **`main` stays as deployed.** Nothing from this wave reaches `main` before phase 6 is done and the owner
  agrees.
- **Old and new live side by side** until phase 6: new code goes into new modules; the old modules keep
  building and passing until they are deleted.

## 6. Enforcement until the gate is ready

The gate cannot grade this repository yet (gate-events.md, section 3). Until it can:

- the rules of section 2 are checked by the lead's review of each task and by the checks the runtime design
  defines (`plan/wave5/runtime.md`): the wiring check, the catalog lock check and the border check;
- every such check is written so that the gate can take it over later without changing the product.

## 7. Design files

Written by one designer each, reviewed by an independent reviewer before any implementation starts.

| File | Covers |
|---|---|
| `plan/wave5/inventory.md` | Measured facts about today's code: every event type, state layout, cross-module read, tool action and library module |
| `plan/wave5/arguments.md` | Measured facts about every tool's arguments: formats, checks, their order and every error text |
| `plan/wave5/rulings.md` | The lead's rulings on the design reviews; binding for the three designs |
| `plan/wave5/runtime.md` | Phase 1: contract header, catalog form and lock, sequencer, scopes, systems, raw event file, replay, interim checks |
| `plan/wave5/host.md` | Phase 2: drivers, HTTP, MCP, access, outgoing calls, endpoint declarations, views, the composition root |
| `plan/wave5/port.md` | Phases 3 to 6: the order of subsystems, how each is ported and proven, the converter, the lake writer, removal |

Each design file ends with its split into tasks: one module per task, its paths, what it depends on, and the
tests that prove it.

## 8. Decisions

Decisions the lead takes while the wave runs are recorded in `plan/wave5/decisions.md` with the date and the
reason, so the owner can review them. A question only the owner can answer is listed there as open, and the
work that does not depend on it continues.

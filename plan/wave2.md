# Wave 2: write tools, more subsystems, adapters to outside systems

*2026-11-29 · shared contracts for parallel tasks · orchestrator document*

Wave 1 gave a server with one read-only tool over one module. Wave 2 makes `clubd` the central system: tools that
write, seven subsystems, and adapters inside `clubd` that mirror outside systems and send changes back to them.

This file fixes what every task shares. Each subsystem has its own contract file in [wave2/](wave2/).

## 1. Shape

```
client ──HTTPS──▶ sign-in proxy ──▶ clubd
                                     ├─ subsystems (pure): calendar, people, feedback, reservations,
                                     │    money, staff, pos
                                     ├─ adapter subsystems (pure): one per outside system
                                     ├─ base: kit (shared types), hub (modules → one runtime)
                                     └─ root: log, listener, timer, HTTPS client, credentials
```

- **Every change is first a fact in the log of `clubd`.** Outside systems follow.
- **A subsystem** is `systems/club/<subsystem>/` with a state module and a tool module, as `calendar` has `cal`
  and `caltool`.
- **An adapter subsystem** has a wire module (stateless codec: builds one request, turns one response into command
  records) and a sync module (a state machine that decides the next call). `root` does the network exchange.
- **Mirror in:** the adapter pulls and issues "set" commands to the owning subsystem.
- **Changes out:** a tool records a change request in the owning subsystem. Tools show the mirror with waiting
  changes applied on top, marked as not yet applied outside. The adapter pushes, and the change ends as applied or
  failed with a reason.
- **Who wins:** a waiting change beats what the mirror brings. With no waiting change, an outside edit is accepted
  into the mirror.

## 2. Rules for every task

- [AGENTS.md](../AGENTS.md) and `gate/AGENTS.md` apply in full. One task, one worktree, one branch.
- Touch only the paths your task lists. Public headers are the contract: names, types, constants and signatures
  are fixed. If one cannot work, stop and report; do not change it on your own.
- Static memory, no allocation, no recursion, every return value checked, files at most 500 lines.
- **Style:** no comments, no macros (only those of `gate/ctest/ctest.h`, in tests), `#pragma once`, functions of
  about 25 lines or fewer, `enum` or `static const` for constants. The contract goes into names and types, then
  into tests named after the behaviour they prove, then into a short `README.md` in the module directory.
- Code that reads outside input (JSON from a client or from an outside system) ships a `c_fuzz` target.
- This repository is public: every fixture value is invented. Field names of outside systems are fine.
- Done means: your targets pass in `toolchains//:linux_release` and `toolchains//:linux_san`, every result line is
  `pass`, and the whole tree still passes in both.

## 3. Events

The envelope is `ev_t` of `lib/rt/ev`: 24-byte header, 72-byte payload.

**Type ids.** A subsystem owns 256 ids from its base in `systems/club/base/kit/kit.h` (`CLUB_BASE_*`). New
subsystems place commands from `base + CLUB_COMMANDS_AT`, facts from `base + CLUB_FACTS_AT` and signals from
`base + CLUB_SIGNALS_AT`. `calendar` keeps the ids it has. An id, once in a log, is never reused or re-laid-out; a
changed payload gets a new id.

| Kind | Class | Enters as | Leaves as |
|---|---|---|---|
| Command | `EV_EPHEMERAL` | input (tool, adapter, import) | nothing; a reactor answers it with facts |
| Fact | `EV_DURABLE` | emitted by a reactor; input on replay | appended to the log |
| Signal | `EV_EPHEMERAL` | emitted by a reactor, or input from `root` | handed to `root` when no reactor consumes it |

**Rules for reactors and folds.**

1. A command is answered by exactly one reactor, with at most 8 events. A refused command is answered with the
   subsystem's `*_REJECTED` fact carrying a reason code. A command that would change nothing (the same set again)
   produces no fact at all, so a repeated pull adds nothing to the log.
2. **A reactor that emits facts consumes only commands and signals, never facts.** On replay every fact is fed in
   again as an input; a reactor that turned facts into facts would write them twice.
3. Folds consume facts only. A fold is a pure function of (slice, event): no clock, no I/O.
4. Ranks: domain reactors `CLUB_RANK_DOMAIN`, sync reactors `CLUB_RANK_SYNC`, root `CLUB_RANK_ROOT`.
5. Payload structs have no implicit padding and are pinned with `_Static_assert` on size and offsets.
6. Money is integer euro cents. Times are Unix seconds UTC. A night is the local date, as days since 1970-01-01,
   of a moment minus 12 hours (`lib/fmt/eutime`, `CLUB_UTC_OFFSET_S`).
7. Mirrored records keep the outside id. A UUID is 16 raw bytes. A numeric outside id and a counter born in
   `clubd` are stored with `club_id_from_u32` when a 16-byte id is needed.
8. "Set" facts are idempotent: the same set twice leaves the slice byte-identical.
9. Secrets never enter an event or a slice.

**Slices.** A subsystem owns four slice ids from its `CLUB_SLICE_*` base. Keep a slice small: the runtime copies
and compares a slice around each fold call until task T20B removes that. Aim for 256 KB or less per slice and put
long text in a slice of its own, so short facts do not pay for it. Every capacity is an `enum` constant, every
"full" case is a rejection reason with a test.

**Who and when.** `root` appends one `CLUB_CALLED` fact (person, tool, wall time) before the facts of every tool
call that writes; they share the header field `corr`. A module puts a person id or a time in its own payload only
when one of its selectors needs it.

## 4. `systems/club/base/kit`

Header-only contracts plus id helpers. The header in the tree is the contract; in words:

- `club_module_t`: what a state module exports for composition: its type table, its folds (slice id, slice bytes,
  consumed types) and its reactors (consumed types, slices read, emitted types, `max_emit`, rank). Every state
  module exports one `const club_module_t <module>_module`.
- `club_toolset_t`: what a tool module exports: its `mcp_tool_t` table, the size of its context struct and a
  `bind` function that fills the context from a `club_env_t`. Every tool module exports one
  `const club_toolset_t <module>_toolset`.
- `club_env_t`: what a tool sees: `slices` (read any registered slice by id), `sink` (submit one command, get back
  the facts it produced), `call` (the person calling and the wall time, refreshed by `root` before each call).
- `club_submit`: runs one command to completion. `CLUB_SUBMIT_OK` means the facts are in the log; the tool reads
  them to learn the outcome (a new id, or a rejection reason). The tool then answers from the slices, which
  already include the change.
- Root signals: `CLUB_TICK` (about once a second and after every tool call that writes), `CLUB_SYNC_NOW`,
  `CLUB_NET_WANTED` (emitted by a sync reactor: adapter, operation, call number, deadline, 56 argument bytes),
  `CLUB_NET_DONE` (input from `root` after the exchange: outcome, HTTP status, number of commands issued).

A tool that needs several commands for one user action (a record and its text parts) submits the record first.

### Adapters

An adapter subsystem exports one `const club_adapter_t <name>_adapter` next to the `club_module_t` of its sync module.

- The **sync module** is an ordinary state module. Its reactor consumes `CLUB_TICK`, `CLUB_SYNC_NOW` and
  `CLUB_NET_DONE`, reads its own slice and the slices of the subsystems it serves (to find waiting changes), and
  emits `CLUB_NET_WANTED` signals and its own facts (cursors, last outcome). It never has more than one call in
  flight. It spaces calls to respect the outside system's limits and backs off after failures. It holds no secret.
- `build(session, config, slices, wanted, scratch, request)` is called by `root` for one `CLUB_NET_WANTED`. It
  writes the request (method, host, path, content type, authorization value, body) into `scratch` and points
  `request` at it. `config` gives values from the credentials file by key. `session` is memory owned by `root`,
  `session_bytes` long, zero at start, for secrets that live only for a session.
- `parse(session, wanted, http_status, body, arena, out, done_arg)` is called with the whole response body. It
  issues command records through `out` (to the owning subsystems, and to its own sync module if needed), in
  streaming fashion so a large list never needs a second copy, and returns the outcome. `done_arg` travels back to
  the sync reactor inside `CLUB_NET_DONE`.
- `status(sync_slice, out)` feeds the `get_sync_status` tool.

`build` and `parse` are pure functions of their arguments: no clock, no I/O, no statics. They are fuzzed.

## 5. `lib/ds/textparts`

Text longer than a payload travels as parts of at most 52 bytes, one part per event, in order.

- `textparts_count(text)`: number of parts; 0 for empty text or text that needs more than 255 parts.
- `textparts_make(text, part, out)`: fills `part`, `n_parts`, `len` and `text` of part number `part`. Cuts fall on
  UTF-8 character boundaries. `owner` and `field` are left zero for the caller.
- `textparts_apply(state, dst, cap, part)`: part 0 restarts the text; part k is accepted only after part k-1 of
  the same count; a part that does not fit `cap` is refused and the state is unchanged. Returns
  `TEXTPARTS_COMPLETE` on the last part.
- `textparts_text(state, dst)`: the text when complete, otherwise empty.

A module that stores text declares its own command and fact ids whose payload is `textparts_part_t`, and says
what `field` means. Text of 52 bytes or less may sit inline in the module's own payload instead.

## 6. Changes to existing modules

| Task | Module | Change |
|---|---|---|
| T201 | `lib/fmt/mcp` | `mcp_tool_t` gains `uint8_t flags` (`MCP_TOOL_READ_ONLY = 1`, `MCP_TOOL_DESTRUCTIVE = 2`, `MCP_TOOL_IDEMPOTENT = 4`), written as tool annotations. `mcp_server_t` holds toolsets (`tools`, `n_tools`, `ctx` each) instead of one table and one context. The tool function signature does not change. |
| T201 | new `lib/fmt/claims` | Reads one string claim from the payload of a compact JWT without checking the signature. |
| T204 | new `systems/club/base/hub` | Builds one validated runtime from a list of `club_module_t`, owns the slice memory, runs one input to completion, hands facts and signals to its caller, replays facts with all outputs discarded. Pure: no I/O. |
| T204 | `systems/club/root/app` | Uses `hub`. Resolves the caller's email to a person (adding the person on first sight), writes `CLUB_CALLED`, binds the toolsets. A failed log append stops the process; the slice undo copy goes away. |
| T205 | `systems/club/root/app`, `clubd` | Ticks, the executor for `CLUB_NET_WANTED`, the credentials file, import into the running service. |
| T206 | `systems/club/calendar` | Series on events (see below). |
| T20B | `lib/rt/rxwire`, `lib/rt/rxindex`, `lib/rt/rx` | 256 types in a wiring instead of 128; slice version tracking can be switched off. |

## 7. Fixed interfaces between subsystems

A subsystem reads another's slice only through that module's selector functions. These are fixed here so the
subsystems can be designed in parallel; each owner may add more.

```c
uint32_t people_by_email(const people_slice_t *s, core_str_t email);
bool people_exists(const people_slice_t *s, uint32_t person);
core_str_t people_name(const people_slice_t *s, uint32_t person);

const cal_entry_t *cal_event(const cal_slice_t *s, const uint8_t id[16]);
size_t cal_events_between(const cal_slice_t *s, int64_t from_utc, int64_t to_utc, const cal_entry_t **out, size_t cap);
bool cal_event_series(const cal_slice_t *s, const uint8_t id[16], uint8_t series[16]);
core_str_t cal_series_name(const cal_slice_t *s, const uint8_t series[16]);
```

`bool people_active(const people_slice_t *s, uint32_t person);` is fixed too. `people_exists` is true for removed
people as well, so old records still show a name; a subsystem that takes a person for new work (a shift, an
assignment) checks `people_active`.

Person id 0 means "nobody". `people_slice_t` is slice `CLUB_SLICE_PEOPLE`; `cal_slice_t` is `CLUB_SLICE_CALENDAR`.

## 8. Tools

- Names are `verb_noun` in lower snake case. Titles and descriptions are English and say what the tool does, what
  it needs and what it does not do. A write tool's description says whether the change is immediate or waits for
  an outside system.
- A tool takes a night as `date` (`YYYY-MM-DD`, the local date the night starts) and an event as `event_id` (UUID
  text). Where both make sense, either is accepted.
- Output of every new tool is plain text: one record per line or short block, stable field order, ids included so
  the next call can use them, and a first line that states the count or the outcome. `list_upcoming_events` keeps
  the JSON it returns today.
- Times are shown in local time (`lib/fmt/eutime`, `CLUB_UTC_OFFSET_S`) as `YYYY-MM-DD HH:MM`, never in UTC. Money
  is shown as euro with two decimals.
- A write tool answers with the outcome first ("Added.", "Requested; not yet on the POS.", "Refused: table B3 is
  taken."), then the record as it now is.
- Every tool declares its flags. A tool that changes anything is not read-only; a tool that removes or cancels is
  destructive.
- Arguments are validated before any command is submitted; a bad argument is a tool error that names the argument.
- A refused action (a rejection fact, or a rule the tool checks itself) is a tool error: `is_error` true and a text
  that starts with `Refused: ` and says why in plain words. "Nothing found" is not an error.

## 9. Tests every state module ships

Layout (sizes and offsets), fold per fact, reactor per command including every rejection reason, capacity (the
last free slot, then full), idempotent set, replay (feeding the produced facts into a zeroed slice gives the same
bytes), and one test through the real runtime with the module's `club_module_t`.

## 10. Subsystems

| Subsystem | Contract | State module | Tool module |
|---|---|---|---|
| `calendar` | [wave2/calendar.md](wave2/calendar.md) | `cal` | `caltool` |
| `people` | [wave2/people.md](wave2/people.md) | `people` | `peopletool` |
| `feedback` | [wave2/feedback.md](wave2/feedback.md) | `requests` | `reqtool` |
| `reservations` | [wave2/reservations.md](wave2/reservations.md) | `resv` | `resvtool` |
| `money` | [wave2/money.md](wave2/money.md) | `sales`, `forecast` | `moneytool` |
| `staff` | [wave2/staff.md](wave2/staff.md) | `shifts` | `shifttool` |
| `pos` | [wave2/pos.md](wave2/pos.md) | `catalog` | `postool` |
| adapters | [wave2/adapters.md](wave2/adapters.md) | wire and sync modules | `synctool` |
| platform | [wave2/platform.md](wave2/platform.md) | `hub`, `claims`, `httpsx` | - |

## 11. Rulings after the contract round

The subsystem contract files were written in parallel. Where one of them disagrees with this file or with a ruling
below, this file wins. An implementer who finds another conflict stops and reports it.

1. **Refusals are tool errors** (section 8). `people.md` says otherwise; follow section 8.
2. **Local time in tool text** (section 8). `money.md` proposes UTC; follow section 8.
3. **`people_active`** is what `shifts` calls where `staff.md` says `people_exists` for "unknown or not active".
4. **Feedback text limits are raised:** title 160 bytes, body 4,096 bytes, comment 1,024 bytes, status note 48
   bytes. The implementer of `requests` changes the constants and the pinned sizes that follow from them, and
   nothing else in the header. The larger slices are accepted because T20B switches slice version tracking off.
5. **`reqtool` holds `const people_slice_t *`** (the header is changed). `shifttool` keeps only its `club_env_t`
   and reads the people and calendar slices through `club_slice`.
6. **One disk sync per input.** T20D adds `dlog_append_batch` to `lib/rt/dlog`: it frames several events into
   caller scratch and writes them with one synced append. The storage port has no unsynced write, and is not
   changed. The composition root collects every fact of one input and appends them as one batch before the
   answer leaves. The existing `dlog_append` keeps its behaviour.
7. **`mcp_server_t.admit`** from `platform.md` is accepted: it lets the root refuse a call without a known caller
   and learn which tool runs.
8. **No tick inside a tool call.** The root runs ticks only between requests, so a tool that submits several
   commands (a record, then its text parts) is never interleaved with a tick.
9. **A domain reactor may emit facts on `CLUB_TICK`** (`shifts` freezes an event's shifts when it starts). Such a
   reactor must be idempotent: a second tick for the same condition emits nothing.
10. **Event history is kept.** The capacities chosen (512 events, 704 events with shifts, 1,024 nights, 2,048
    reservations) give three to seven years. Pruning is a later wave.
11. **Task names.** Platform: T201-mcp, T201-claims, T202 (`textparts`), T209 (`eutime`), T20B (`lib/rt` limits),
    T20D (`dlog` batch append), T204-hub (which also implements and tests `systems/club/base/kit`), T204-app
    (needs T20D and uses `dlog_append_batch`, one batch per input), T205-app, T20S (`synctool`), T208
    (`lib/io/httpsx`). Subsystems: one task per state module, then one per tool module, as each contract file
    lists them.

### Rulings after the independent review

12. **Tool flags.** `lib/fmt/mcp` accepts only the flag values 0, 1 (`MCP_TOOL_READ_ONLY`), 2, 4 and 6. A read-only
    tool declares `MCP_TOOL_READ_ONLY` alone, never together with `MCP_TOOL_IDEMPOTENT`, whatever its contract
    file says.
13. **Rulings 1 and 2 hold for every contract file**, not only the two they name: every refusal is `is_error` true
    with a text starting `Refused: `, and every time in tool text and in the server instructions is local time.
14. **Slice sizes.** `HUB_SLICE_MAX_BYTES` is 8,388,608 (the header is changed) and the root's slice memory
    (`APP_SLICE_BYTES`) is 16,777,216. The model "40 slices of 256 KiB" in `platform.md` section 8 no longer holds.
15. **Tick fan-out.** One `CLUB_TICK` may produce at most 16 events over all reactors. `RESV_TICK_FAILS` and
    `SHIFTS_FREEZE_PER_TICK` are 2 (the headers are changed); the rest of the work waits for the next tick. A sync
    reactor of an adapter has `max_emit` at most 3.
16. **Text budget.** No tool writes more than 24,000 bytes. A tool that has more to show stops at a record
    boundary and ends with one line that says how many records were not shown and which argument fetches them
    (`get_request` gains `comments_from`; listing tools use `offset`). Tool descriptions state limits from the
    constants, not from numbers copied into prose.
17. **Adding the caller on first sight.** The root checks `people_email_ok` and that the list is not full before it
    submits the add. When the person cannot be added, `admit` refuses the call with a text that says why, and no
    command is submitted, so a bad email cannot grow the log on every call.
18. **The registry is append-only.** New modules, toolsets and adapters go at the end; nothing is reordered,
    because toolset and tool numbers are in the log.
19. **The hub checks an input's type row and class only**, not its version; `calendar.md` says otherwise.
20. **A known event** is an entry `cal_event` returns whose core is set (`core.brand != 0`). An entry that has only a
    name or a slug so far is not an event for reservations, shifts or money.
21. **A known series** is one for which `cal_series` returns an entry; an empty name does not make it unknown.
22. **Argument names are the same everywhere:** a date range is `from_date` and `to_date`; a wall-clock time is
    `start_time` / `end_time` as `HH:MM`; an offset in minutes is `start_offset_min` / `end_offset_min`. Where a
    tool takes a series it takes `series_id`, and every tool that prints a series prints its id next to the name.
23. **The HTTPS port has one more result.** `lib/io/httpsx` returns `HTTPSX_E_REQUEST` for a request it will not send
    (a bad host, method or header value). The root's port gains `APP_HTTPS_REFUSED` for it, reported to the sync
    module as `CLUB_NET_REFUSED`. `lib/io/httpsx/README.md` is the exact behaviour of the client; `platform.md`
    section 5.3 gives way to it where they differ.
24. **Access task names and vectors.** The tasks `access.md` calls T210-* are T234-rs256, T234-claims, T234-keywire,
    T234-keysync, T234-tokencheck and T234-app. The signature library's test vectors are generated locally with
    OpenSSL (an independent implementation) and committed as public keys, messages and signatures only, with the
    generating commands in the README; hand-built malformed encodings cover the refusals. The published vector
    sets `access.md` names are a later addition.
25. **Configuration keys have no dots.** The credentials file takes `NAME=VALUE` with upper-case names, so the keys
    are `ICASH_*`, `D1_*` and `ACCESS_*`.
26. **Sync bookkeeping is not stored.** What a sync module tracks only to run itself (a call started or ended, the
    queue of ids to fetch, pacing, counts copied for status) travels as signals: class `EV_EPHEMERAL`, ids from
    `CLUB_SIGNALS_AT`, folded by the sync module's own fold and never appended to the log. A sync module must work
    from a zeroed slice after a restart. A sync module stores a fact only for what cannot be rebuilt by asking the
    outside system again. The root ignores a signal it does not recognise.
27. **`club_net_done_t.retry_after_s`** (the former `reserved` field; the header is changed) carries the seconds of a
    `Retry-After` answer header, 0 when there was none; the root fills it.
28. **`CLUB_NET_NOT_CONFIGURED`** is added to `club_net_outcome_t` (the header is changed). An adapter whose
    configuration keys are missing makes no call and reports this outcome; `get_sync_status` says "not configured".
29. **`resv_record_ids`** is added to `resv.h` for the D1 adapter: `size_t resv_record_ids(const resv_slice_t *s,
    const uint8_t after[16], uint8_t out[][16], size_t cap);` writes, in ascending byte order of the id, up to `cap`
    ids of mirrored reservations (those that exist outside, not bookings still waiting to be written) that are
    greater than `after` (`after` NULL starts from the lowest) and returns how many it wrote. The implementer of
    `resv` implements and tests it; `d1.md` describes its use.
30. **`club_sync_status_t.skipped_records`** (two of the former reserved bytes; the header is changed) counts the
    outside records an adapter skipped as invalid since the last successful full pull; `get_sync_status` shows it
    when it is not zero.
31. **Bookings made here do not trigger the website's own notifications.** The D1 adapter inserts a booking with
    the delivery flags already set. This is the owner's to reverse.
32. **No fact may lead to a fact, also not in two steps.** A reactor that consumes a fact emits nothing that any
    reactor consumes. (The hub refuses a reactor that turns a fact straight into a fact; it does not yet catch a
    chain fact → command → fact, which would be folded twice on replay.)
33. **A tool module's context may hold working memory.** The gate limits a function's stack frame to 512 bytes
    and bans mutable statics, so buffers a tool needs during one call (facts returned by `club_submit`, sort keys,
    id lists) live in the tool module's own context struct, which the root carves from static memory by
    `ctx_bytes`. The implementer of a tool module may add such fields to its own `*_ctx_t` in the public header,
    and nothing else. The fields are scratch: nothing is kept between calls.
34. **A mirrored text always restarts at its first part.** In `resv`, a text-put command whose part number is 0
    discards any half-received text of that record and field and starts the comparison and the assembly afresh,
    whatever state an interrupted earlier pull left. A text can therefore never be assembled from parts of two
    different pulls. (`reservations.md` 6.3 step 4 prefers "continue"; this ruling overrides it.)
35. **Tool working memory in the root.** `APP_TOOLCTX_BYTES` is 1,048,576 (the header is changed): after ruling 33
    the reservation and shift tool contexts hold their per-call buffers and no longer fit 16 KB.
36. **Category writes: facts from the live tests.** `plan/wave2/categories.md` is implemented as written, with its
    recommended answers to its open questions. Live tests on scratch categories showed: an update that leaves out
    the comment or the order blanks them (so every update sends the current values back); the outside system
    accepts two categories with the same name (so the unique-name rule is enforced here, before a change is
    accepted); no category in use has a stand, comment, image or accounting code today, so the rule that such a
    category cannot be changed from here locks nothing now and stays as the safe default.
37. **Cash ledger decisions.** `plan/wave2/ledger.md` is implemented as written: a count books an explicit correction
    entry by default; an entry dated before an existing count needs the explicit flag; cash per till and a link from
    payouts to shifts are later work.
38. **A list is complete only when its own total says so.** For the item list and the category list of the
    point-of-sale adapter, the wire module reports the end of a list (which lets the mirror mark absent records as
    gone) only when `offset + rows >= TotalRecords` with a valid `TotalRecords` in the answer. A short page whose
    total says more rows exist is not the end: the next page starts at `offset + rows`. An answer without a valid
    total concludes nothing (the list is reported as not complete, count 0). A page with zero rows before the total
    is reached is a failed pull, not an end. This overrides "a page under 100 rows is the last page" in `icash.md`
    and `categories.md`.
39. **A voided entry is not a line for the count rules.** In the cash ledger, the rule that a count can only go
    at the end (no line on a later night), and the rule that an entry before an existing count needs the explicit
    flag, look at entries that are not voided. A voided entry stays visible in lists but never blocks a count and
    never counts toward a balance or a count's difference. (Found in production: one voided verification entry
    blocked counts for the six nights before it.)

# Event architecture: pure modules, scoped buses and an append-only catalog

*2026-11-29, revised 2026-12-02 (event size and header §4.7; message roles removed §4.3; storage, lake, blobs
and secrets §9) · status: target design, not yet implemented*

## Introduction

This architecture exists to make software that is efficient end to end and cheap to produce. It assumes that
AI agents write the code. The program is therefore cut into small, isolated, pure modules in C with static
memory, and every change has to pass deterministic gates
([c-rigor-gate](https://github.com/Mivr/c-rigor-gate)). Purity gives every module the same test and the same
proof, with no other module loaded. Isolation and size limits keep one agent task inside one module. The gates
give the same verdict on every run. This document describes the target design. It has not been implemented
or measured; its costs and open questions are listed below, and §15 maps it to the library that already
exists in this repository. The larger purpose is in the [README](../README.md).

## Short answer

A program is a tree: an **application** holds **systems**, a system holds **subsystems**, and a subsystem
holds **modules**.

- **Modules are pure.** A module owns no memory. It receives one event at a time with a read-only view of
  state, and it answers by emitting events. Events are the only way modules talk.
- **All state comes from the event log.** Every event is stored. **Selectors** fold events into readable state
  and cache the result. Nothing else holds state.
- **Event layouts live in append-only catalogs.** An entry never changes once added. A catalog is identified by
  a hash chain, so two machines can check in one comparison whether one catalog extends the other.
- **A system is the unit of ordering, ownership and placement.** It has one sequencer and one stream. It can run
  on any thread or any machine. Systems reach each other only through links, which behave like a network even
  inside one process.

What this buys:

- **One test shape for every module.** A module is a function from events to events, so it is tested by
  feeding events and comparing the output bytes. No other module needs to be loaded.
- **One proof shape for every module.** A single generated CBMC harness ("any event, any bytes") fits all of
  them.
- **Replay and time travel.** State at any past point is the selectors folded up to that point.
- **Movable systems.** A system is its log plus its selector snapshots, so it can be started on another
  machine.
- **Small contexts for agents.** Size limits at every level keep each task inside one module.

What it costs, and has not been measured yet:

- **More lines and tokens per feature.** Request and reply become events, and each state needs a selector.
  An earlier language benchmark already showed agents using about 25% more tokens in C than in Rust.
- **Control flow is not written in one place.** The flow of "user presses Pay" is spread across handlers.
  The catalog, the declared subscriptions and recorded traces have to make it visible.

## 1. Decisions at a glance

The status column says how firm each rule is:

- **Decided:** settled.
- **Proposed:** recommended; to be confirmed by the prototype.
- **Sketch:** direction only; details wait for a real case.
- **Open:** not settled. See §16.

| Topic | Rule | Status |
|---|---|---|
| Structure | Application → systems → subsystems → modules | Decided |
| Communication | Events only between modules: one entry point in, one emit call out | Decided |
| Libraries | Stateless, pure code is called directly, not through events. The list is short | Decided |
| Buses | One private bus per subsystem, one per system, one between systems | Decided |
| Instancing | A common module (for example a timer) is instantiated per subsystem | Decided |
| Module state | Modules hold none. State is selectors over the stored log | Decided |
| Storage | Every event is stored, with no exception: requests, reads, replies, effect requests and results. Nothing is deleted | Decided |
| Borders | System and subsystem borders are enforced from the first module. Only drivers are exempt from events-only | Decided |
| Reads | A read is a request event answered by an event. Both are stored | Decided |
| Raw event file | One append-only file per host holds every event of its systems. Restart and replay read it and nothing else | Decided |
| Secrets | No secret is ever in an event. Credentials are removed at the edge | Decided |
| Host | A core that orders and stores, plus drivers that do I/O. Everything else is a pure module, HTTP and MCP parsing included | Decided |
| Drivers | One shape: a request event in, I/O, a result event out. No parsing and no decisions | Decided |
| Endpoints | HTTP endpoints and MCP tools are declared by events. The endpoint table is state | Decided |
| Catalog source | A C struct plus one descriptor row per entry. A scanner hashes the layout, not the text | Proposed |
| Catalog | Per subsystem, internal and external entries, append-only, hash chain | Decided |
| Compatibility | None by negotiation. A new layout is a new entry; old entries stay readable | Decided |
| Ordering | A system has one sequencer and its own sequence numbers. Systems in one host share the raw event file. Parallelism inside a system is parked | Decided |
| Links | Best effort to connect. The host tells systems which peers are reachable | Decided |
| Ownership | The system instance that ran the code owns its stream. Others hold copies | Decided |
| Offline | A system can run with no link at all. The server catches up later | Decided |
| Trust | A client is not trusted to execute by default. Marking trusted systems is future work | Decided |
| Effects | Idempotent, event-based, proven in the gate by deterministic simulation | Decided |
| Overload | Each system defines its behaviour at capacity. The gate checks it | Decided |
| Personal data | Encrypted per person on the client. Erasure is dropping the key | Decided |
| Lake | A separate, lower-rigor process builds a Parquet lake from the raw event file. It is built now, not later | Decided |
| Files | No direct file access from modules. Blobs only | Decided |
| Event size | A fixed part and at most one variable tail per catalog entry. At most 64 KB per event; larger payloads are blobs | Decided |
| Event header | Length, kind, sequence number and cause. It may grow before the first catalog is locked | Decided |
| Event time | The host stamps each input with the wall clock; every event of that step carries the same stamp | Decided |
| Caller | The identity of who made a request is in that request's payload, not in the header | Decided |
| Workers | A module marked as a worker gets a larger instruction budget per event | Sketch |
| Blobs | Immutable, named by content hash. They come from outside, from a module as parts, or from state as a snapshot | Decided |
| Message roles | None. A message is an event; there are no roles and no storage classes | Decided |
| Unknown events | Inside one build, an emitted event with no subscriber fails the build | Proposed |
| Delivery on a link | Reliable and ordered once connected: sequence numbers, resend from the log | Proposed |
| Wire identity | Entry ID is the hash of its layout. Events carry a 16-bit catalog index | Proposed |
| Upcasters | A new version of a stored event ships with a pure converter from the old one | Proposed |
| Validation | Generated `validate()` runs on every event that crosses a trust boundary | Proposed |
| Module size | 2,000 lines stays the gate until the prototype is measured | Proposed |

## 2. Terms

| Term | Meaning |
|---|---|
| Application | The whole product. It can span several processes and machines |
| System | Up to 5 subsystems with one sequencer and one stream. The unit that is placed, moved and owned |
| Subsystem | Up to about 20 modules that talk a lot to each other and little to the outside |
| Module | Pure event-handling code, with no memory of its own |
| Library | Stateless code that modules call directly, such as a JSON parser |
| Host | The runtime in each process: a core (sequencer, raw event file, selector state, links) and the drivers (§12) |
| Driver | The only code allowed to do I/O, and the only code exempt from events-only. It turns a request event into I/O and pushes the result back as an event (§12.1) |
| View | A pure module that reads state and answer events and emits the rows of a reply (§12.2) |
| Endpoint table | The state, built from declaration events, that says which HTTP endpoints and MCP tools exist (§12.2) |
| Event | A header and a payload laid out by one catalog entry: a fixed struct, optionally followed by one variable tail (§4.7). Everything on a bus is an event |
| Selector | A pure fold from events to a state struct. The host caches its result |
| Catalog | The append-only list of event layouts of one subsystem or system |
| Stream | The ordered events of one system instance. Streams of one host are stored together in its raw event file |
| Raw event file | The append-only file a host syncs every event to before it answers. The only thing restart and replay read |
| Lake | Parquet files built from the raw event file by a separate process, for queries and analysis |
| Link | The connection between two hosts. It carries events between systems |
| Blob | A large immutable payload, named by the hash of its content, stored outside the event file and referenced from events |
| Worker | A module allowed a larger instruction budget per event |
| Gate | The deterministic checks every change must pass. It is a separate public repository, [c-rigor-gate](https://github.com/Mivr/c-rigor-gate) |

## 3. Structure

```
application
├── system A                  one sequencer, one stream, one owner
│   ├── subsystem A1          private bus
│   │   ├── module
│   │   ├── module
│   │   └── timer             an instance; the code is shared, the host-held state is not
│   ├── subsystem A2          private bus
│   │   └── ...
│   └── system bus            carries only the events subsystems mark external
├── system B
│   └── ...
└── application bus           links; the only path between systems
```

- **The borders are mandatory from the first module.** A module reaches another module only through events.
  A subsystem's internal events stay inside it, and systems meet only through links. The gate enforces this
  (§13); it is not left to review.
- **Only drivers are exempt from events-only** (§12), because they are the code that does I/O. Everything
  else is pure and speaks events.

### 3.1 Limits

| Scope | Limit | Value | Status |
|---|---|---|---|
| Module | code lines | 2,000 as the gate; 1,500 to 3,000 is the range to test | Proposed |
| Module | test lines | not counted in the module limit; about 3,000 allowed | Decided |
| Subsystem | modules | 10 to 20 at most | Decided |
| System | subsystems | 5 at most | Decided |
| Application | systems | no limit | Decided |
| Module | event kinds it subscribes to and emits | to set after the prototype | Open |
| Subsystem | event kinds marked external | to set after the prototype | Open |

- **Why the caps exist.** They force the logic to be cut into small pieces, and they keep one agent task
  inside one module.
- **What they add up to.** 2,000 lines × 20 modules × 5 subsystems is 200,000 lines per system at most.
- **Why width needs its own cap.** A size cap alone produces many shallow modules that chat constantly. The
  number of event kinds across a boundary is the interface width, so it is capped separately.
- **Function and file limits are unchanged** from the earlier design (§14). They are in the table below.
- **Chatter is measured.** Modules inside a subsystem are expected to talk a lot. If two subsystems exchange
  many event kinds, or their modules keep changing together, the boundary is in the wrong place.

The limits carried over from the earlier design:

| Scope | Limit | Value | Enforced by |
|---|---|---|---|
| Function | code lines | 50 (60 physical) | lizard / clang-tidy `LineThreshold` |
| Function | cognitive complexity | 15 | clang-tidy (`IgnoreMacros: true`) |
| Function | cyclomatic complexity | 10 | lizard `-C 10` |
| Function | nesting depth, parameters, locals | 3, 5, 10 | clang-tidy `readability-function-size` |
| Function | stack frame | 512 B; no VLAs or `alloca` | `-fstack-usage`, `-Wstack-usage=512`, `-Wvla` |
| Function | assertions | at least 2 per function on average | small script |
| File | code lines | 500 | `wc` / lizard |
| Module | recursion | none | call-graph check |
| Module | imports and exports | import allowlist; one exported symbol | `nm -D` (G1, §3.4) |
| Module | worst-case stack per entry point | declared budget | `-fcallgraph-info=su` + call-graph sum |

- **These are budgets, not tuned optimal values.** They keep each unit inside what an agent's context and a
  reviewer can hold. No study derives optimal values.
- **Not all of them were enforced in the earlier prototype.** Its gate script ran the symbol, include,
  recursion, stack-frame and file-size checks and clang-tidy's function checks. The cyclomatic complexity
  check, assertion density and the call-graph stack sum were still to add.

### 3.2 Instancing

- **A shared module is instantiated per subsystem.** Two subsystems that need a timer each get their own
  timer instance on their own bus.
- **The code exists once in the binary.** A module owns no memory (§4.2), so an instance owns none either.
- **What is per instance is the state the host holds for it:** its selector state and its queued events, in
  the scope the instance belongs to.
- **No instance ID is needed in events.** An event on a subsystem bus reaches the instance on that bus.
- **System-level services follow the same rule.** They are isolated inside the subsystem that uses them.

### 3.3 Libraries

A library is code with no state between calls and no I/O. Modules call it directly, and it works in the
memory the caller passes in.

- **Libraries are the only direct calls.** Everything with state or a lifetime is a module and uses events.
- **The list is kept short**, and each addition is reviewed. Candidates: JSON, formatting, hashing, codecs,
  blob reads.
- **The consuming design defines the interface.** An implementation is then found or written to fit it.
- **Parsers are not rewritten.** Well-tested third-party code is used for JSON and similar formats, once it
  passes the library gate (§11).

### 3.4 Binary shape and build modes

These rules are carried over from the earlier design (§14). The one change is the import allowlist, which
now also admits the libraries a module declares.

- **One binary for release, one `.so` per module in development.**
- **One exported symbol.** Modules are built with `-fvisibility=hidden`. The symbol gate (G1) checks that a
  module exports exactly one symbol, its entry point.
- **A short import allowlist.** G1 also checks that a module's imports are limited to the `memcpy` family
  (`memcpy`, `memset`, `memmove` and `memcmp`) plus the exported symbols of the libraries it declares as
  direct dependencies (§3.3). The emit function and the state view are not imports: the host hands them to
  the module through its entry-point parameters (§4.1). That single check forbids `malloc`, stdio, threads,
  and reaching into another module or into the host.
- **Memory is the host's.** The host owns an arena sized at startup. Nothing is allocated after start.
- **Header discipline.** An implementation change touches only `.c` files, so it rebuilds one module.
  Umbrella headers are banned: they turn every interface edit into a full rebuild.
- **Hot swap gets simpler**, because a module has no state to carry over.

The build modes:

| Mode | Build | Used for | Edit cost (2,000 modules) |
|---|---|---|---|
| dev | one `.so` per module, `dlopen`, hot swap | the agent inner loop, running app | 0.12 s, 1 step, no relink |
| check | static link, no LTO, sanitizers | tests, CI | 0.39 s |
| release | static link with LTO, one binary | shipping | 5.7 s / 80 CPU-s per edit, so never in the inner loop |

- **The edit costs were measured in a prototype of the earlier design** (Appendix).
- **LTO is for release builds only.** It makes every edit cost a whole-program link.
- **Build speed comes from header discipline, not from `.so` files.** Static linking without LTO is nearly
  as fast. The `.so` files are there for hot swap, for shipping one module on its own, and for making
  isolation checkable by G1.

## 4. The module contract

### 4.1 One way in, one way out

Every module implements one entry point and is given one way to emit. This sketch shows the shape; it is not
implemented yet.

```c
typedef struct ev_view ev_view; /* read-only: the selectors this module declared it reads; from the host */
typedef struct ev_out ev_out;   /* append-only: the events this handler emits; from the host */

typedef struct {
    uint32_t len;       /* payload bytes after this header: the entry's fixed size plus the tail in use */
    uint16_t kind;      /* index into the scope's catalog */
    uint16_t reserved;  /* zero */
    uint64_t seq;       /* position in the owning system's log */
    uint64_t cause;     /* seq of the event whose handler emitted this one; 0 for an input from a driver */
    int64_t time_us;    /* wall clock of the input that started the step, set by the host */
} ev_head;              /* 32 bytes; the payload follows, aligned to 8 */

/* The module's only entry point. Pure: it reads `view` and appends to `out`.
 * `payload` points into host memory and is valid until the handler returns. */
void handle_event(const ev_view *view, const ev_head *head, const void *payload, ev_out *out);

/* The module's only output, in two steps. `ev_reserve` returns `len` zeroed bytes inside `out` for an event
 * of `kind`, or NULL when the step's budget is used up; the handler fills them in place; `ev_commit` queues
 * the event. Neither is an imported symbol: both are inline functions of the contract header that call
 * through `out`, which the host passed to the entry point. */
void *ev_reserve(ev_out *out, uint16_t kind, uint32_t len);
void ev_commit(ev_out *out);
```

- **Events are not copied through the stack.** An event can be far larger than a stack frame (§4.7), so a
  handler reads the payload where the host holds it and builds its output where the host will keep it.

- **Nothing is imported from the host.** The host hands the state view and the emit function to the module
  through the entry point's parameters (`view` and `out`). The module's imports stay within the allowlist of
  §3.4: the `memcpy` family and the libraries it declares as direct dependencies.

- **The product owns the contract header.** It is part of the product's runtime library, not of the gate.
  It is a frozen interface: the gate fails a change to a declaration in it, as it does for a catalog (§6).

- **Agents write typed handlers.** A generated dispatcher checks the length and calls
  `on_item_added(view, const item_added *, out)`. Nobody writes the `switch` by hand.
- **Timers are events.** A module asks a timer instance to call it back, and the callback arrives as an
  event.
- **Time and randomness arrive as events too**, never from a call. That is what keeps replay exact.

### 4.2 Purity

- **No memory of its own.** A module has no writable globals and no private state block. This holds for
  every instance of it (§3.2): what is per instance is the state the host holds for that instance, its
  selector state and its queued events, in the scope the instance belongs to.
- **Reads go through the view.** The view exposes only the selectors the module declared it reads.
- **Outputs are applied after the handler returns** (proposed). The host appends them to the log as one unit,
  so a handler that fails an assertion leaves nothing behind.
- **A handler is never re-entered.** Events it emits are queued and delivered after it returns.
- **Declarations are checked.** Each module declares what it subscribes to, emits and reads. Undeclared use
  fails the gate.

### 4.3 No message roles

An earlier draft gave each catalog entry a role (command, reply or fact) and a storage class (durable or
transient). Both are dropped. A message is an event, and every event is stored (§9).

- **Requests, reads and answers are ordinary events.** "Rename this person" is an event, "list the people" is
  an event, and so is each answer. An answer is tied to its request by `cause` (§4.7).
- **A read is logged like a write.** Someone asked the system something; the question and the answer are
  part of what the system did, and a hidden bug may show only there.
- **An emitted event that nobody consumes fails the build** (proposed), unless the catalog marks it as
  recorded-only. Inside one build, a silently dropped event is a wiring bug.
- **A request that may go unanswered needs a timeout path** (§4.4).

### 4.4 Conversations and timeouts

- **A multi-step exchange is ordinary state.** The pending request is in a selector; the reply handler reads
  it and continues.
- **Every pending entry has a deadline** (proposed). The gate requires a timeout path, because a pending
  entry that never completes leaks capacity.

### 4.5 Capacity and overload

- **Memory is static, so every state has a cap.** The 501st open order in a table sized for 500 must be
  designed behaviour.
- **The system chooses the behaviour.** Rejecting the request is the usual answer; other policies are
  allowed.
- **It is required at build time and checked deterministically.** A generated test fills each state to its
  limit, sends every request, and requires a declared answer with no assertion failure (proposed).
- **The log disk is the final cap.** A device that runs out of space while offline must stop in a defined
  way.

### 4.6 Workers (sketch)

- **A worker is a module allowed more instructions per event.** It is otherwise an ordinary module, marked
  in its manifest.
- **Why.** One sequencer runs handlers in order, so a handler that parses several megabytes stalls the
  system. Heavy work goes to workers, away from the paths where latency matters.
- **Simulation checks both directions.** Ordinary modules must stay inside their instruction budget.
  Workers must actually need theirs.
- **Details are deferred** until a real case needs them.

### 4.7 Event size and the header

- **Each catalog entry declares its own size.** An entry has a fixed part, which is a plain struct, and may
  end in one variable tail with a declared maximum. The tail is for text and short lists.
- **An event is at most 64 KB**, header included. Anything larger is a blob, and the event carries its
  reference (§9.4).
- **The header carries the length in use.** A short note costs its own length in the log, not the longest
  note the entry allows.
- **One action is one event.** A request with a long text is a single event, so no handler ever sees half
  of it and there is no "text arrived out of order" state to design.
- **Memory stays static.** Queues, the output of a step and the log buffer are byte areas sized at startup.
  The events of one step are carved from an area that is reset once the step is written to the log.
  Nothing is freed piece by piece, so there is no heap.
- **Capacity is counted in bytes.** A handler's declared output budget, the bound on what one input can
  cause, and the fill-to-capacity test (§4.5) are all in bytes.
- **`cause` links every event to the one that produced it.** A driver matches a reply to its request with
  it, the sequence number of an effect request serves as its idempotency key (§10), and a recorded flow can
  be read as a chain.
- **Time is in the header.** The host stamps each input once; every event of that step carries the same
  stamp. The stamp is stored, so a replay sees the same time. Payloads then need no time field of their
  own.
- **The caller is in the payload.** Not every event needs to know who is acting, so the identity of the
  caller is data of the request that starts a chain. Later events reach it through `cause`. Whether the
  first event of every chain must carry a caller is open (§16).
- **Also kept out of the header on purpose:** a layout version (a new layout is a new entry, §6.1) and a
  checksum (it belongs to the log record, §9).
- **The header is fixed when the first catalog is locked.** Until then a field can still be added. After
  that the log depends on it.

## 5. State: the log and selectors

- **The log is the only stored truth.** Every event is appended to the stream of the system that produced it.
- **A selector is a pure fold.** It takes the previous state and one event and produces the next state:

  ```c
  void sel_fold(void *state, const ev_head *head, const void *payload);
  ```

- **State lives in one place per scope.** There is subsystem state and system state, both held by the host.
- **Why not "the last event of each kind".** That covers values that overwrite, such as a viewport size. It
  does not cover values that accumulate: the last `ItemAdded` is not the cart. A fold covers both.

Proposed details:

- **Recovery folds; it does not decide again.** On restart the host folds stored events through the
  selectors. Handlers do not run again, because their outputs are already in the log. A fixed pricing bug
  therefore does not rewrite last month's sales.
- **Handlers re-run only in tests.** A replay test feeds recorded inputs to one module and compares its
  outputs byte for byte.
- **Reads are consistent.** A handler sees every selector as of the event just before the one it handles.
- **The cache key is a hash** of the selector's code version and its input event kinds. Changing a selector
  forces a rebuild automatically.
- **A snapshot is the selector states at one log position.** Restart loads the newest snapshot and folds the
  tail.
- **Selectors that read other selectors form an acyclic graph.**

## 6. The catalog

### 6.1 Rules

- **Every subsystem defines its own catalog.** Each entry is internal or external. That is its only
  attribute besides its layout: there are no roles and no storage classes (§4.3).
- **Internal entries stay on the subsystem bus.** External entries may go up to the system bus, and nowhere
  else.
- **The system has a catalog of the same kind.** It refers to its subsystems' external entries by hash
  instead of copying them.
- **Catalogs are append-only.** Once a layout is added it never changes and is never removed.
- **A new version is a new entry.** There is no field-level compatibility and no negotiation.
- **Stored and transmitted events therefore stay readable** for as long as the catalog exists.
- **A catalog dies with its subsystem.** When a subsystem is rewritten, its data is migrated to the new
  catalog or given up. Churn is expected to be high, so catalogs are not expected to live long.

### 6.2 The hash chain

- **Entry ID.** The SHA-256 of the entry's canonical definition: name and field layout. Changing a
  struct produces a different ID, so "never changes" holds by construction.
- **Chain** (proposed formula). `h(0) = SHA-256(scope name)` and `h(n) = SHA-256(h(n-1) ‖ entry_id(n))`.
- **Catalog identity** is the pair (length, head hash).
- **Prefix check.** Side A sends its length and head. Side B, if it is at least as long, compares its own
  stored `h` at that length. Equal means A's catalog is a prefix of B's, and everything A can send B can
  read.
- **On the wire and in the log, an event carries a 16-bit catalog index** (proposed). The index is stable
  because the catalog only grows. A 32-byte hash per event would be too large.
- **The gate checks that a branch's chain extends the chain on `main`.** Two branches that both append to
  one catalog then fail at merge instead of producing two meanings for one index. This should be rare while
  subsystems stay small.

### 6.3 Layout and generated code

- **Layout rules:** little-endian, fixed-width integers, explicit padding, no pointers, no implicit padding
  (`-Wpadded` is an error, sizes are `_Static_assert`ed, as in the prototype of the earlier design).
- **The variable tail** (§4.7) is bytes after the fixed struct. The entry declares what they hold (text, or
  a list of one fixed record) and their maximum length. The fixed part says how the tail is divided when it
  holds more than one field.
- **The source is C** (proposed). An entry is a C struct for the fixed part plus one descriptor row for
  what a struct cannot say: the maximum tail length and the allowed value ranges. A scanner reads the
  struct and hashes the entry's name and each field's name, type, offset and size. Reformatting the code
  changes nothing; any real layout change gives a new hash.
- **A lock file is checked in:** index, name and hash per entry. The gate checks that it only grows (§6.2).
- **One source, generated outputs** (proposed): the C struct, the index constants, `validate()`, the typed
  dispatcher, the CBMC and fuzz harnesses, and the Parquet schema.
- **`validate()` checks values and lengths** (proposed). A fixed layout needs no parsing, but enum values and
  ranges still come from outside, and so does the header's length: it must be at least the entry's fixed size,
  at most its maximum, and agree with the tail lengths the fixed part states. It runs at every network and
  log-file boundary.
- **Upcasters** (proposed). A new version of a stored event ships with a pure `upcast_v1_to_v2`. Selectors
  then handle only the newest version.
- **Old entries can be marked read-only**, so new code can no longer emit them but can still read them.

SBE, the trading format this is modelled on, carries a block length and schema version in its message header
and allows fields to be appended. This design is stricter: a layout is never extended in place.

## 7. Buses, ordering and placement

- **Scopes are visibility rules.** A module sees its subsystem bus only. A system-level module sees the
  system bus. Only the system level reaches the application bus.
- **One physical queue per system** (proposed). The three bus levels are routing rules checked at build
  time, and every event in a system gets one global sequence number. The log is then a single ordered
  stream.
- **The system is the ordering unit.** Handlers run in log order on one sequencer. The result does not
  depend on timing or placement, so no proof about event ordering is needed.
- **Systems in one host share its raw event file** (§9). Each system keeps its own sequence numbers; a
  record in the file names the system it belongs to.
- **An event that crosses systems is delivered in a later step**, never inside the step that emitted it,
  even when both systems run in one process. Behaviour is then the same wherever the systems are placed.
- **The runtime chooses placement.** It decides which thread or machine hosts each system, from the hardware
  it finds.
- **Per-module threads are not planned.** Measured in a prototype of the earlier design (Appendix), a whole
  event (publish, two deliveries, one call) took 12 to 18 ns. A hop between threads costs more than that:
  the figure cited for the LMAX Disruptor is 52 ns per hop.
- **Parallelism inside a system is parked.** Declared reads and emits would let a host run non-overlapping
  handlers in parallel and commit in sequence order. That needs proofs and is not needed yet.

## 8. Links between machines

A link connects two hosts: a client and a server, or two servers. The design does not distinguish them.

- **The link is a host service.** When it connects, the two hosts exchange what they carry: for each system
  instance, its type, its instance ID, and its catalog identity.
- **The host tells its systems which peers they can reach**, as events (for example `PeerAvailable` and
  `PeerLost`). Pure modules decide what to do when a peer is absent.
- **Connecting is best effort.** Systems whose catalogs do not match simply do not connect.
- **The link knows what it may send.** It sends a peer only the entries inside their common catalog prefix.
- **Transport:** WebSockets.

Proposed details:

- **Reliable once connected.** Each stream has sequence numbers; the receiver acknowledges; the sender
  resends from its log; duplicates are dropped by (stream, sequence number). The log is the resend buffer.
- **The system-to-system path always behaves like a network**, even inside one process: asynchronous, with a
  timeout path on every request. Moving a system then changes latency and nothing else.
- **Required and optional events.** A link declares which events a system needs from its peer. A missing
  required event refuses that pairing.
- **Remote bytes are untrusted.** Every received event passes `validate()`, and a peer may emit only the
  kinds it is authorised for.

### 8.1 Ownership and offline work

- **A stream belongs to one system instance:** the one whose code produced the events. Three terminals are
  three streams.
- **A system can run with no link.** A POS terminal computes the bill total, drives its local devices and
  completes the sale on its own.
- **The server catches up when the link returns** and stores the stream, possibly only as a copy.
- **Order exists inside a stream, not across streams.** Events in other streams are referenced as
  (stream, sequence number).

Proposed details:

- **A device trims its log only past what the server acknowledged.**
- **The server can store what it cannot read.** If a terminal runs a newer build, the server keeps the raw
  bytes with their catalog identity and interprets them later.
- **Shared decisions are declared** (open). A one-time voucher or a shared stock count cannot be decided by
  an offline terminal, because two terminals can both say yes. See §16.

### 8.2 Trust

- **A client is not trusted to execute.** A system on an untrusted client can propose requests; the server
  decides.
- **Marking which systems may run on a client** is future work. Some deployments have trusted clients, and
  there almost everything can run locally.

## 9. Storage and archiving

| Tier | Holds | Format | Rigor |
|---|---|---|---|
| Memory | Selector state and the events of the step in progress | Static memory | Full |
| Raw event file | Every event of every system in the host, in the order written | One append-only file | Full |
| Lake | The same events, a few minutes behind | Parquet, per system, kind and day | Lower; separate process |
| Blob store | Payloads above the event cap | Immutable files named by content hash | Full |

- **Every event is stored, with no exception:** requests, reads, replies, effect requests and their
  results. Nothing is deleted. Safety, and the ability to repeat everything the system did and to test with
  it, come before disk use.
- **The raw event file is what the system trusts.** The events of a step are synced to it before any reply
  leaves and before any driver acts. Restart and replay tests read this file and nothing else.
- **It is one plain file.** A record holds the system it belongs to, the event, and a checksum. Systems that
  share a host share the file. Nothing more is built until size calls for it; splitting by day, compression
  and sealed segments come then.
- **No secret is written to it** (§9.6).
- **Replay over years of data is postponed.** There is no such data yet.

### 9.1 The lake

- **A separate, lower-rigor process reads the raw event file and writes Parquet.** It is never on the live
  path. The system behaves the same whether the lake writer is running or not.
- **Parquet cannot be the write path.** A Parquet file is written in large column groups and is readable
  only once it is closed, so it cannot take one event and be synced before a reply goes out. The lake is
  therefore always a little behind, and recovery never depends on a Parquet reader.
- **It is built now.** The first form needs no catalog: one row per event with system, kind, sequence
  number, cause, time and the payload bytes. Typed columns per kind follow once the catalog scan exists
  (§6.3).
- **Proposed layout:** one file per system, event kind and day. Parquet wants one schema per file.
- **A conversion bug cannot lose data**, because the raw event file stays the record of truth.
- **Which Parquet writer the process uses is open** (§16).

### 9.2 Size

Arithmetic, not a measurement: 64-byte events at 1,000 events per second are 5.5 GB per day and 2.0 TB per
year before compression. That is acceptable.

A rough, unmeasured estimate for replaying one such year is about 45 minutes if done sequentially:

- **Decompression:** 2.0 TB at about 1 GB/s is about 34 minutes.
- **Folding:** 31.5 billion events at about 20 ns each is about 10 minutes.

### 9.3 Decide before the first real data (proposed)

- **The file header and the record format.** Catalog identity per system, and for each record its system,
  length and checksum. Once the file is split, each part also carries its first and last sequence number
  and a count per event kind, so a reader can skip parts it does not need.
- **Per-person encryption** (§9.5). It cannot be added later to an immutable log.

### 9.4 Blobs

- **A payload above the 64 KB event cap (§4.7) is a blob.** A blob is immutable, and its name is the hash of
  its content. Events carry that hash and the length.
- **A blob comes into being in one of three ways:**

  | Source | How | Example |
  |---|---|---|
  | From outside | A driver receives the bytes and stores them | The answer body of an outside service; an uploaded document |
  | From a module | The module emits a run of part events, each within the event cap, then a closing event | A long report or export |
  | From state | The host writes a selector's state as it is at one log position | A snapshot; a large structure derived from the events |

- **The store answers with an event** that carries the hash and the length. That event is in the raw event
  file like any other, so the log always says which blobs exist.
- **A blob made from state or from part events can be rebuilt.** Its content is a pure function of the log
  up to one position, so replay can recreate it and check the hash. Such blobs are a cache. Only blobs from
  outside need a backup of their own.
- **Modules read a blob by hash through a library call** that gives a read-only window on it. The content
  can never change, so the module stays pure. Modules never open files.
- **A missing blob is a defined answer**, not an error. Syncing between machines is fetching the hashes a
  machine lacks.
- **Open:** how a module walks a blob much larger than its budget for one step (§4.6, §16), and how long
  blobs are kept.

### 9.5 Personal data

- **Personal data is encrypted per person on the client.** Erasing a person is destroying their key. This is
  the only approach that keeps the log append-only.
- **Proposed: the key store is a mutable store outside the event model.** The store of secrets (§9.6) is
  the only other one.
- **Proposed: selector snapshots are rebuilt when a key is dropped**, because they hold decrypted data.

### 9.6 Secrets

- **No secret is ever in an event**, so none reaches the raw event file, the lake or a blob. This covers
  passwords, keys, tokens and the sign-in credential of a caller.
- **Incoming requests lose their credential at the edge.** The request is stored without it.
- **Proposed: the access check runs at the edge, before the request is stored.** Its result (who the caller
  is, or that the check failed) is stored as an event, like the result of any driver. Replay trusts that
  result and does not check the credential again.
- **Proposed: outgoing requests name a credential, they do not carry it.** The driver that sends the request
  adds the credential at that moment, from a store that is outside the event model.

## 10. Effects

An effect is anything that touches the world outside the system: a payment, a printed receipt, an HTTP call.

- **Effects are event-based.** A module emits a request; a driver performs it; the result comes back as an
  event. On replay the driver does not run, and the stored result is used.
- **Effects are idempotent.** A crash between performing an effect and logging its result must not perform
  it twice.
- **Each effect's failure handling is designed case by case.**
- **The gate proves it.** A deterministic simulation crashes the system at every step boundary, duplicates
  and drops messages, and checks that a counting fake device saw each request at most once. This moves the
  check into development instead of production.

Proposed details:

- **The request is in the raw event file before the driver acts** (§9). Its sequence number is its
  idempotency key (§4.7).
- **Each effect type declares what the device supports:** it deduplicates by key, it can be asked what
  happened, or neither.
- **"Neither" requires an unknown-outcome handler.** A printer that printed but did not acknowledge cannot be
  told apart from one that did not print. The simulation proves our side never double-sends; it cannot prove
  a real device behaves like the fake.

## 11. The library gate (proposed)

Third-party and shared libraries are exempt from the size and style limits, and held to these instead:

| Check | How |
|---|---|
| Stateless | The object file has no writable data sections |
| No hidden dependencies | Imports are limited to the `memcpy` family, the fixed part of the module allowlist (G1, §3.4) |
| Robust on bad input | Fuzzed with sanitizers on every input boundary |
| Pinned | The vendored version is recorded by hash |

- **Libraries that call `malloc` directly do not pass.** The choice narrows to ones that work in memory the
  caller provides.
- **JSON:** `jsmn` works this way. `yyjson` is believed to, through its pool allocator; verify before
  adopting.
- **YAML is harder** and is open (§16).

## 12. The host

The host is everything that is not a pure module. It has two parts: a core that orders and stores events,
and drivers that do I/O. Everything else, including the parsing of HTTP and MCP, is a pure module.

```mermaid
flowchart LR
    subgraph D["Drivers: impure, generic, tiny"]
        d1[Socket]
        d2[HTTPS client]
        d3[Clock]
        d4[Blob files]
        d5[Secrets]
    end
    subgraph C["Host core: order and storage"]
        c1[Sequencer]
        c2[Raw event file]
        c3[Selector state]
    end
    subgraph M["Pure modules: events in, events out"]
        m1[HTTP]
        m2[MCP]
        m3[Access check]
        m4[Outgoing calls]
        m5[The system's own subsystems]
    end
    D <-- events --> C
    C <-- events --> M
```

- **All impurity is concentrated here**, so it carries the most risk.
- **The core** is the sequencer, the raw event file (§9), selector state and snapshots, and the links.
- **It needs the strictest gates and a size cap of its own** (proposed), for the core and for each driver.
- **It is the first code to write.** The stream of a system, which records who produced each event, is the
  base everything else stands on.

### 12.1 Drivers

- **Every driver has one shape.** It takes a request event, does the I/O, and pushes the result back as an
  event. An incoming connection is the same thing in the other direction: bytes arrive, an event is pushed.
- **A driver parses nothing and decides nothing.** Framing a byte stream into whole requests is the most it
  does. Protocols, retries, deadlines and what is in flight are pure modules.
- **A driver is generic.** It is library code, written once, with no knowledge of the system it serves.
- **On replay drivers do not run.** The stored result events are used (§10).
- **The drivers:**

  | Driver | Request event in | Result event out |
  |---|---|---|
  | Socket | bytes to send on a connection | bytes received on a connection, without the caller's credential (§9.6) |
  | HTTPS client | a request to an outside service, naming a credential | the answer, as an event or as a blob when it is above the event cap |
  | Clock | wake me at a time | the time has come |
  | Blob files | store these bytes; give me a window on this hash | stored, with hash and length; present or missing |
  | Secrets | none: other drivers ask it for a credential by name | none: a credential never becomes an event |

- **The generic pure modules that sit next to them** are written once as well: HTTP and MCP (§12.2), the
  access check (§9.6), and outgoing calls, which holds the queue, the deadlines and the retries of requests
  to outside services as ordinary state.

### 12.2 Serving HTTP and MCP

HTTP endpoints and MCP tools are set up with events. A subsystem announces what it offers; the HTTP and MCP
modules read that as state and serve it. No tool or endpoint is written as code inside the host.

```mermaid
flowchart TD
    S["Socket driver<br/>bytes in, bytes out"]
    H["HTTP module<br/>pure: parses and frames"]
    M["MCP module<br/>pure: finds the tool, builds the event"]
    P["Subsystem module<br/>decides, emits events"]
    V["Subsystem view<br/>builds the reply rows"]
    E[("Endpoint table<br/>state from events")]
    S -- http.request --> H
    H -- mcp.request --> M
    M -- people.rename --> P
    P -- people.named --> V
    V -- reply.ready --> M
    M -- mcp.answer --> H
    H -- http.response --> S
    P -. "endpoint.declared, at start" .-> E
    E -.-> M
```

- **Endpoints are declared by events.** A subsystem emits one event per tool or endpoint: its name, its
  description, the request event it maps to and the answer events it may produce. The endpoint table is a
  selector over those events, like any other state.
- **The table is read at start and whenever it changes.** The list of tools a client sees is that table.
- **A declaration is data.** In the module it is a constant row. A generic handler emits it at start when
  the table does not already hold the same row, so the event file does not grow on every start. The gate
  reads the same rows to check that each one names an existing request event.
- **The raw request is an event.** The event cap (§4.7) is large enough for it, so parsing HTTP and MCP is
  done by pure modules and is replayed like everything else.
- **One call is one request event.** The MCP module passes the call on as an envelope whose tail is the
  arguments as the client sent them.
- **Arguments are checked by the subsystem.** A pure module of the subsystem reads the arguments with a
  shared library of typed readers and emits the typed request, or the answer that says what was wrong.
  Measured on the first application (`plan/wave5/arguments.md`): a plain table of fields can express the
  checks of 4 of its 99 tool actions; the other 95 have rules across fields, lookups in state, or texts that
  contain the value. A generic checker in the host cannot give their answers, so the checks stay with the
  subsystem that owns the meaning.
- **The reply is built by a view.** A view is a pure module of the subsystem: it reads state and the answer
  events and emits reply rows. A generic renderer turns rows into text or JSON.
- **What a subsystem writes per tool** is therefore a declaration row, its argument checks and, when the
  reply is more than the answer event itself, a view. What it no longer writes is dispatch, submitting,
  registration and its own copies of parsing helpers.
- **Proposed: a reply above the event cap is paged or becomes a blob** (§9.4).
- **Not built and not measured.** The first experiment is to move one small subsystem onto this and compare
  lines of code before and after (§16).

## 13. What the gate gains

These checks are new with this design. None is built yet. What the gate can already enforce, what has to
be built and in which order is in [plan/gate-events.md](../plan/gate-events.md).

| Check | Catches |
|---|---|
| Catalog chain extends `main` | An edited or reordered catalog entry; forked catalogs |
| Borders: a module reaches another only through events; internal events stay in their subsystem; systems meet only through links | Coupling across modules, subsystems and systems |
| Only drivers do I/O or hold state of their own | Impure code outside the host |
| Every emitted event has a subscriber | Silently dropped events |
| No secret in an event | Credentials in the raw event file, the lake or a blob |
| Declared subscribes, emits and reads match the code | Hidden coupling |
| Generated CBMC harness: any event, any bytes | Undefined behaviour and assertion failures in handlers |
| Struct round trip and `validate()` tests per entry | Layout drift; unchecked values from outside |
| Fill-to-capacity test per request | Undefined behaviour under overload |
| Effect simulation with crashes, duplicates and drops | Double execution of an effect |
| Timeout required on every pending entry | Capacity leaks |
| Instruction budget per handler | Slow handlers on latency paths; workers that need not be workers |
| Library gate (§11) | Stateful or allocating libraries |
| Offline-capable systems need no required remote event | Systems that silently depend on the server |

The gates of the earlier design stay: symbols, includes, stack, recursion, size and complexity (§3.1, §3.4).
The symbol gate's import allowlist is widened to the libraries a module declares (§3.4).

## 14. Earlier design

An earlier design was prototyped in about 980 lines of C (measurements in the Appendix): three modules
(`tax`, `cart` and `sink`) and a host, with direct calls between modules through injected interface tables,
a private state block per module, and one bus for notifications. This design keeps that prototype's binary
shape, memory rules, build modes, header discipline and function and file limits (§3.1, §3.4), and replaces
the rest: modules talk only through events, hold no state, sit in a fixed hierarchy with scoped buses, and
describe their events in append-only catalogs instead of versioned interface tables. It also adds what the
earlier design did not have: a stored event log with selectors, a raw event file and a lake, and systems placed by
the runtime and linked across machines.

## 15. Where the code is today

The library under `lib/` implements an earlier form of this design: an event-reactor runtime for one device,
with one wiring, one input queue and one in-memory log per runtime. It is not the interface-table prototype
of §14. The target design extends it with stored logs, catalogs, scopes and links. The tables connect this
paper's terms to the code; every name, size and constant is taken from the public headers.

### 15.1 Term map

| Target term | In the code today | File |
|---|---|---|
| Module handler (`handle_event`) | Reactor function `rx_react_fn(slices, e, out)`, described by an `rx_reactor_desc_t` | `lib/rt/rxwire/rxwire.h` |
| Declared subscribes, reads, emits | The `in`, `reads` and `emits` lists of the reactor description, with `max_emit` and `rank` | `lib/rt/rxwire/rxwire.h` |
| Emit calls (`ev_reserve`, `ev_commit`) | `rx_emit(out, e)` into an `rx_emit_t` buffer; at most `RX_MAX_EMIT` = 8 events per reactor call | `lib/rt/rx/rx.h` |
| State view (`ev_view`) | The `slices` array given to the reactor: one const pointer per declared read, at most `RX_MAX_READS` = 16 | `lib/rt/rx/rx.h` |
| Selector (the fold) | Fold function `rx_fold_fn(slice, e)`, described by an `rx_fold_desc_t`; one fold per slice | `lib/rt/rxwire/rxwire.h` |
| Selector state | Slice: caller memory `rx_slice_t {mem, size}`, at most `RX_MAX_SLICES` = 64, each with a version (`rx_version`) | `lib/rt/rx/rx.h` |
| Cached selector result | Memoized selector `sel_t`: dirty when an input version stamp changed, at most `SEL_MAX_IN` = 8 inputs; the caller stores the value | `lib/rt/sel/sel.h` |
| Event | `ev_t`, a fixed 96-byte record: a 24-byte header `ev_hdr_t` (`type`, `ver`, `flags`, `corr`, `seq`, `mono_ms`) and a 72-byte payload area (`EV_PAYLOAD_BYTES`) | `lib/rt/ev/ev.h` |
| Catalog and catalog index | The event type table inside the wiring: `ev_type_t` rows (`id`, `ver`, `cls`, `rank`, `payload`, `name`), at most `RXW_MAX_TYPES` = 128. The 16-bit `id` is the event's `type`; id 0 is reserved | `lib/rt/ev/ev.h`, `lib/rt/rxwire/rxwire.h` |
| Storage class (not in the target: every event is stored) | Event class `ev_class_t`: `EV_DURABLE`, `EV_SESSION` or `EV_EPHEMERAL` | `lib/rt/ev/ev.h` |
| Role (not in the target) | None as a field. The wiring derives INTERNAL (some reactor emits the type) or EXTERNAL (an input) | `lib/rt/rxwire/rxwire.h` |
| Log, stream | `elog_t`: an in-memory ring of `ev_t` that assigns sequence numbers; capacity a power of two up to `ELOG_MAX_CAP` = 2^20 | `lib/rt/elog/elog.h` |
| Sequencer | `rx_step`: one instant is one input event plus the cascade it causes, first in, first out | `lib/rt/rx/rx.h` |
| Effect request | Effect: an emitted event that is durable or has no reactor; `rx_step` returns copies in `rx_effects_t`, at most `RX_EFFECTS_CAP` = 16 per instant | `lib/rt/rx/rx.h` |
| Scope, bus | None yet. One `rx_t` has one wiring, one input queue with two lanes and one cascade queue | `lib/rt/rx/rx.h` |
| Host | The reactor runtime `rx_t` plus a composition root that owns all storage. The first system's is `systems/club/root/app` (§15.3) | `lib/rt/rx/rx.h` |
| Driver | Adapter: a port table (clock, wall clock, stream, keyed files, random, lock, threads). `lib/io/` has production adapters for the clocks, keyed files and threads; `lib/sim/` has simulations for those and for stream and random | `lib/base/ports/ports.h` |
| Link | None yet. `mbox_t` carries events between threads of one process, in up to `MBOX_MAX_LANES` = 8 lanes | `lib/rt/mbox/mbox.h` |
| Recorded trace | `trace_t`: one JSON line per event, effect or view, with a rolling FNV-1a hash | `lib/sim/trace/trace.h` |

### 15.2 Exists, partial, missing

| Part of the target design | Today | Basis |
|---|---|---|
| Pure handlers with declared reads and emits | Exists | A reactor gets its declared slices (const), the event and an emit buffer. An emit of an undeclared type is discarded and flagged (`RX_F_BAD_EMIT`) |
| Validated static wiring | Exists | `rxwire_validate`: nine checks in a fixed order, with a report of the first error. `rx_init` refuses an invalid wiring |
| Cascade termination rule | Exists | A consumer's `rank` must be above the emitter's (`RXW_RANK_CYCLE`), and the longest chain is at most `RX_QUEUE_CAP` = 32 events. This paper does not state such a rule yet |
| In-memory log | Exists | `elog_t`. A full log overwrites its oldest record and counts the drop per class |
| Raw event file and replay | Partial | `dlog_t` (`lib/rt/dlog/dlog.h`) appends fixed 104-byte records, an event and an 8-byte trailer, and visits them on open. The first system writes only events of the durable class to it, so requests, reads and replies are not stored |
| Selectors with memoization | Exists | Folds, slice versions and `sel_t`. The cache key by code hash (§5) is missing |
| Snapshots | Partial | Slices are flat caller memory, and the caller sets their initial content. Nothing saves or loads them |
| Catalogs with a hash chain | Missing | A type row has an id and a version, no hash. Nothing keeps the table append-only |
| Scopes and scoped buses | Missing | One wiring and one queue per runtime |
| Links between hosts | Missing | A byte-stream port, its simulation (`simnet`) and a loopback-only listener (`posix_listen`) exist. There is no link protocol |
| Lake | Missing | Nothing reads the raw event file to write Parquet |
| Effect requests with idempotency | Partial | `rx_step` returns effects in emission order. The header has a 32-bit `corr` field; no idempotency key is defined |
| Capacity behaviour | Partial | Every queue is bounded and overflow is reported, never silent: `rx_push` returns false, `rx_step` sets `RX_F_*` flags, `mbox_post` returns `MBOX_FULL`. The fill-to-capacity test (§4.5) is missing |
| Simulation of clock, filesystem, network | Exists | `simclock`, `simfs` (crash points and scripted faults) and `simnet` (nine fault kinds), with `simrng` and `simhost` for seeded, repeatable scheduling |
| Workers | Missing | The wiring has no worker mark and no instruction budget. Threads exist through the `ports_osal_t` seam and `mbox_t` |
| Blobs | Missing | No blob handle type and no blob store. `ports_kfs_t` (keyed files in one directory) is the nearest piece |
| Variable-size events | Missing | Every queue, the emit buffer and the log hold fixed 96-byte records. In the first system, 8 event modules send a long text as several events through `lib/ds/textparts` |

Three points where the code differs from this paper, not only falls short of it:

- **Event size and header.** The code's event is always 96 bytes: a 24-byte header that carries `ver`,
  `flags`, `corr` and `mono_ms` and no length, and a 72-byte payload area. The target (§4.7) is a 32-byte
  header with a length and a cause, and a payload of any declared size up to 64 KB. Modules copy `corr` and
  `mono_ms` from the input to each output by hand today; `cause` and the host's time stamp replace that.
- **Three classes, and one is not stored.** An `EV_EPHEMERAL` event is never logged, and in the first system
  121 of the 240 event types are of that class: every request and every signal to the outside. This paper
  stores every event and has no classes (§4.3, §9).
- **Borders.** The first system is one flat scope: every module can read every other module's state, and
  there is no subsystem or system border in the wiring. This paper makes the borders mandatory (§3).
- **What a handler reads.** A reactor runs after the folds of the event it handles and sees their result.
  §5 proposes that a handler sees state as of the event before.

### 15.3 The first application as four systems

The first system has 17 subsystems in one scope, against the cap of 5 (§3.1). The target groups them into
four systems that meet only through links (§8). Measured on 2026-12-02.

```mermaid
flowchart TB
    subgraph VEN["Venue: who, when and where"]
        calendar
        people
        reservations
        staff
        feedback
    end
    subgraph MON["Money: earned, paid and owed"]
        money
        bank
        invoices
        books
        pos
    end
    L{{"Links: events only, never in the same step"}}
    subgraph OUT["Outside: connectors to other services"]
        icash
        d1
        viva
    end
    subgraph FRO["Front: what users and clients reach"]
        http
        mcp
        access
        notify
    end
    VEN <--> L
    MON <--> L
    OUT <--> L
    FRO <--> L
```

- **How well the grouping fits today's code.** Counted on function calls between modules
  (`plan/wave5/inventory.md`, section 6): 80 pairs of modules call each other inside one of the four
  systems and 28 pairs across a border; that is 941 call sites inside and 69 across.
- **The 69 call sites that cross:** 33 are connectors in Outside calling into Venue, Money and Front, which
  is their purpose; 19 are Money reading Venue and Front; 11 are Venue reading Money and Front; 6 are Front
  reading Venue. Each becomes an external event or local state in the reading system.
- **Counted on build dependencies** the picture is coarser: 237 edges, 96 inside one system, 75 across and
  66 to the shared base, which goes away with the old runtime.
- **A read across a border becomes local state.** Where a module in one system reads another system's state
  today (the month-end checks read shifts and the calendar; labour contracts read sales), the reading
  system keeps its own small state, folded from the other system's external events.
- **Tool modules are 43.5% of the first system's code lines** (15 modules serving 99 actions in 15 families). They are hand-written argument parsing,
  submitting and text building, one module per group of tools.
- **The composition root is one structure of about 90 fields.** It holds the HTTP server, the access check,
  credentials, the queue of outgoing calls, the import and the tick. §12 splits it into the core, the
  drivers and four generic pure modules.

## 16. Open questions and not yet measured

**Not measured.** None of this has run. The first experiment is to move one small subsystem of the first
system (`people`: one module and its tool module) onto the catalog scan and the HTTP and MCP modules
(§12.2), then compare against the version that exists today:

- lines of code and agent tokens for the same behaviour;
- nanoseconds per event;
- whether the generated harness and replay test work as described.

**Open questions:**

1. **Module size.** 2,000 or up to 3,000 lines. Events-only is expected to need more lines for the same
   logic, so the number waits for the measurement.
2. **Interface width caps.** How many event kinds a module may subscribe to and emit, and how many a
   subsystem may mark external.
3. **Shared decisions.** How a subsystem declares that a decision needs an owner beyond one device, and
   what an offline device does then: refuse, or accept provisionally and compensate.
4. **The same system in two places.** One owning instance per stream is the rule. Merging two diverged
   streams is not designed.
5. **Catalog source format.** Proposed: a C struct plus a descriptor row, scanned and hashed (§6.3). Still
   open: exactly what the generator emits, and how the tail's contents are described.
6. **The caller of a chain.** Event size, the header and the time stamp are settled (§4.7). Still open:
   whether the first event of every chain must name who started it, and how that is required and checked.
7. **Where selectors live.** Inside the module that mainly uses them, or as separate units of a subsystem.
8. **Whether an expensive selector may lag** behind the log instead of updating before the next handler.
9. **The host's size caps.** The parts are settled (§12): a core, drivers of one shape, and pure modules for
   everything else. Still open: the size cap of the core and of each driver.
10. **Handler instruction budgets.** How instructions are counted, and the two thresholds for workers.
11. **Blob storage details.** The model is settled (§9.4). Still open: how a module walks a blob much larger
    than its budget for one step, how long blobs are kept, and syncing.
12. **YAML.** No candidate library that works in caller-provided memory has been identified.
13. **Replay over years of data.** Postponed until such data exists.
14. **Parallelism inside a system.** Parked.
15. **Trusted clients.** How a system is marked as allowed to run on a client.
16. **Flow visibility for agents.** What is generated from the catalog and traces so that an agent can read
    one flow end to end.
17. **Nested subsystems.** An earlier description allowed subsystems inside larger subsystems. This document
    fixes the levels below the application at three: system, subsystem and module. Whether nesting is needed
    is open.
18. **TLS for links.** TLS stays in Rust behind the binary contracts until replacing it pays off. How the
    link uses it is not designed.
19. **The lake writer.** Which Parquet library the separate process uses, and how far behind the raw event
    file it may fall.
20. **The access check at the edge.** Where exactly a caller's credential is checked and dropped, so that
    the check is still pure, tested code and the credential never becomes an event (§9.6).

## Precedents

Cited from memory; none was re-read for this document.

- **LMAX:** a single-threaded business logic processor fed by an ordered event log, with replay for
  recovery.
- **Simple Binary Encoding (SBE):** fixed-layout binary messages read by mapping bytes to a struct.
- **Redux and Elm:** pure update functions over a single store, with selectors for derived state.
- **TigerBeetle and FoundationDB:** deterministic simulation with injected faults.
- **Git:** content-addressed objects and hash chains, the model for catalog and blob identity.

## Appendix: measurements from the prototype of the earlier design

Measured in a prototype of the earlier design (§14). These figures describe that prototype, with its
interface tables and single bus. Nothing in this design has been measured yet (§16).

| Question | Result |
|---|---|
| Edit one module's `.c` (2,000 modules, about 570k lines) | 0.12 s with a `.so` per module; 0.39 s static (relinks one binary); **5.7 s / 80 CPU-s with thin LTO** |
| Edit the interface of a module 11 others use | 0.15 s, 12 rebuilds. With one umbrella header: **18.7 s, 2,001 rebuilds, 389 CPU-s** |
| Cost of the module boundary | Call through an interface table 1.2–1.7 ns vs 0.34 ns inlined. Bus publish plus two deliveries plus one call: 12–18 ns per event |
| Hot-swap a module in a running process | Works. State lives in host memory, so the run's result digest is unchanged |
| Test one module against a recorded trace | 100k messages in 10 ms. Catches a one-cent rounding change in `tax` at the second output |
| Gate violations (heap, stdio, reaching into another module, recursion, 4 KiB stack frame, complexity 27) | All caught by the gate script (symbol allowlist, includes, stack, size, clang-tidy) |
| 2,000 `.so` files vs one binary | 105 ms to `dlopen` all of them (35 MB) vs 1.3 ms to start one 9.5 MB static binary |

- **The 2,000 modules were generated**, not written for a product. Their dependency graph is shallow and has
  no cycles by construction, so real systems will look worse.
- **Edit costs are the best of 3 runs.** Per-event and per-call times are the best of 5, pinned to one core.
  The machine was under other load, so treat them as ±20%.

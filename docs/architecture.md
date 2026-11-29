# Event architecture: pure modules, scoped buses and an append-only catalog

*2026-11-29 · status: target design, not yet implemented*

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
- **A system is the unit of ordering, ownership and placement.** It has one sequencer and one log. It can run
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
| Storage | Every event is stored. Old events are archived, never deleted | Decided |
| Catalog | Per subsystem, internal and external entries, append-only, hash chain | Decided |
| Compatibility | None by negotiation. A new layout is a new entry; old entries stay readable | Decided |
| Ordering | A system has one sequencer and one log. Parallelism inside a system is parked | Decided |
| Links | Best effort to connect. The host tells systems which peers are reachable | Decided |
| Ownership | The system instance that ran the code owns its stream. Others hold copies | Decided |
| Offline | A system can run with no link at all. The server catches up later | Decided |
| Trust | A client is not trusted to execute by default. Marking trusted systems is future work | Decided |
| Effects | Idempotent, event-based, proven in the gate by deterministic simulation | Decided |
| Overload | Each system defines its behaviour at capacity. The gate checks it | Decided |
| Personal data | Encrypted per person on the client. Erasure is dropping the key | Decided |
| Analytics | A separate, lower-rigor warehouse system writes Parquet with the C++ library | Decided |
| Files | No direct file access from modules. Blobs only | Decided |
| Workers | A module marked as a worker gets a larger instruction budget per event | Sketch |
| Blobs | Large payloads go to blob storage and are referenced from events | Sketch |
| Message roles | Command (one handler, always answered), reply, fact | Proposed |
| Storage class | Durable or transient per catalog entry, independent of the role | Proposed |
| Unknown events | Inside one build, an emitted event with no subscriber fails the build | Proposed |
| Delivery on a link | Reliable and ordered once connected: sequence numbers, resend from the log | Proposed |
| Wire identity | Entry ID is the hash of its layout. Events carry a 16-bit catalog index | Proposed |
| Upcasters | A new version of a stored event ships with a pure converter from the old one | Proposed |
| Validation | Generated `validate()` runs on every event that crosses a trust boundary | Proposed |
| Raw archive | Compressed raw segments are the record of truth. Parquet is a derived copy | Proposed |
| Module size | 2,000 lines stays the gate until the prototype is measured | Proposed |

## 2. Terms

| Term | Meaning |
|---|---|
| Application | The whole product. It can span several processes and machines |
| System | Up to 5 subsystems with one sequencer and one log. The unit that is placed, moved and owned |
| Subsystem | Up to about 20 modules that talk a lot to each other and little to the outside |
| Module | Pure event-handling code, with no memory of its own |
| Library | Stateless code that modules call directly, such as a JSON parser |
| Host | The runtime in each process: sequencer, log, selector state, links, drivers, blob and key stores |
| Driver | The only code allowed to do I/O. It turns effect requests into results |
| Event | A fixed-layout struct with a catalog index. Everything on a bus is an event |
| Selector | A pure fold from events to a state struct. The host caches its result |
| Catalog | The append-only list of event layouts of one subsystem or system |
| Stream | The log of one system instance |
| Link | The connection between two hosts. It carries events between systems |
| Blob | A large immutable payload, stored outside the log and referenced from events |
| Worker | A module allowed a larger instruction budget per event |
| Gate | The deterministic checks every change must pass. It is a separate public repository, [c-rigor-gate](https://github.com/Mivr/c-rigor-gate) |

## 3. Structure

```
application
├── system A                  one sequencer, one log, one owner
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
    uint16_t kind;      /* index into the scope's catalog */
    uint16_t len;       /* payload bytes; equals the catalog entry's size */
    uint32_t reserved;
    uint64_t seq;       /* position in the owning system's log */
} ev_head;

/* The module's only entry point. Pure: it reads `view` and appends to `out`. */
void handle_event(const ev_view *view, const ev_head *head, const void *payload, ev_out *out);

/* The module's only output. It is not an imported symbol: it is an inline function of the contract header
 * that calls through `out`, which the host passed to the entry point. */
int ev_emit(ev_out *out, uint16_t kind, const void *payload, uint16_t len);
```

- **Nothing is imported from the host.** The host hands the state view and the emit function to the module
  through the entry point's parameters (`view` and `out`). The module's imports stay within the allowlist of
  §3.4: the `memcpy` family and the libraries it declares as direct dependencies.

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

### 4.3 Message roles (proposed)

All messages are events on the same transport. The catalog gives each entry a role. The role is one of two
independent attributes of an entry; the other is its storage class, durable or transient (§9.3).

| Role | Handlers | Meaning |
|---|---|---|
| Command | exactly one | A request. It is always answered, by a result or a rejection |
| Reply | the requester | The answer to one command |
| Fact | any number, including none | Something that happened, named in the past tense |

- **The build checks the counts.** A command with zero or two handlers in its scope is an error.
- **A fact with no subscriber is an error too**, unless the catalog marks it as recorded-only. This replaces
  "if you don't know it, you don't handle it" inside one build, where a silently dropped event is a wiring
  bug.

### 4.4 Conversations and timeouts

- **A multi-step exchange is ordinary state.** The pending request is in a selector; the reply handler reads
  it and continues.
- **Every pending entry has a deadline** (proposed). The gate requires a timeout path, because a pending
  entry that never completes leaks capacity.

### 4.5 Capacity and overload

- **Memory is static, so every state has a cap.** The 501st open order in a table sized for 500 must be
  designed behaviour.
- **The system chooses the behaviour.** Rejecting the command is the usual answer; other policies are
  allowed.
- **It is required at build time and checked deterministically.** A generated test fills each state to its
  limit, sends every command, and requires a declared reply with no assertion failure (proposed).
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

- **Every subsystem defines its own catalog.** Each entry is internal or external.
- **Each entry has a role and a storage class** (proposed). The role is command, reply or fact (§4.3). The
  storage class is durable or transient (§9.3). The two attributes are independent.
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

- **Entry ID.** The SHA-256 of the entry's canonical definition: name, role, and field layout. Changing a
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
- **One source, generated outputs** (proposed): the C struct, the index constants, `validate()`, the typed
  dispatcher, the CBMC and fuzz harnesses, and the Parquet schema.
- **`validate()` checks values, not structure** (proposed). A fixed layout needs no parsing, but enum values,
  ranges and inline lengths still come from outside. It runs at every network and log-file boundary.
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

- **A client is not trusted to execute.** A system on an untrusted client can propose commands; the server
  decides.
- **Marking which systems may run on a client** is future work. Some deployments have trusted clients, and
  there almost everything can run locally.

## 9. Storage and archiving

| Tier | Holds | Format | Rigor |
|---|---|---|---|
| Hot | Recent events and selector state | Memory plus a short-term disk buffer | Full |
| Archive | Everything older, as the raw backup of the lake | Compressed, immutable segments | Full |
| Lake | Everything older than the current day | Parquet | Lower; separate system |

- **Every event is stored**, and nothing is deleted. Old events are archived.
- **Archiving is periodic.** A segment is sealed after a time span or an event count, whichever comes first,
  so segments are roughly equal in size.
- **Sealed segments are immutable.** A new selector reads them; nothing is ever recompressed.
- **Recent data is cheap, old data is expensive.** That is an accepted property of the design.
- **Replay over years of data is postponed.** There is no such data yet.

### 9.1 The lake

- **A separate warehouse system writes Parquet**, using the existing C++ implementation. It is the slow,
  analytical side; the live systems are the fast, transactional side.
- **It does not need the rigor of the live systems.**
- **Proposed: it connects as an ordinary link peer** and consumes streams like any other system.
- **Proposed layout:** one file per event kind per period, with the sequence number as a column. Parquet
  wants one schema per file, and the catalog generator can emit it.
- **Raw segments are kept as a backup** (proposed as the record of truth). Recovery then never depends on a
  Parquet reader, and a conversion bug cannot lose data.

### 9.2 Size

Arithmetic, not a measurement: 64-byte events at 1,000 events per second are 5.5 GB per day and 2.0 TB per
year before compression. That is acceptable.

A rough, unmeasured estimate for replaying one such year is about 45 minutes if done sequentially:

- **Decompression:** 2.0 TB at about 1 GB/s is about 34 minutes.
- **Folding:** 31.5 billion events at about 20 ns each is about 10 minutes.

### 9.3 Decide before the first real data (proposed)

- **The segment header.** Catalog identity, first and last sequence number, and a count per event kind, so a
  reader can skip segments it does not need.
- **Storage class: durable or transient.** Each catalog entry has a storage class next to its role (§4.3),
  and the two are independent. Each storage class gets its own segment stream. A selector over years of
  durable events then never reads the bulky transient stream.
- **Per-person encryption** (§9.5). It cannot be added later to an immutable log.

### 9.4 Blobs (sketch)

- **A large payload is uploaded to blob storage and referenced from events.** Events stay small and fixed in
  size.
- **Modules read blobs through a library call.** This is the abstraction over file storage; modules never
  open files.
- **Results go back as events.**
- **Proposed: the blob ID is the hash of its content.** Replay stays exact, duplicates collapse, and syncing
  is fetching the hashes a machine lacks. A blob that is not present yet is a defined result.
- **Details are deferred** until a real case needs them.

### 9.5 Personal data

- **Personal data is encrypted per person on the client.** Erasing a person is destroying their key. This is
  the only approach that keeps the log append-only.
- **Proposed: the key store is the one mutable store outside the event model.**
- **Proposed: selector snapshots are rebuilt when a key is dropped**, because they hold decrypted data.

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

- **The request is durable before the driver acts**, and it carries an idempotency key.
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

The host is everything that is not pure: the sequencer, the log, selector state and snapshots, the links,
the drivers, the blob store and the key store.

- **All impurity is concentrated here**, so it carries the most risk.
- **It needs the strictest gates and a size cap of its own** (proposed). The exact list of what belongs in
  the host is open.
- **It is the first code to write.** The stream of a system, which records who produced each event, is the
  base everything else stands on.

## 13. What the gate gains

These checks are new with this design. None is built yet.

| Check | Catches |
|---|---|
| Catalog chain extends `main` | An edited or reordered catalog entry; forked catalogs |
| Every command has one handler; every fact has a subscriber | Silently dropped events |
| Declared subscribes, emits and reads match the code | Hidden coupling |
| Generated CBMC harness: any event, any bytes | Undefined behaviour and assertion failures in handlers |
| Struct round trip and `validate()` tests per entry | Layout drift; unchecked values from outside |
| Fill-to-capacity test per command | Undefined behaviour under overload |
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
earlier design did not have: a stored event log with selectors, an archive and a lake, and systems placed by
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
| Emit call (`ev_emit`) | `rx_emit(out, e)` into an `rx_emit_t` buffer; at most `RX_MAX_EMIT` = 8 events per reactor call | `lib/rt/rx/rx.h` |
| State view (`ev_view`) | The `slices` array given to the reactor: one const pointer per declared read, at most `RX_MAX_READS` = 16 | `lib/rt/rx/rx.h` |
| Selector (the fold) | Fold function `rx_fold_fn(slice, e)`, described by an `rx_fold_desc_t`; one fold per slice | `lib/rt/rxwire/rxwire.h` |
| Selector state | Slice: caller memory `rx_slice_t {mem, size}`, at most `RX_MAX_SLICES` = 64, each with a version (`rx_version`) | `lib/rt/rx/rx.h` |
| Cached selector result | Memoized selector `sel_t`: dirty when an input version stamp changed, at most `SEL_MAX_IN` = 8 inputs; the caller stores the value | `lib/rt/sel/sel.h` |
| Event | `ev_t`, a fixed 96-byte record: a 24-byte header `ev_hdr_t` (`type`, `ver`, `flags`, `corr`, `seq`, `mono_ms`) and a 72-byte payload area (`EV_PAYLOAD_BYTES`) | `lib/rt/ev/ev.h` |
| Catalog and catalog index | The event type table inside the wiring: `ev_type_t` rows (`id`, `ver`, `cls`, `rank`, `payload`, `name`), at most `RXW_MAX_TYPES` = 128. The 16-bit `id` is the event's `type`; id 0 is reserved | `lib/rt/ev/ev.h`, `lib/rt/rxwire/rxwire.h` |
| Storage class | Event class `ev_class_t`: `EV_DURABLE`, `EV_SESSION` or `EV_EPHEMERAL` | `lib/rt/ev/ev.h` |
| Role | None as a field. The wiring derives INTERNAL (some reactor emits the type) or EXTERNAL (an input) | `lib/rt/rxwire/rxwire.h` |
| Log, stream | `elog_t`: an in-memory ring of `ev_t` that assigns sequence numbers; capacity a power of two up to `ELOG_MAX_CAP` = 2^20 | `lib/rt/elog/elog.h` |
| Sequencer | `rx_step`: one instant is one input event plus the cascade it causes, first in, first out | `lib/rt/rx/rx.h` |
| Effect request | Effect: an emitted event that is durable or has no reactor; `rx_step` returns copies in `rx_effects_t`, at most `RX_EFFECTS_CAP` = 16 per instant | `lib/rt/rx/rx.h` |
| Scope, bus | None yet. One `rx_t` has one wiring, one input queue with two lanes and one cascade queue | `lib/rt/rx/rx.h` |
| Host | The reactor runtime `rx_t` plus a composition root that owns all storage. No composition root is in this repository yet | `lib/rt/rx/rx.h` |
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
| On-disk log and replay | Missing | No header writes or reads a log file, and `rx_init` always starts the log at sequence 1. `ports_kfs_t` offers `append_sync` and `read_at` to build on |
| Selectors with memoization | Exists | Folds, slice versions and `sel_t`. The cache key by code hash (§5) is missing |
| Snapshots | Partial | Slices are flat caller memory, and the caller sets their initial content. Nothing saves or loads them |
| Catalogs with a hash chain | Missing | A type row has an id and a version, no hash. Nothing keeps the table append-only |
| Scopes and scoped buses | Missing | One wiring and one queue per runtime |
| Links between hosts | Missing | A byte-stream port, its simulation (`simnet`) and a loopback-only listener (`posix_listen`) exist. There is no link protocol |
| Archive and lake | Missing | Nothing in `lib/` |
| Effect requests with idempotency | Partial | `rx_step` returns effects in emission order. The header has a 32-bit `corr` field; no idempotency key is defined |
| Capacity behaviour | Partial | Every queue is bounded and overflow is reported, never silent: `rx_push` returns false, `rx_step` sets `RX_F_*` flags, `mbox_post` returns `MBOX_FULL`. The fill-to-capacity test (§4.5) is missing |
| Simulation of clock, filesystem, network | Exists | `simclock`, `simfs` (crash points and scripted faults) and `simnet` (nine fault kinds), with `simrng` and `simhost` for seeded, repeatable scheduling |
| Workers | Missing | The wiring has no worker mark and no instruction budget. Threads exist through the `ports_osal_t` seam and `mbox_t` |
| Blobs | Missing | No blob handle type and no blob store. `ports_kfs_t` (keyed files in one directory) is the nearest piece |

Three points where the code differs from this paper, not only falls short of it:

- **Event size and header.** The code's event is 96 bytes with a 24-byte header that carries `ver`, `flags`,
  `corr` and `mono_ms` and no length. §4.1 sketches a 16-byte head; §9.2 assumes 64-byte events.
- **Three classes, and one is not stored.** An `EV_EPHEMERAL` event is never logged. This paper stores every
  event and has two storage classes.
- **What a handler reads.** A reactor runs after the folds of the event it handles and sees their result.
  §5 proposes that a handler sees state as of the event before.

## 16. Open questions and not yet measured

**Not measured.** None of this has run. The first experiment is to port the three modules of the earlier
prototype (`tax`, `cart` and `sink`, §14) to events only with a scoped bus and a selector, then compare
against the earlier version:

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
5. **Catalog source format.** What an entry is written in, and exactly what the generator emits.
6. **Event size classes.** The earlier prototype's 64-byte cap is too small for some events and blobs are
   too heavy for medium ones.
7. **Where selectors live.** Inside the module that mainly uses them, or as separate units of a subsystem.
8. **Whether an expensive selector may lag** behind the log instead of updating before the next handler.
9. **The host boundary.** The list of host parts, whether drivers are host code or marked modules, and the
   host's size cap.
10. **Handler instruction budgets.** How instructions are counted, and the two thresholds for workers.
11. **Blob storage details.** Retention, syncing, chunked reads in static memory.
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

# Simple

The tools for abundant software.

If software is efficient to run and cheap to make, it becomes abundant. Simple is our attempt to get
there: very efficient software end to end, from embedded devices to clusters, written by AI agents
under strict, deterministic gates.

Status: early. The library and a first small system are here. See [Status](#status).

## Why

- **Abundant software gives people time back.** A large share of capable people spend their working
  time making and maintaining software. When software is cheap to make and reliable, that time is
  free again.
- **Those people do not disappear. They change field.** We expect the next fields to be hardware and
  mechanics, then robotics. Each field improves in turn, and the effect passes through the economy
  like a row of dominoes.
- **So software has to be solved first, and all of it.** That means from embedded devices up to
  clusters of machines, and it includes the developer tooling itself: source control, CI/CD, agent
  sandboxes and compute.
- **Efficiency is the measure.** An old phone or PC should stay fast. A new one should do far more
  for its owner than it does today.

<!-- owner: the journal starts from "AI and robotics bring abundance"; I opened with the software
     argument and kept robotics as a later field. Swap if you want the wider frame first. -->

## What Simple is

This repository is the public home of the core: a C codebase built with [Buck2](https://buck2.build)
and graded by a public gate, [c-rigor-gate](https://github.com/Mivr/c-rigor-gate).

- **C17 with static memory.** Everything is allocated at startup and never afterwards.
- **Small pure modules.** A module owns no memory. It receives one event and answers by emitting
  events. Events are the only way modules talk.
- **All state comes from a stored event log.** Every event is stored. State is derived from the log,
  so it can be replayed, tested and moved to another machine.

The design is in [docs/architecture.md](docs/architecture.md). It lists what is decided, what is only
proposed, and what is still open.

## How we build it

- **Efficiency end to end.** The product, the build, the tests and the deployment are all held to
  the same standard. A slow tool is a defect.
- **C with static memory.** No allocation after startup, no recursion, bounded loops, every return
  value checked. Every state has a fixed capacity, and behaviour at that capacity is designed.
- **Pure modules and events.** A module is a function from events to events. It is tested by feeding
  events and comparing the output bytes, with no other module loaded.
- **Deterministic gates.** The gate decides pass or fail, and the agent cannot change it. It lives
  in a separate repository and is pinned by commit. Its checks give the same verdict on every run.
- **Agents write the code.** People decide what to build and review the result. Size limits at every
  level keep one agent task inside one module.
- **Everything local and reproducible.** The toolchain is fetched by hash. A build or a gate run on
  one machine gives the same result on another, with no hidden service behind it.

<!-- owner: "everything local and reproducible" is read here as hermetic builds and gate runs on our
     own machines. The journal also says "deployed on bare metal"; add that if you want it stated. -->

Why C: agents repeat the build and test loop many times for every change, so the cost of one loop
multiplies. In our language benchmark, an edit inside a core module rebuilt in 0.34 s in C and in
2.9 s in Rust. The C server handled 135k requests per second per core, about the same as the Rust
one. C also has costs. Agents need more lines and more tokens for the same feature, and nothing in the
language stops a memory error. The gate has to catch what the language does not.

<!-- owner: confirm these numbers are OK to publish -->

## What we build first

Two things are developed in the open on top of the core.

1. **The internal tooling of a software company.** Source control, CI/CD, hardware and deployment
   monitoring, task tracking, an agent control plane and human review tools. We use it to build
   Simple itself.
2. **The software a night club needs.** Reservations, an events calendar, stock, point of sale,
   shifts, accounting and more. The club is the first real customer.
   <!-- owner: name the club here if you want -->

<!-- owner: the journal's club list is longer (websites, social posting, messages, lockers, bans,
     team chat, documents, income projections). I kept the short list. The possible third customer
     is left out. -->

## Roadmap

1. A private MCP server that the club's staff use from their own chat apps.
2. The first systems built by the staff are in production and in use.
3. More of the staff use it for their daily work.
4. The club has nothing left to add to its software.
5. The delivery pipeline is efficient enough that human attention is the only bottleneck.

<!-- owner: step 2 is read as "staff decide and review, agents write the code". The journal says
     "delivering their first systems"; reword if you mean something else. -->

## Status

- The design is written: [docs/architecture.md](docs/architecture.md).
- The library is here: 35 static-memory modules, including the event runtime, with their tests.
- The first system runs: `clubd`, a small MCP server that lists a venue's upcoming public events from a
  durable event log. Its contracts are in [plan/wave1.md](plan/wave1.md).
- Every module is built and tested in release and sanitizer modes, and code that reads outside input is fuzzed.
- Not done yet: this repository is not registered as a product in the gate, so the gate's symbol, structure and
  mutation checks do not run on it. The older library modules do not follow our current style rules. Most of the
  target design (scoped buses, catalogs, links between machines, archive) is not built.

## Repository layout

| Path | Holds |
|---|---|
| `lib/` | Reusable static-memory modules, including the event runtime |
| `systems/` | The systems built on the library, as `systems/<system>/<subsystem>/<module>/` |
| `gate/` | The gate, pinned by commit as a submodule |
| `plan/` | Task contracts |
| `docs/` | Design documents |
| `tools/` | Developer tools |

## Contributing

It is early, and there is little to contribute to yet. Issues and questions are welcome.

## License

Elastic License 2.0 (ELv2): you may use, change and redistribute Simple, but you may not offer it to others as a hosted or managed service. See [LICENSE](LICENSE) and [NOTICE](NOTICE). Earlier versions were released under the MIT License and keep that licence.

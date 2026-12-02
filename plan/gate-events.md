# Gate work for the event architecture

*2026-12-02 · status: spec, nothing built · for whoever builds judges in the C gate*

The target design is [docs/architecture.md](../docs/architecture.md). This file says which of its rules the
gate must enforce, which of them the gate can already enforce, and what has to be built. Read sections 3, 4,
6, 12 and 13 of the design first.

## 1. Why this is gate work

The design only holds if its rules cannot be weakened by the agent that writes the product. So:

- **In the gate:** every check, every scanner that produces the facts a check reads, and every generator
  whose output a check relies on.
- **In the gate, per product:** the settings that say what a product's shape is (which path is a system, a
  subsystem, a driver) and the baselines of what is still tolerated.
- **In the product:** the runtime, the modules, the catalogs' C structs and their lock files, and the tests.

| Belongs to | What |
|---|---|
| Gate code | Judges, fact scanners, build rules and generators |
| Gate-owned product files | Scopes, module kinds, allowed libraries, baselines |
| Product repository | The module contract header (decided, section 7), host core, drivers, generic modules (HTTP, MCP, access, outgoing calls), subsystems, views, catalogs, tests |

## 2. Where the first product stands

Measured on 2026-12-02 in `systems/club`; the full tables are in `plan/wave5/inventory.md`:

- One system with 17 subsystems and 52 modules (3 of them hold tests only); 70,400 code lines.
- 24 event modules, 240 event types, one flat scope. No subsystem or system border exists in the wiring.
- 237 build dependencies between modules, many of them direct reads of another module's state layout.
  Against the four target systems, 941 call sites stay inside a system and 69 cross a border.
- 15 modules above 2,000 lines; 314 functions with more than 4 parameters; 56 function bodies over 20 lines.
- The product is not registered in the gate. No gate check runs on it.

Every rule below therefore starts with many violations. **Each new judge needs a baseline that may only
shrink**, the way `decoupling` has one, or the product can never adopt it.

## 3. Step 0: register the product with the judges that exist

Almost no new gate code: one addition, described below the table. The deliverable is the product's files
in the gate and a first verdict.

| Design rule | Existing judge | What the product files must say |
|---|---|---|
| A module calls no other module's functions; it shares only event layouts | `layering`, edge kind `data` | One layer per library tier, then per subsystem; edges between subsystems are `data` only |
| Catalogs are interfaces, modules are implementations that meet only through them | `decoupling`: `contract`, `component`, `composition` | Catalog targets are `contract`; modules are `component`; the host wiring is `composition` |
| Declared dependencies equal used dependencies | `decoupling`: `unused-dep`, `missing-export`, `needless-export` | Nothing; applies as it is |
| A catalog layout never changes | `decoupling`: `interface-changed` on frozen headers | Catalog headers are frozen. This is the stand-in until G3 exists |
| Pure modules do no I/O and no allocation | `symbols`: import allowlist and deny list | The allowlist of section 3.4 of the design |
| Pure modules hold no state | `symbols`: static data facts, `allow_mutable_data` | Mutable data allowed only in the composition root and in drivers |
| No recursion, casts, function and file limits | `structure` | The gate's limit table |

Target labels follow `//lib/<tier>/<module>:<name>` and `//systems/<system>/<subsystem>/<module>:<name>`.
All targets use the gate's `c_library`, `c_test`, `c_fuzz`, `c_binary` and `c_embed` rules.

**The one addition: baselines for `layering` and `symbols`.** Today only `structure` and `decoupling` have a
baseline that may only shrink. Without one, the product's existing violations of `layering` and `symbols`
could only be written down as allowed edges and per-module `allow` entries, and nothing would force those
to shrink.

**Done when:** a grade of the product runs to a verdict with these judges, with a signed baseline for each
judge that has violations, and a deliberately added violation of each kind fails.

**Blocked on** (as reported by the gate's builders on 2026-12-02; nothing has been run on the product yet):

- the C fact scanners, `structure` and `decoupling` are not merged yet; `layering` and `symbols` are;
- the grade driver is not started, so judges can give findings but no verdict;
- the product pins a gate commit 267 commits behind the frozen Python gate, and the facts scanner changed in
  between, so the pin has to move first;
- registration and the first verdict need product files and build rules in the public gate repository,
  which takes no merges until the C code has moved into it.

Until then, a trial run of the four judges on a scratch clone is the first step.

## 4. New gate pieces

Each piece is a judge, a scanner or a generator. For each: what it enforces, what it reads, the findings it
gives, and when it is done. Rule names are suggestions.

### G1. Scopes and their limits

- **Enforces** the hierarchy and the caps of section 3.1 of the design.
- **Reads** a new gate-owned product file that maps path patterns to scopes: application, system,
  subsystem, module, driver, host core, library. Every target of the product must fall in exactly one.
- **Findings:** `target-without-scope`; `system-too-many-subsystems` (more than 5);
  `subsystem-too-many-modules` (more than 20); `module-too-large` (more than 2,000 code lines, tests not
  counted).
- **Open:** the caps for the host core and for one driver (design, open question 9).
- **Done when:** a fixture product for each finding fails with exactly that finding, and a product without
  the file passes with an info finding, as `layering` does without its contract.

### G2. Module kinds and purity

- **Enforces** "only drivers are exempt from events-only" (design, section 3) and the purity rules of
  section 4.2.
- **Reads** the scope file of G1 and the facts `symbols` already has.
- **Rules per kind:**

  | Kind | May import | Writable data | May be called directly by |
  |---|---|---|---|
  | Module, view | The `memcpy` family and the libraries it declares | None | Nobody; the host calls its one entry point |
  | Library | The `memcpy` family | None | Any module that declares it |
  | Driver | What its I/O needs, from an allowlist per driver | Allowed | The host core only |
  | Host core | The drivers and the libraries | Allowed | The binary's `main` |

- **Findings:** `module-imports-outside-allowlist`; `module-has-state`; `module-called-directly`;
  `library-has-state`; `driver-reached-from-module`.
- **Much of this is `symbols` with new settings.** Build new rules only where the existing ones cannot
  express a row of the table.
- **Done when:** one fixture per finding, and the product's baseline lists today's violations.

### G3. Catalog scan and lock

- **Enforces** section 6 of the design: an entry's layout never changes, catalogs only grow, and a branch's
  catalog extends the one on `main`.
- **The source is C** (proposed in the design, section 6.3): a struct for the fixed part of an entry, plus
  a descriptor that gives its name, whether it is internal or external, the maximum length of its variable
  tail and the allowed value ranges of its fields. The exact form of the descriptor is for the builder to
  propose.
- **The scanner** reads each struct from the preprocessed text and computes the layout itself. That is
  possible because the layout rules leave nothing to the compiler:
  - fixed-width integer types and arrays of them only; no pointers, no floating point, no bit-fields;
  - explicit padding fields; no implicit padding;
  - at most one variable tail, last;
  - fixed part plus maximum tail plus the 32-byte header at most 64 KB (design, section 4.7).
- **The entry hash** is the SHA-256 of the entry's name and, for each field in order, its name, type,
  offset and size, plus the tail's element type and maximum. Reformatting the source changes nothing.
- **The chain** is `h(0) = SHA-256(scope name)`, `h(n) = SHA-256(h(n-1) ‖ entry hash(n))`.
- **The lock file** is checked into the product, one per catalog: index, name and entry hash per line, and
  the chain head. The judge compares it with the scan and with the lock file on the base commit.
- **Findings:** `entry-layout-rule` (with the rule broken); `entry-changed`; `entry-removed`;
  `entry-reordered`; `lock-stale` (the lock does not match the scan); `lock-not-extending-base`.
- **Done when:** fixtures for each finding; a reformatted struct passes; adding an entry at the end passes;
  two branches that both append fail when merged.

### G4. Generated code

- **Why it is gate work:** the judges assume that a module can only receive, emit and read what it
  declared. That is cheapest to guarantee by construction: the module gets generated code and nothing else.
- **A build rule** takes a catalog and, per module, its declared wiring: the event kinds it subscribes to,
  the kinds it emits, and the selectors it reads. The wiring is declared in the build file, where the gate
  already reads targets.
- **It generates:**
  - index constants, and `_Static_assert`s of every size and offset the scanner computed, so the compiler
    confirms the scan;
  - `validate()` per entry: lengths and value ranges (design, section 6.3);
  - a field table per entry, for code that turns JSON arguments into an event (design, section 12.2);
  - a typed dispatcher: the module's one entry point, which checks the length and calls
    `on_<event>(view, event, out)` for the kinds the module subscribes to;
  - typed emit functions for the kinds the module declared, and only those;
  - typed read accessors for the selectors the module declared, and only those.
- **The generated code is written against the product's contract header** (section 7, decision 1). The
  product names that header's target in its gate-owned product files; the generator includes it and uses
  only the names section 4.1 of the design fixes: the event head, the entry point, `ev_reserve` and
  `ev_commit`.
- **Consequence:** emitting or reading something undeclared does not compile. "Declared equals used" then
  needs no scan of handler bodies.
- **Done when:** a fixture module that calls an undeclared emit function fails to build; the generated
  asserts fail when a struct is changed behind the scanner's back.

### G5. The `events` judge

- **Enforces** the rules that are about the whole wiring, not one module.
- **Reads** the catalogs of G3, the declared wiring of every module from G4, the scopes of G1, and the
  endpoint declarations of section 12.2 of the design.
- **Findings:**

  | Finding | Meaning |
  |---|---|
  | `event-without-subscriber` | A kind some module emits and nobody consumes, unless the catalog marks it recorded-only |
  | `internal-event-crosses-subsystem` | A module subscribes to, or emits, an internal kind of another subsystem |
  | `cross-system-without-link` | A kind is emitted in one system and consumed in another without being declared on a link |
  | `read-outside-subsystem` | A module reads a selector of another subsystem (proposed rule; see open question 2) |
  | `step-budget-exceeded` | The bytes one input event can cause, through every handler it reaches, exceed the step's budget |
  | `cascade-cycle` | Handlers can trigger each other without end |
  | `endpoint-names-unknown-event` | A tool or endpoint declaration maps to a kind that does not exist or is not external |
  | `request-without-timeout` | A kind that waits for an answer has no timeout path (design, section 4.4) |

- **Two of these exist today as start-up checks in the product** (`step-budget-exceeded` as an event count,
  `cascade-cycle` as a rank rule). They move to the gate and become build-time checks.
- **Done when:** one fixture per finding, and the judge gives the same verdict on the product on every run.

### G6. Generated tests (later)

Listed so the earlier pieces leave room for them. Not needed for the first verdict.

- One harness per module: any event, any bytes, for CBMC and for the fuzzer.
- Per catalog entry: a round trip through bytes and a `validate()` test.
- Per request kind: fill every state to its limit, send the request, require a declared answer.
- Replay: feed a recorded raw event file to one module and compare its output byte for byte.

### G7. House style (optional judge)

- **What:** no comments, a minimum identifier length, and the limit table for functions. The product has
  this as a house rule; the C gate has its own copy of the same checker for its own code.
- **Proposal:** one judge that a product switches on in its policy. Decision 2 below.

## 5. Order

1. Parity with the Python gate stays first; this work does not move ahead of it.
2. A trial run of the existing judges on a scratch clone of the product, once the scanners, `structure` and
   `decoupling` are merged.
3. G1 and G2: they need only the scope file and existing facts, and they are what stops new violations of
   the borders.
4. G3: it protects the event file of a product that is already in production.
5. Registration and the first verdict (the rest of step 0), then G4, once the C code is in the public gate
   repository.
6. G5, which reads what G4 declares.
7. G6 and G7.

The product side moves in parallel: the first subsystem is ported to catalogs and generated code as soon as
G3 and G4 exist in a first form.

## 6. Rules for the builder

- **This is not parity work.** These judges have no Python version to compare against. They sit in their
  own directory with their own tests and stay out of the parity ledger.
- **Fixtures per finding**, good and bad, as the gate does for its other judges.
- **A check applies by facts.** A product with no scope file, or no catalog, passes that judge with an info
  finding. No levels.
- **Fail closed.** A fact the judge cannot read, or a target it cannot place, is an error.
- **Every finding can be baselined** unless stated otherwise; a baseline may shrink and never grow.
  `entry-changed`, `entry-removed` and `entry-reordered` are never baselined.
- **Same output on every run:** sorted findings, no timestamps, no absolute paths.
- **The gate's own code rules apply** to all of it.

## 7. Owner decisions

1. **The product owns the module contract header** (the event head, the entry point, the emit calls).
   Decided 2026-12-02. What follows from it for the gate:
   - the header is a library target of the product, named in the gate-owned product files;
   - it is a frozen interface: `decoupling` treats it as a `contract`, so a changed declaration fails;
   - G2 lists it among what a pure module may import, and G4 generates code against it;
   - the gate ships no header of its own for this.
2. **Open: whether house style becomes a gate judge** (G7) or stays a script in each repository.

## 8. Open questions for the design

1. The form of the catalog descriptor and of the tail's description (design, open question 5).
2. Reads across subsystems. The design caps event kinds across a border but says nothing yet about reads.
   Proposed: a module reads only selectors of its own subsystem; another subsystem's state is reached by
   folding its external events.
3. How links are declared, so that `cross-system-without-link` has something to read.
4. Whether "no secret in an event" can be checked at all, beyond marking fields in the descriptor.
5. The size caps of the host core and of a driver.

# evreach: the reach half of the wiring check

`evreach` decides whether the events of an application actually go somewhere allowed: every read names a selector
it may read, routes are well formed, a kind crosses systems only through a declared route, and every kind that is
stored has a consumer. It runs findings 17 to 22 of `plan/wave5/runtime.md` section 7.1, after `lib/rt/evwire`
(findings 1 to 16) and before `lib/rt/evplan` (findings 23 to 25). `evreach.h` is a byte-for-byte copy of section
3.14.

The module is pure: no writable data, no I/O, no allocation, no recursion, no memory beyond its own frame. It uses
`evwire_check`, `evwire_kind_entry`, `evwire_instance` and `evwire_slot_kind`, nothing private of `evwire`.

## What `evreach_check` does with an application `evwire_check` refuses

Section 3.14 leaves the result unspecified and requires that nothing is read out of bounds. `evreach_check` makes
that safe by construction: it runs `evwire_check` in the same mode first, and when that returns a finding it
returns the same finding with the same report and walks nothing. Only an application that passed findings 1 to 16
is walked. NULL `args`, a NULL application or a mode outside the enum are therefore `EVWIRE_ARG`, as for
`evwire_check`. The walk still bounds every list against its `evdecl.h` cap and checks every pointer and index it
follows, so it stays in bounds if the two are ever called separately. As for `evwire`, a count larger than the
array behind it cannot be detected in C.

## The findings and their order

Findings run in number order over the whole application and the first is returned; findings 21 and 22 are strict
only and skipped in `EVWIRE_BENCH`. Inside a finding the walk is `evwire`'s: systems in order; per system its
subsystem instances in subsystem and instance order, then its system-scope instances; per instance each handler
row followed by its emit rows, then each selector's fold rows; then inputs per system; then routes in order.

| # | Name | Refuses | Report |
|---|---|---|---|
| 17 | `selector-unknown` | a read whose name is a selector of no subsystem and no system-scope instance of the reader's system | place of the reader, `other` = read index |
| 18 | `read-outside-subsystem` | a read that resolves neither in the reader's own subsystem nor among the system-scope selectors, but names a selector of another subsystem; a system-scope reader may read system-scope selectors only | as 17 |
| 19 | `read-size` | a read whose `bytes` differ from the selector it resolves to | as 17, `bytes` = the read's, `limit` = the selector's |
| 20 | `route-malformed` | `from` or `into` past the systems, or `from` equal to `into`; `from_kind` not a kind of `from` of scope 1 to 5 or 15 whose entry is `entry` and external; the same for `into_kind` and `into`; a route with the `from`, `from_kind` and `into` of an earlier one | `system` = the end at fault (`from`, else `into`; `from` for equal ends and for a repeat), `kind` = that end's kind, `other` = route index |
| 21 | `cross-system-without-link` | an emit row of an instance of S whose primary kind is a foreign kind with no route from S of that kind; a handler row of S, any of whose kinds (primary or bound) is a foreign kind that no route delivers into S; a fold row of S with such a kind that no route delivers into S and no route carries out of S. Since T516c a fold of a foreign kind routed out of S passes: it folds S's own emitted records, which is how a forwarding module remembers its request (ruling AE6); the rule is lifted for folds only, so a handler still needs a route into S: a fold records, while a handler of S's own outgoing record would act on it inside the step that emits it | place of the instance, `kind` = the foreign kind, `other` = row number |
| 22 | `event-without-subscriber` | a kind that an emit row of S emits, an input of S, or the `into_kind` of a route into S, whose entry is not `EV_RECORDED_ONLY`, with no handler or fold row of S resolving to it, no route from S of it and no outlet of S | an emit: place of the instance, `other` = row number; an input: `system`, `other` = input index; a route: `system` = `into`, `other` = route index; `kind` = the kind |

A read resolves in the reader's own subsystem first (any instance there, the reader's own module included), then
among the system-scope selectors; a system-scope reader resolves among the system-scope selectors only. Finding 4
of `evwire` makes either resolution unique. The row number is `evwire`'s: handler rows 0 to H−1, then the fold
rows of every selector in order; an emit row carries its handler row's number. A row's kinds are its kind, or for
a slot the primary kind (`evwire_slot_kind`) and, for handler and fold rows, every further bind of the slot. Fields
that do not apply are `EVWIRE_NONE` or 0, `catalog` is `{EVCAT_OK, EVCAT_NO_INDEX, EVCAT_NO_INDEX, false}`; on
`EVWIRE_OK` every field is cleared.

After `evwire_check` passed, the kind and entry clauses of finding 20 are already implied for in-range routes
(findings 11, 12, 13, 15); they stay in the check so that it holds on its own.

## Termination

No walk follows an edge: routes and handler rows are never chased from kind to kind, so a cycle in routes or in a
cascade cannot make a walk longer. Every loop runs over an index below a cap of `evdecl.h` (or 65 kinds per row,
48 bytes per name), so each finding terminates within the product of the caps it nests. With S = 16 systems,
N = 5 × 20 + 8 = 108 instances per system, W = 64 handlers × 16 emits + 64 handlers + 8 selectors × 64 folds =
1,600 rows per instance, K = 65 kinds per row and R = 256 routes:

| Finding | Bound on the steps of the walk |
|---|---|
| 17 to 19 | S × N × 16 reads × (N × 8 selectors × 48 bytes) |
| 20 | R × (R + 2 kind lookups) |
| 21 | S × N × W × K × R |
| 22 | (S × N × W + S × 256 inputs + R) × (2 R + 256 outlets + N × W × K) |

Slot resolution inside `evwire_slot_kind` adds at most one pass over the binds and two catalogs per kind. All
counts are `uint16_t` compared against caps far below 65,535 and are never summed, so nothing can wrap.

## Sources

`src/evreach_check.c` (the step table, `evreach_check`), `src/evreach_walk.c` (walking instances, rows, reads,
inputs, routes; the report), `src/evreach_lists.c` (bounded counts, names, the kinds of a row),
`src/evreach_reads.c` (17 to 19), `src/evreach_routes.c` (20, route lookups), `src/evreach_links.c` (21, 22,
consumer lookups).

## Tests

Fixture applications in `tests/fixtures`: `demo` (section 4: `kiosk`, `tally`, four routes), `fleet` (`demo` plus
a system `depot`, with one kind routed to two systems and two routes into one kind), and `ledger` (one system with
two subsystems, a generic module in both, a system-scope selector read by both, an internal entry nobody consumes
and a recorded-only one). `tests/kit.c` deep-copies an application into static storage, so each test changes one
detail, checks the finding and its report, and checks that the twin passes in both modes; every failing fixture
is first checked to pass `evwire_check`. `evreach_check_fuzz` mutates rows, reads, routes, inputs, outlets,
instances, binds and entries of the three fixtures and checks, in both modes, that a refusal by `evwire_check` is
returned unchanged, that otherwise only findings 17 to 22 (17 to 20 in bench mode) are returned, and that a second
call gives the same result.

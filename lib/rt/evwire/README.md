# evwire: the structural wiring check

`evwire` decides whether the declaration of an application (`lib/rt/evdecl`: systems, subsystems, catalogs,
module instances with their handler, emit, fold, read and selector rows, slots, binds, inputs, outlets, routes) is
wired as the runtime allows, and reports the first finding in a fixed order. It runs findings 1 to 16 of
`plan/wave5/runtime.md` section 7.1; findings 17 to 22 are `lib/rt/evreach`, 23 to 25 `lib/rt/evplan`. It also
resolves slots (section 6.1) for the modules built on it. `evwire.h` is a byte-for-byte copy of section 3.5.

The module is pure: no writable data, no I/O, no allocation, no recursion. It needs nothing beyond its own frame.
The declaration is untrusted data: every pointer is checked before it is followed, every list against its count,
every name is read at most 48 bytes, kinds are built in 32 bits and checked against the scope and entry caps.
A count larger than the array behind it cannot be detected in C; everything else is a finding.

Sources, by rule group: `src/evwire_check.c` (the rule table, finding names), `src/evwire_walk.c` (walking systems,
subsystems, instances, rows, inputs and outlets, routes; the report), `src/evwire_lookup.c` (rows, slot resolution,
`evwire_kind_entry`, `evwire_instance`, `evwire_slot_kind`), `src/evwire_route.c` (the two route target fields),
`src/evwire_args.c` (1), `src/evwire_caps.c` (2), `src/evwire_names.c` (name grammar, 3), `src/evwire_twice.c`
(4, 16), `src/evwire_catalogs.c` (5 to 8), `src/evwire_slots.c` (9, 10), `src/evwire_kinds.c` (11 to 13),
`src/evwire_rows.c` (14, 15), `src/evwire_wake.c` (the wake exception of 10).

## The findings and their order

`evwire_check` runs the findings in number order over the whole application and returns the first. Inside one
finding the walk is: application lists, then systems in order, then subsystems, then instances (each system's
subsystem instances in subsystem and instance order, then its system-scope instances), then rows (per instance:
each handler row followed by its emit rows, then each selector's fold rows), then inputs and outlets (per system),
then routes. Finding 1 walks these levels one after another, so that every pointer a level follows was checked
by the level before. Strict-only findings (8) are skipped in `EVWIRE_BENCH`.

| # | Name | Refuses | Report |
|---|---|---|---|
| 1 | `declaration-malformed` | NULL `args`, application, application name or system; a mode outside the enum; a list NULL with a non-zero count (systems, routes, subsystems, shared, inputs, outlets, instances, binds, handlers, reads, selectors, slots, emits, folds); NULL system, subsystem, module or selector name, NULL read name; NULL subsystem catalog or instance module; NULL state with `state_bytes > 0`; a handler or fold row without thunk or entry; an emit row without entry unless its kind is a slot; an emit row
with `group` 0 and `group_most` above 0, whose `group` another handler row of the module also names, or whose
`group_most` differs from an earlier row of its group (P766); an input, outlet or route without entry | place of the level; a row: `kind`, `other` = row number; a selector or read: `other` = its index; an input or outlet: `kind`, `other` = its index; a route: `system` = `from`, `kind` = `from_kind`, `other` = route index |
| 2 | `too-many` | more than 16 systems, 256 routes, 5 subsystems, 8 system-scope instances, 256 inputs or outlets, 20 instances in a subsystem, 64 binds, 64 handlers, 16 reads, 8 selectors, 64 slots, 64 folds in one selector, 16 emits in one row; `most` 0 or above 64; `group_most` 0 or above 64 on a row with a `group`; instance or module `state_bytes` above `EV_MAX_STATE_BYTES`; `scratch_bytes` above `EV_MAX_SCRATCH_BYTES` | place; `bytes` = the count, `limit` = the cap; folds: `other` = selector; emits: `other` = handler row; `most` or `group_most`: `kind` = emit kind, `other` = handler row, `bytes` = the value |
| 3 | `name-malformed` | a system or subsystem name that is not one word `[a-z][a-z0-9_]*` of 1 to 47 bytes; a subsystem whose two-word catalog name does not end in the subsystem's name; a subsystem named like a library listed by a catalog of its system; a module name of fewer than two words or whose first word is not its subsystem, a library its subsystem's catalog lists, or (system scope) its system; a selector whose first word differs from its module's | place; library clash: `other` = the subsystem listing it; selector: `other` = selector index |
| 4 | `name-twice` | two systems, or two subsystems of a system, with one name; two instances with one module name in one subsystem or among the system-scope instances; two selectors with one name in a subsystem; a system-scope selector named like any other selector of the system | the later one's place; systems, subsystems, modules: `other` = the earlier one's index; selectors: `other` = the later selector's index in its module |
| 5 | `catalog-layout` | `evcat_check` fails on `rt`, a subsystem catalog or the foreign catalog | `system` (NONE for `rt`), `subsystem` (NONE for `rt` and the foreign catalog), `catalog` = the `evcat_report` |
| 6 | `scope-taken` | a subsystem catalog whose scope is not 1 to 5; two subsystems of one system with one scope; a foreign catalog whose scope is not 15 | place; a taken scope: `other` = the earlier subsystem |
| 7 | `entry-name-clash` | two different entry objects with one name among `rt`, the subsystem catalogs and the foreign catalog of one system | `system`, `subsystem` of the later entry's catalog (NONE for `rt`, foreign), `kind` = its kind, `other` = the earlier entry's kind |
| 8 | `foreign-not-owned` | strict only: a foreign entry that a subsystem catalog of its own system lists, or that no subsystem catalog of another system lists | `system`, `kind` = its foreign kind, `other` = the own subsystem listing it or NONE |
| 9 | `instance-malformed` | instance `state_bytes` other than the module's; a system-scope module with handler rows or slots; a selector of 0 bytes or past the module's state; two selectors that overlap | place; size: `bytes` = instance's, `limit` = module's; selector: `other` = selector, `bytes` = its end, `limit` = the state size, or for an overlap the earlier selector's index |
| 10 | `slot-unresolved` | a slot kind past the module's slots; an open slot in a handler or fold row; a slot row whose entry is not `slots[i]` (NULL for an open slot); a bind past the slots, to a kind without entry in the system, to a kind whose entry is not the named slot's, the same slot and kind twice, or to a kind of another subsystem on a slot not used by fold rows alone and not handled only to wake (below); a named slot without a primary kind | place; a row: `kind` = slot kind, `other` = row number; a bind: `kind` = bind kind, `other` = bind index; an unresolved slot: `kind` = slot kind, `other` NONE |
| 11 | `kind-unknown` | an absolute kind of a row, input, outlet or route with no entry in its system (routes whose `from` or `into` is out of range are left to finding 20) | as 1 |
| 12 | `entry-mismatch` | a row, input, outlet or route whose entry is not the entry of its kind after relocation (each resolved kind of a slot row); `least` not `entry->fixed_bytes` | as 1; `least`: `bytes` = least, `limit` = fixed bytes |
| 13 | `runtime-kind` | a handler of a scope-0 kind other than `rt.started` and `rt.step_refused`; an emit of a scope-0 kind; an input, outlet or route naming one. A handler of `rt.step_refused` is allowed since T516c (ruling AE5): only the runtime writes a refusal, and it reaches a module only as the refusal of a request the module's system forwarded, routed back so that the module answers its asker (section 9.4); a fold of either kind was always allowed | as 1 |
| 14 | `handler-twice` | two handler rows of an instance, two fold rows of a selector, or two emit rows of a handler row, that resolve to one kind | place, `kind`, `other` = the later row's number |
| 15 | `internal-event-crosses-subsystem` | an instance of scope s handling, emitting or folding an internal kind of another scope; a system-scope selector folding any internal kind; a route whose entry is internal | as 1 |
| 16 | `module-name-clash` | two different module objects with one name among the instances of one system | the later instance's place, `other` = the earlier instance's number across the system |

The row number of a module: handler rows 0 to H−1 in order, then the fold rows of every selector in selector and
row order. An emit row is reported with its handler row's number and its own kind. Fields that do not apply are
`EVWIRE_NONE` (`system` to `other`) or 0 (`bytes`, `limit`), and `catalog` is `{EVCAT_OK, EVCAT_NO_INDEX,
EVCAT_NO_INDEX, false}`; on `EVWIRE_OK` every field is cleared.

## Slots (section 6.1)

The primary kind of slot `i` of the instance at (system S, subsystem B of scope s) is the first bind of slot `i`;
else, for a named slot, `s × 4096 + j` when B's catalog lists the entry at `j`, else `15 × 4096 + j` when S's
foreign catalog lists it at `j`; else none. A system-scope instance has no own catalog. Every further bind of
slot `i` is a further kind of handler and fold rows; an emit row uses the primary kind only.

## Accessors

| Function | Result |
|---|---|
| `evwire_finding_name` | the name in the table above for 1 to 25, `ok` for 0, `unknown-finding` otherwise; never NULL |
| `evwire_kind_entry` | the entry of a kind in system `system`: `rt` for scope 0, the subsystem catalog of that scope for 1 to 5, the foreign catalog for 15; NULL otherwise, for a system out of range or a malformed declaration |
| `evwire_instance` | the instance at a place (`subsystem` NONE: system-scope instance `instance`), or NULL |
| `evwire_slot_kind` | the primary kind of slot `slot` of the instance at a place, or `EV_NO_KIND` |

## Choices where section 7.1 leaves room

- A NULL name (application, system, subsystem, module, selector, read) is finding 1, not 3.
- Finding 4's "a module twice in a subsystem" compares names, so two module objects with one name in one subsystem
  are finding 4; finding 16 then covers different subsystems and the system scope. Two system-scope instances with
  one module name are finding 4 too.
- Finding 3 checks that a subsystem's catalog `<system>.<subsystem>` ends in the subsystem's name; it does not check
  the system word, because `evtest` names its one system `bench` (section 3.12). The library-name rule of 6.3 (a
  library may not share its name with a subsystem of a system that lists it) is finding 3 on that subsystem.
- A selector of 0 bytes is finding 9. A bind to another subsystem's kind passes only on a slot that fold rows use
  and no handler or emit row uses, or on a slot handled only to wake (below); a slot no row uses does not qualify.
- "Twice to one kind" (finding 10) is the same slot bound twice to one kind; two slots bound to one kind are
  caught by finding 14 when rows of both resolve to it.
- Findings 11 to 13 and 15 skip a route whose `from` or `into` is outside the systems: finding 20 reports it.

## The wake exception of finding 10 (rulings BK4, BM1)

A module may handle a record of another subsystem of its own system when the handler's only emit is the
`clock.wake` of its own subsystem (`plan/wave5/perf-ticks.md` sections 4 and 12.2): the record lifts a gate of
the module, which posts a wake and acts in its next tick step. A bind `{slot, kind}` of the instance at (S, B with
scope s) to a kind of another subsystem of S passes finding 10 when the slot is used by fold rows alone, as before,
or when all of these hold:

- at least one handler row uses the slot, and no emit row of the module does (fold rows may use it too);
- every handler row on the slot has at least one emit row, and each emit row's kind (for a slot, its primary kind)
  is a wake of B: B's own catalog has an entry at that kind, the entry is named `clock.wake`, and it is listed (the
  same pointer) by a library that B's catalog lists.

Other handler rows of the module are not looked at. Everything else stays `slot-unresolved` with the bind's kind
and index: a handler on the slot emitting nothing, any other kind (its own subsystem's `clock.tick` included), the
wake of another subsystem (absolute or through a slot), or its wake and another kind; a slot handled to wake and
also emitted; a bind to a kind of another system (no entry in S). A foreign kind (scope 15) and a kind of B's own
scope were never "another subsystem" and bind as before.

The wake is recognised by its catalog and name, not by the identity of `clock_wake_entry`: `lib/rt` may depend on
`lib/base` only (`tools/evscopes.toml`), and the entry does not exist before P720. Finding 5 (`evcat_check`) has
already passed, so a library entry named `clock.wake` belongs to a library named `clock` (a library entry carries
its library's name as prefix), and a subsystem named `clock`, whose own catalog could define a look-alike
`clock.wake`, cannot list a library named `clock` (finding 3); its look-alike is not a library entry and does not
pass. A look-alike in another subsystem's catalog or in the foreign catalog is at another scope and does not pass.
What passes is exactly an entry named `clock.wake` listed by a library named `clock`: the real one once P720
appends it to `clock_library` and each catalog lists it, which they do already for `clock.tick` (P720 needs nothing
more), and a test library of that shape. The checks that follow treat such a bind like any other handler bind:
`evreach` (17 to 22) and `evplan` (23 to 25 and its own results) give the handler its reference for the bound
kind, its subsystem's view (scope, base, slots, reads) and its step bound with the wake (`evwire_wake_plan_test`).

## Tests

Fixture applications in `tests/`: `tests/fixtures` holds the worked application of section 4 (catalogs, the three
modules as declarations, `kiosk`, `tally`, the routes), a two-subsystem `money` system with a generic module in
both subsystems and a system-scope instance, and builders for the caps (`bulk.c`). `tests/kit.c` deep-copies an
application into static storage so that each test changes one detail and checks the finding and its report, then
restores it and checks the twin passes. `evwire_check_fuzz` mutates kinds, entries, binds, routes, names, counts
and sizes of the fixture applications and checks every result, the accessors and the absence of any read out of
bounds. `tests/fixtures/clockwork.c` holds a `clock`-shaped test library (`clock.tick`, `clock.wake`), a system
`venue` whose `staff.shifts` folds and handles `calendar.event` of the `calendar` subsystem through one bound slot and emits only
`staff`'s `clock.wake`, and a system `outpost`; `evwire_wake_test` proves the wake exception and
`evwire_wake_plan_test` builds its plan; `evwire_arg_test` refuses a group named by two handler rows, a group whose
rows disagree on `group_most`, and a `group_most` without a group, and `evwire_caps_test` a `group_most` of 0 or 65
(P766); the fuzz also starts from it and adds binds and emits to kinds near the
scopes' first entries.

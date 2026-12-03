# Review of `plan/wave5/port.md` (revision 5)

*2026-12-03 · independent review · reviewed at `ca244f1` (`wave5`) · against `rulings.md` (A to AH),
`decisions.md`, `runtime.md` and `host.md` as merged, and the merged code under `lib/rt`, `lib/mod`, `lib/view`,
`tools/` and `systems/demo_*`*

## Verdict

**No, not as written; a short list of edits makes it yes.** Three blockers stop phase 3 rounds 2 to 6 at the
lead's merge check or at link time: no `systems/venue` or `systems/front` package and no `tools/convert` file passes
`tools/wave5-check.sh` until the scope lines that T605b and T605e add in rounds 7 and 8 exist (finding 1); the
module directories `ask`, `view` and `people` give the same C names to different modules, which the border check
requires and the linker refuses (finding 2); and Front's table at `systems/front/mcp/families` is a "module" to the
border check, which then wants a glue file (finding 3). Each fix is a scope-file edit or a change of directory
names. Four majors change what a task in rounds 2 to 6 must build: the golden rows (5), `people.answered` (6), the
caller rules of `people` (7) and the sign-in of the old runner (9). **May start now: T600a and T607a.** T600b may
start once findings 5 and 9 are written into its row. T606a may start once finding 1's `[limits]` line is in. Every
other task of rounds 2 to 6 may start after findings 1 to 3 are fixed, and T601b also after finding 6. The rest of the
design is sound: the marks of 4.8 check out to the byte, the 6.3 counts add up, D39 classifies every old time
comparison as AH1 rules, and the worked example compiles against the merged headers except for the one field of
finding 6.

Counts: 3 blockers, 10 major, 9 minor.

## Blockers

### 1. blocker: no phase 3 package under `systems/` or `tools/convert` can pass the merge check before round 7

Where: 4.8 row "scopes" ("edited by the system declaration task"); 11.1 rows T605b ("`systems/venue/system/`, Venue
lines of `tools/evscopes.toml`") and T605e; the round table, lines 1153-1166.

Evidence:

- `tools/evscopes.toml` declares only the `demo` application. Its systems are `systems/demo_kiosk`,
  `systems/demo_tally` and `systems/demo_front`.
- `tools/evborders.py` line 747: every target of a package under an undeclared system root is
  `target-without-scope`.
- `tools/evlock.py` lines 921-941: the lint gives every catalog under an undeclared system root
  `catalog-outside-system`.
- `tools/evlimits.py` line 925: a new C file under no `[limits]` path is `file-without-limits-scope`. The
  `checked` list (`tools/evscopes.toml` line 34) holds `tools/parity` and `tools/dump`. It does not hold
  `tools/convert`, `tools/bench`, `tools/lake` or `tools/loggen`.
- Ruling H1: `wave5-check.sh` is a required step of every merge.

What fails:

- Round 1: T606a (`tools/convert/frame`) fails `evlimits`.
- Round 2: T605a (`systems/venue/foreign`) fails the lint and the border check.
- Round 3: T601a to T601c fail both.
- Rounds 4 to 6: T602a, T602b, T605c, T605d and T603a to T604d fail the border check. T605c also fails the lint.

So 15 of the 18 tasks that 11.1 says "can be done before phase 2 exits" cannot merge. Later, T690a, T691a, T693a and
T609a have the same `evlimits` problem.

Smallest fix: one lead edit before round 1, outside every task:

- the `[[application]]` block `club` with root `apps/club` and the four systems `systems/venue`, `systems/money`,
  `systems/outside` and `systems/front`;
- `tools/convert`, `tools/bench`, `tools/lake` and `tools/loggen` added to `[limits].checked`.

An application root that does not exist yet is only noted (`evborders.py`, `application_findings`). The
"Venue lines" and "Front lines" then drop out of T605b, T605e, T616b, T634b, T650b and T676b, and with them the
`evscopes` chain of 4.8.

### 2. blocker: module directories named `ask`, `view` and `people` give two modules one C name

Where: 4.1 (`systems/<S>/<sub>/ask/`, `view/`), 4.3, 4.4, 4.5, 2.1 (`systems/<S>/shared/<module>`), D36.

Evidence: the border check takes the glue prefix `<m>` from the package's last directory name:

- `tools/evborders.py` lines 700-710: `glue_paths` wants `src/<basename>_glue.c`.
- Lines 490-497 and 520-521: `<m>` is `re.escape(module)`, and every glue item must match its template.
- The external symbols are `const ev_module <m>_module`, `<m>_emit_<entry>` and `<m>_read_<sel>`.
- `.state_bytes = sizeof(<m>_state)` (lines 616-620) also fixes the state type's name.

What follows in phase 3:

- `systems/venue/people/ask` and `systems/venue/reservations/ask` both define `ask_module` and `ask_emit_*`. The same
  holds for the two `view` modules.
- `systems/venue/shared/people` and `systems/venue/people/people` both define `people_module` and a type
  `people_state`. T603a's bench links both (4.3 lists `venue.people` among the people tests), so round 5 fails to
  compile. T605b links all of them.
- Host 5.1's listing names the ask's glue `people_ask_on_call_asked` and `people_ask_emit_people_remove`. In
  `systems/venue/people/ask/src/ask_glue.c` those are "not a glue item of section 5.2" (`glue-shape`).

D36 makes module *names* unique per system, but the C prefix comes from the directory, and the application is one
link. Phase 4 multiplies the clash:

- `sync`, `request` and `parse` in three connectors, and a subsystem also named `sync`;
- `shared/venue` in Money and in Outside;
- `shared/money` in Venue and in Outside;
- `shared/people` in Venue and in Front;
- `invoices/invoices` and `shared/invoices`.

The old and new `people_by_email` would also clash in any binary that links both runners (minor 7).

Smallest fix: give every module directory a basename unique across the application. Write
`<subsystem>_<role>` for ask and view modules (`systems/venue/people/people_ask`, `people_view`, `resv_ask`,
`resv_view`; this is host 5.1's prefix). Write `<system>_<word>` for shared modules (`systems/venue/shared/venue_people`,
`venue_calendar`, `systems/outside/shared/outside_venue` and so on). Do the same for connector modules
(`icash_sync`, `d1_parse`). Add a test or lint that refuses two module packages with one basename under one
application's roots. The alternative is a ruled change to `evborders.py` (`<m>` = `<subsystem>_<dir>`), a runtime
task that must merge before round 3.

### 3. blocker: Front's table at `systems/front/mcp/families` is a module to the border check

Where: D45, 4.5 (Front), 4.8 row "Front's table", T605d (round 4), T619a, T637a, T653a, T679a.

Evidence: `tools/evborders.py` `system_place` (lines 108-117) classifies a four-part path under `systems/` that is
not `catalog` as `module` of subsystem `mcp`. `package_findings` then runs `glue_findings`, which reports "module
has no src/families_glue.c" (`glue-shape`, line 708). A constant `declare_table` has no handlers, no descriptor and
no glue. Host 5.5 puts the demo's Front table in `systems/demo_front/system`.

Smallest fix: put Front's table in `systems/front/system/`, beside the instance whose `initial` it is. Then T605d
and the growth tasks T619a, T637a, T653a and T679a join the Front system chain (T605e, T634b, T650d, T676d) on that
one path. The other way is a runtime task that gives `evborders.py` a `table` path kind before round 4.

## Major

### 4. major: parity compares replies only, so a wrong stored fact that no reply prints passes

Where: 6.1 to 6.4, 7.3, T607b, T608a, T608b.

The twin runners compare reply text and `isError` per step (6.4). Dumps are compared only for a converted log
(T607b: "the phase3 seed"; T691a later). The state the new handlers write while they run a case is never compared
with the state the old app wrote for the same case. A fact with a wrong field, a missing `caller.gone` or a count
that drifts passes as long as no later read in the same case prints it. Finding 7(a) is one: `n_rejected`, which no
view prints. The dump tools already exist for both sides: T600b keeps its old log, and `tools/dump/new` folds any
raw file read-only.

Smallest fix: every parity task (T608a, T608b, T618a-d, T636a, T652a-g, T677a-d, T678a) ends each case by dumping
the old runner's log (`tools/dump/old`) and the new runner's file (`tools/dump/new`) and comparing them line for line,
with the dumps' own accepted-difference list. T600c keeps its file, as T600b does (`keeps_the_new_file`).

### 5. major: the tool and family rows cannot be checked byte for byte against what T600b writes

Where: 4.1 (tool rows "byte for byte as today", K4); 6.1 (T600b writes golden `tools/list` and `initialize`);
T601a-c `tool_rows_equal_golden`; T605d, T619a, T637a, T653a, T679a `rows_equal_registry_c`.

Evidence:

- The old server lists families, not tools (`lib/fmt/mcp/src/methods.c` lines 124-127).
- Each family entry is built from its actions' tools: `famlist.c` lines 46-66 (description from
  `mcpi_family_description`, a merged schema, annotations from `mcpi_family_flags`).
- So a tool's own title, description, schema bytes and flags never appear in the golden `tools/list`.
- A test under `systems/venue` or `systems/front` may not depend on `systems/club`: `tools/evborders.py` lines 324-332
  give `test-reaches-component` (decisions.md's T543 note found the same for `lib/view`). So
  `rows_equal_registry_c` cannot read `registry.c`.

Smallest fix: T600b also writes `tools/parity/golden/rows/`, a byte dump of the old registry:

- every `mcp_tool_t` of every toolset (name, title, description, schema, flags);
- every family (name, title, summary, order);
- every action (family, name, summary, tool);
- the server row.

T601a-c and the families tasks compare with those files. The golden `tools/list` stays the end-to-end check.

### 6. major: `people.answered` in the catalog has no `include_removed`, which the ask and the view need

Where:

- 4.3 catalog row `people.answered`, line 325: `call_request`, outcome, reason, person, holder, given flags;
- 4.3 ask rules, line 335: "A read emits `people.answered` (read, `include_removed`)";
- host 5.1: `answered.include_removed`, and the view's `People: 2 (1 active, 1 removed).` against `Active people: 1.`

T601b locks the catalog in round 3, before T603b and T603c (round 5). A field missing from a locked entry is a new
entry (D33, decision 23). Host 5.1's `people_ask_broken` also emits outcome `REFUSED` with "the module's
internal-failure text" as tail, which the row's tail description does not cover.

Smallest fix: add `include_removed` (range 0..1) to the row, and say that the tail of `REFUSED` with reason 0 is the
internal-failure text.

### 7. major: two caller rules of `people` differ from today's sign-in add

Where: 4.3 handler rules, lines 347-351; tests of T603a.

(a) "A refusal also emits `people.rejected` (request kind caller), as the old sign-in add did through `PEOPLE_ADD`,
so the fold's `n_rejected` matches." Today's add does not work that way:

- `systems/club/root/app/src/caller.c` lines 44 and 47 return "bad email" and "full" before any command exists;
- line 53 runs `PEOPLE_ADD` only after both checks pass.

So no `people.rejected` is stored for reasons 1 and 2, and the new handler would raise `n_rejected` where the old
does not. No reply shows it (finding 4).

(b) The old add refuses a caller whose stored name and email exceed 68 bytes:

- `people_make_add` returns false (`people_make.c` line 23, `PEOPLE_ADD_TEXT_BYTES` 68), and `caller.c` line 50
  answers "bad email".
- The name is stored empty when it equals the email's local part, so this hits only the reader client, named
  `Invoice reader` (14 bytes), with an email above 54 bytes.
- 4.3 carries D9's "one request even above 68 bytes" over to `caller.ask`, so the new handler admits that caller.

Smallest fix:

- `caller.ask` emits no `people.rejected` for a refusal decided before the add (reasons 1 and 2).
- A stored name plus email above 68 bytes is reason 1 on the caller path; otherwise list it as an accepted
  difference.
- Tests `a_refused_caller_stores_no_rejected_fact` and `a_reader_with_a_long_email_is_refused_as_today`.

### 8. major: T600c and T607b need the Venue mapping, which merges in their own round

Where: 11.1 rows T600c, T607b and round 10.

Evidence:

- T600c's test `starts_from_a_converted_seed` and T607b's test `old_and_new_dumps_of_the_phase3_seed_are_equal`
  both convert a seed of calendar, people and reservations. That needs T606b, and T607b also needs T600b's seed and
  T607a's old dump.
- T600c depends on T600a, T605f, T606a, T561 and T566. T607b depends on T602a, T602b, T604a and T605f. Neither names
  T606b.
- All three sit in round 10.

Smallest fix: T600c and T607b depend on T606b (and T607b on T600b and T607a), and move to round 11 with T608a and
T608b. T606b cannot move earlier: it needs T605f.

### 9. major: the old runner has no sign-in, and the case format cannot state the identity cases

Where: 6.1 (only the new side "Callers sign in"); T600a's step kinds; T600b; T608a ("identity (1546-1610) cases").

Evidence:

- The case step is "an MCP call (caller email, family, action, raw arguments)".
- The identity lines of `tools/mcp-conformance.sh` call with no identity header (`tcall id-none - list_people`),
  with a garbage token (`"raw:garbage"`) and by old tool name (`list_people`, `add_person`), not by family and action.
- The old app checks tokens against keys its `keysync` fetches over `app_https_t`. Unless the old runner runs log
  mode (which admits unchecked emails and so answers the identity cases differently), it needs the same issuer and
  keys as `hostsim`'s key fixture (T561).
- T561 merges in host round 17, while T600b is round 2.

Smallest fix:

- T600a's step gains a credential (none, a fixture token for an email, raw text) and a call form (family and action,
  or old tool name).
- The key fixture's keys and tokens become a data file that T600b (round 2) and T561 both use.
- T600b runs the old app in enforce mode and gains `a_fixture_token_signs_a_caller_in`.

### 10. major: the lake cannot drop rows it has already written

Where: section 8, lines 1033-1036, "At its next run it first checks that the last group it printed still ends with
that COMMIT and, if not, drops that group's rows from the batch before it is written".

The rows of the last group were printed in the previous run. That run's Parquet files were renamed, and its marks
moved past that group's `seq`s. The next run has nothing of that group in its batch to drop.

If the group is later cut (its COMMIT seen before it was synced, runtime 12.2 R6), the lake keeps its rows, and the
host reuses its `seq`s for other records. The lake then holds two rows for one (system, `seq`), and "nothing is lost
or repeated" is false.

Smallest fix: the printer never prints the last group of the file. It prints only groups followed by at least one
later byte of the file: the host writes group N+1 only after COMMIT N is synced (runtime 8.6). The last group then
waits one run. The test `a_last_group_whose_commit_changed_is_dropped` becomes
`the_last_group_waits_for_a_later_record`.

### 11. major: the removal order breaks the tree at step 5, and three tools are missing from it

Where: section 9 and T694a.

- `lib/fmt/keyset/BUCK` lines 47 and 59: its differential test depends on `//systems/club/access/keywire`.
  Section 9 deletes `systems/club/access` at step 5 (T697a) but the differential tests only at step 9 (T699a). The
  tree does not build after T697a (D31).
- `tools/bench/phase3` (T609a) runs the old side through `tools/parity/old` (4.9 M2) and counts old lines. It is in
  no removal step, so T695a breaks it.
- `tools/convert/check` (T691a: "dumps equal") uses `tools/dump/old`, which T695b deletes.
- T694a "switches the comparisons" to golden files, but its paths hold only `tools/parity/golden/`,
  `tools/dump/golden/` and the tag, not the packages it would switch.

Smallest fix:

- Delete each differential test in the step that deletes the module it tests (keyset's in T697a).
- Delete or freeze `tools/bench/phase3` in T695a.
- Give the switch of each comparing package (`tools/parity/cases/*`, `tools/convert/check`) its own task or path in
  T694a.

### 12. major: the 78 MB a day given to the owner (AH3) counts ticks only; an idle production server also polls

Where: 4.9 M3 ("ticks only", line 785), risk 4, section 12 Q3, `decisions.md` "For the owner: stored clock ticks".

The figure follows from 15 × 56 bytes (a 16-byte frame, a 32-byte head and the 8-byte `clock_tick`) plus a COMMIT
a second. That is right for ticks.

But with its connectors configured, an idle server keeps pulling (4.5, 4.7):

- d1: reservations every 60 s, calendar every 600 s, a reconcile every 3,600 s;
- icash: catalog every 600 s, receipts every 900 s when idle, a side pass every 600 s;
- viva: every 1,800 s when idle, wallets every 900 s.

Each pull now stores `<sub>.started`, `outcall.want`, `go`, `request`, `answered` (with an inline body or a blob
name), `result`, `done`, `<sub>.ended` and walk records. Today none of them is stored (section 0: "outside answers
are not stored"). The d1 reservation poll alone is 1,440 pulls a day. The owner's option (ticks only while a
conversation is open) does not touch these. Phase 3 cannot measure them, because it has no Outside.

Smallest fix:

- M3 adds a predicted row per connector: records and bytes per pull times pulls per day, from 4.7's periods.
- T677a-c measure them.
- The AH3 line in `decisions.md` says "ticks only; connector polls add N MB a day", with N stated.

### 13. major: the conversion check skips the new-only selectors, and the raised sets rest on a record never stored

Where: 7.1 "State that is not converted" ("a raiser's raised set comes from its converted `notify.raise` and the
delivered `notify.opened`"); 7.3 ("each of the 27 slices fed by stored facts"); the phase 5 exit ("for every
selector").

Evidence:

- `notify.raise` is `EV_EPHEMERAL` in the old log (`systems/club/notify/alerts/src/notify_types.c` line 10). No
  converted `notify.raise` exists.
- Today's raisers decide "raised before" from Front's notify slice (`payreq_watch.c` line 59, `notify_raised`).
- The new raisers decide it from their own sets (D13), which have no old slice. 7.3 prints no line for them.
- A wrong fold of the delivered `notify.opened` would raise every old notification again at the first tick after
  cut-over. The dumps miss it, and so do the read sweeps, which read Front's list, not the raisers' sets.

Smallest fix:

- 7.3 lists every new selector as compared, derived or starting empty.
- Each raiser's derived raised set is dumped and compared with `notify_raised` over every (kind, subject) of the old
  notify slice.
- T636a and T691a gain a case: a converted seed with open and done notifications, then a day of ticks, and no new
  notification.
- 7.1 is corrected to "from the delivered `notify.opened` and `notify.rejected`".

## Minor

### 14. minor: raisers re-forward on a refusal and reopen in the fold of an input

Where: D13, D40 ("raisers raise again"), 4.5 staff row ("a routed refusal raises again at once"), T613b.

Two problems:

- "At once" means the handler of `rt.step_refused` emits a new `notify.raise`: a forward in answer to a refusal. The
  T516c note in `decisions.md` names this ping-pong as what T3 and T4 forbid. The desk pattern answers and forwards
  nothing.
- D13's "the fold of `notify.rejected` ... marks it ... to raise again" reopens a conversation in the fold of an
  input. AE1 allows only "seen" there, and D38 only an end where nothing is owed.

Neither loses anything: the next tick's watch would raise again, as today.

Fix: the refusal handler marks the raise refused through its own record and emits nothing more. The next tick's
watch raises if the condition still holds. D38 then needs no exception.

### 15. minor: phase 3's re-send is opened by the fold of `rt.started`, not of an own record

Where: 4.3, "the fold of `rt.started` clears it first" and "opened by the fold of the own `people.seed_next` of the
start step".

After a refused start step, the cleared `{next 0, done 0}` already makes the next tick send from 0. So the input's
fold opens the conversation. That is harmless, and it is the behaviour the test wants, but the text contradicts
itself.

Fix: say that `{0, 0}` after `rt.started` is the open state.

### 16. minor: one T604a test does not prove its name, and one closing record is missing

Where: 4.4, line 449.

- `a_reply_this_module_does_not_know_still_completes_the_conversation` is described as a repeated `resv.fail`, which
  is `a_reply_after_a_stored_answer_is_not_answered`. T3 means a value the module does not know, for example an
  enumerated field of `resv.apply` or `resv.put` out of range in a stored record.
- 4.4's conversation table omits `resv.change_forgotten` (2.2 row 16) as a record that ends a waiting change.

### 17. minor: D42's rule and phase 3's calendar disagree

D42 and D23 say "one binding per subsystem whose catalog lists `clock`". T601a's catalog lists `clock`
(`lists_clock_call_and_declare`), but phase 3 binds only `people` and `reservations`, as it must: an unbound tick
input with no handler is `event-without-subscriber` in strict mode.

Fix: "per subsystem with an instance that handles `clock.tick`".

### 18. minor: the W1 workload meets the waiting-change cap, and M2 has no real-file runner

There is no Outside in phase 3, so every `reservations.update` leaves an outbound change waiting.
`RESV_CHANGES_CAP` is 256 (`systems/club/reservations/resv/resv.h` line 14). State which reservations W1 updates, so
that both sides keep writing and do not measure 50,000 refusals.

M2's "real file" rows also need a new side on a real disk, which the twin runners (`hostsim`, simulated) do not
give. Name the driver: `apps/club/clubd` with a client, or `hostsim` on a real-file port.

### 19. minor: the old and new runners must be separate binaries

The old `people_by_email` and its kin (`systems/club/people/people`) and the planned `venue.people` functions of 4.3
share names. A `tools/bench/phase3` that links both runners into one program does not link. Say that T609a runs
them as two processes.

### 20. minor: accepted differences have no matching rule

6.4 makes each accepted difference a prose line of `parity.md`. Say how a runner applies one: an exact case id, step,
old bytes and new bytes, with no pattern. Otherwise a broad line can hide a second difference in the same step.

### 21. minor: night figures in the converter need folded Money state

7.2 says one `sales.night_figures` per touched night is "computed by the new `sales` code after the night's last
converted fact". The frame of 7.1 has no plan and folds nothing. Name the mechanism, for example an `evreplay`
fold-only pass over the partial file, before T651a starts.

### 22. minor: smaller points

- 11.1: "Rounds 1 to 6 need only merged tasks" holds except T605c, as the text says. Round 4 then runs three tasks.
- 6.2: string coverage shows that an old expected string occurs in a new test, not that a test asserts it for the
  same input. The ported case names (D24) are the stronger check; say that the script also matches names.
- T694a's golden dumps of full-size synthetic logs: say where they live. They are hardly fixtures for a public
  repository.

## Checked and found right

- 4.8 marks:
  - phase 3: `cut` 4,202,584, `F` 9,502,944, `S` 13,705,480, `D` 20,971,520, `P` 34,677,000;
  - whole application: `F` 24,199,472, `S` 32,596,312, `D` 62,914,560, `P` 95,510,872.
  All recomputed by `runtime.md` 8.7's formula.
- Venue's routed envelope bound 2,228,784 and Money's 3,146,512, and Front's room of 58,128 bytes.
- 4.6 sums (80,400; phase 3 5,530 against 4,413) and 6.3's 656 + 3 + 39 = 698, with nine of them in phase 3.
- 4.3's worked code against `lib/view/args`, `lib/view/rows`, `lib/mod/call` and `lib/view/declare` as merged.
  `args_open`, `args_known`, `args_u64`, `args_bool`, `args_failing`, `argtext_person_name`,
  `argtext_person_email`, `rows_prepare`, `rows_fill`, `call_request`, `call_reply` and `declare_table_check` exist
  with the signatures used. The emit conventions (bool and commit for no tail, a tail pointer and commit by the
  handler) match the merged desk glue. The only gap is finding 6.
- A zero-instance calendar subsystem passes `evwire` (`evwire_args.c` line 53).
- `foreign-not-owned` looks only at a subsystem catalog's own `entries` (`evwire_catalogs.c` lines 113-139). So
  Venue's foreign `call.request_1` beside subsystem catalogs that list `call.asked` and `call.reply` passes, and
  Front's `mcp` catalog owns it.
- D39 and 4.10 against AH1: every count and every data time of the table; the watch modules compare local days
  (`payreq_watch.c`, `invoices_tick.c`, `monthcheck_watch.c`, `contracts_watch.c`).
- 4.5: every shape of every subsystem closes in a fold of an own or sibling record, apart from findings 14 and 15.

## Not checked

- 4.7's operation classes against the connector code, beyond the rows cited.
- The per-family argument difficulty codes of 4.5 against `arguments.md`.
- The phase 4 to 6 rows of section 11 beyond their dependencies on findings 1, 2, 3, 11 and 13.

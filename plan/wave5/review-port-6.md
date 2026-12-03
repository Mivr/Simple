# Second review of `plan/wave5/port.md` (revision 6)

*2026-12-03 · short second review (ruling AI1) · reviewed at `78e60b1` (`wave5`, which holds revision 6 at `4326fc7`
and the lead's scope edit `9f7ddb4`) · against `review-port-5.md` (findings 1 to 22), `rulings.md` AI1 to AI4 and the
merged code each finding cites*

## Verdict

**Yes: rounds 1 to 6 may start, all 22 tasks.** No new blocker. Every blocker and major of revision 5 is fixed or rightly
answered, and the fixes check out against the merged tools and code. Before the tasks are dispatched, the lead puts two
small edits into the task rows. They are not reasons to wait:

- T600b's paths gain `tools/parity/golden/` (N1).
- T600e's fixture gains the signed odd tokens that the identity cases and T600b's own test need (N2). This must be in
  the T600e brief, because the private key is thrown away when T600e ends.

Round 4 may run all four tasks: T605c's host tasks T530c and T534g are merged. The two new majors, N3 and N4, are in
phases 4 and 6 and stop nothing in phase 3.

Counts: earlier findings: 21 fixed, 1 fixed in part and rightly rejected in part (16); none not fixed and none wrongly
rejected. New findings: 0 blockers, 2 major, 4 minor.

## The earlier findings

| # | Earlier finding | Status | Evidence |
|---|---|---|---|
| 1 | blocker: no club scope lines | fixed | `port.md` lines 744-782 give the lines, and `9f7ddb4` applied them byte for byte to `tools/evscopes.toml`. On a scratch copy of `78e60b1`, all five checks of `wave5-check.sh` report 0 findings, and `evborders` notes that `apps/club` is not present. Packages added to the copy as rounds 2 to 4 would add them, all passing every check except a lock-hash mismatch caused by my renaming: a renamed demo catalog at `systems/venue/people/catalog` (lint 0), a table-only `systems/front/system` and `tools/convert/frame/frame.c` (`evlimits` checks it). A long function in `lib/fmt/euro/euro.c` is flagged, so the longer checked path wins over the exempt `lib/fmt`. |
| 2 | blocker: one C prefix for two modules | fixed | D50 (line 113) and every path in sections 2.1, 4.x and 11. I extracted the 89 module paths of section 11: no last name appears twice, and none is a library's name. No name meets `<m>_module`, `_state`, `_emit_`, `_read_` or `_on_` in non-test code under `lib/`, `apps/` or `systems/demo_*`. T600f (round 2) adds `module-basename-twice` before the first module round (round 4). See N5 for two meetings D50 misses. |
| 3 | blocker: Front's table is a "module" | fixed | D45 (line 108) and T605d (line 1340) put it in `systems/front/system/`. `evborders.py` `system_place` (lines 108-117) makes that path kind `system`, which gets no glue check (lines 750-753). In the scratch run, a table package there whose test depends on `//tools/parity/golden` gives 0 findings. |
| 4 | major: parity compares replies only | fixed | D18 (line 81); 6.1 (line 1028); 7.3's three classes (line 1184); every parity row compares the dumps after each case. This matches AI4. |
| 5 | major: no golden for tool and family rows | fixed | 6.1 (line 1009) and T600b's `writes_the_golden_rows`. The border claim holds: `library_rule` (lines 305-315) and `system_rule` (lines 335-349) look only at `lib/` and `systems/` dependencies, confirmed by the scratch run. See N1 for the path. |
| 6 | major: `people.answered` lacks `include_removed` | fixed | The catalog row at line 335 now carries `include_removed` and the reason-0 tail. This matches `host.md` lines 4534-4549 and 4601. |
| 7 | major: caller rules differ from `caller.c` | fixed | Lines 357-374 follow `systems/club/root/app/src/caller.c` lines 41-77 step for step: line 44 bad email, line 47 full, line 50 `people_make_add` (`people_make.c` lines 18-23, `PEOPLE_ADD_TEXT_BYTES` 68), and line 53 runs the command. `k_reader_name` is "Invoice reader" (14 bytes), so the 54/55-byte boundary is right. Both tests are named. |
| 8 | major: T600c and T607b need T606b | fixed | T600c and T607b depend on T606b (lines 1321 and 1347) and sit in round 10, after T606b's round 9. Every dependency of rounds 7 to 12 comes before its round. |
| 9 | major: the old runner has no sign-in | fixed (but see N2) | T600a's step names a credential and a form (line 1319); T600e adds the key data; T600b runs in enforce mode. The old app does have that mode: `app.h` line 85, `access.c` lines 86-102 (`ACCESS_ISSUER`, enforce by default). |
| 10 | major: the lake cannot take back rows | fixed | Section 8 (line 1214): the last group waits for a later byte. This is sound against `runtime.md` 8.6 steps 4 to 6, where group N+1 is written only after COMMIT N's sync and a failed commit truncates to the synced end. `lib/rt/rawfile` does no preallocation, so no zero tail can pass for a later byte. |
| 11 | major: removal breaks the tree; tools missing | fixed as named | Section 9 rows 1 and 5 (lines 1251 and 1255). Keyset's `BUCK` lines 44-48 and 56-60 are the only `//systems/club` dependency outside `systems/club`, checked by a search. T694a switches `tools/parity/case`, `tools/convert/check` and `tools/parity/readsweep`. But the converter's own layout test was missed (N4). |
| 12 | major: idle growth counts ticks only | fixed | 4.9 M3b (line 890). I recomputed the rows: d1 25.5 MB, icash 31.3 MB and viva 0.55 MB, about 57 MB a day in all. Q1 asks the lead to carry it into the AH3 line. |
| 13 | major: new-only selectors unchecked; raise never stored | fixed | 7.1 (line 1120) and 7.3's derived class compared with `notify_raised`. The comparisons are in T617c, T651d and T678b; T636a and T691a run the day of ticks. |
| 14 | minor: raisers forward on a refusal | fixed | D13 (line 76), D40 and 4.5 use the own `<sub>.raise_refused`, which forwards nothing. The test is in T613b. |
| 15 | minor: re-send opened by `rt.started` | fixed | Line 380 says `{0, 0}` is the open state. |
| 16 | minor: misnamed test; `change_forgotten` | part 1 fixed; part 2 rightly rejected | Part 1: line 493. Old `kind` must be 0 (`resv_react_outcome.c` line 66), so any nonzero stored value is out of range. Part 2: `resv_react_request.c` lines 77-95 forget only an `APPLIED` change, or else a `FAILED` one, or else refuse `CHANGES_FULL`; a waiting change is never forgotten. |
| 17 | minor: D42 and the calendar disagree | fixed | D23 (line 86) and D42 (line 105) both say "with an instance that handles `clock.tick`". |
| 18 | minor: W1 hits the change cap; no real-file runner | fixed | W1 (line 851) uses 125 distinct reservations a run, under `RESV_CHANGES_CAP` 256, from a seed of 2,000 (under `RESV_CAP` 2,048). The real-file rows depend on host request R5, with a stated fallback. |
| 19 | minor: separate binaries | fixed | Line 1024; T609a `old_and_new_run_as_two_processes`. |
| 20 | minor: no matching rule for accepted differences | fixed | Line 1072: an exact (case, step, old, new) entry, tested in T600a. |
| 21 | minor: night figures need folded state | fixed | Line 1164. `evreplay` has `fold_only` (`lib/rt/evreplay/evreplay.h` line 49), and `runtime.md` lets `fold_only` read a begun import with no ended mark (`EVREPLAY_IMPORT ... unless fold_only`). |
| 22 | minor: round 4, coverage, golden place | fixed | Line 1352; line 1039 (coverage by name and by string in that case); section 9 (full-size goldens under `/data/simple-cache/golden/`, only hashes committed). |

## New findings

### N1. minor: T600b writes `tools/parity/golden/`, which is in no task's paths

T600b's tests `writes_golden_tools_list_and_initialize` and `writes_the_golden_rows` write under
`tools/parity/golden/` (6.1, line 1009). The catalog and table tasks of round 3 and later, T600c and T600d all depend on a
target there. But T600b's paths (line 1320, and the round table) hold only `tools/parity/old/`.

Smallest fix: T600b's paths are `tools/parity/old/` and `tools/parity/golden/`, the second with its `BUCK` exporting the
golden files. In the same way, give `tools/parity/accepted/<family>.txt` to the cases task of each family (T608b for
reservations); today that directory is in no row either.

### N2. minor: the key fixture cannot serve the identity cases as T608a translates them

The identity lines of `tools/mcp-conformance.sh` (1546-1610) use `token_with`, which sends unsigned tokens (lines
817-821). The conformance script expects log mode. In enforce mode, which 6.1 prescribes for both runners, every one of
those tokens is a forged token. So `id-badmail` (a token whose email claim is "not an address") would never reach the
email check it is meant to test: caller rule 2, `caller.c` line 44. T600b's own test `a_token_of_another_key_is_refused`
also needs a token signed by a key that is not in the JWKS. T600e's list (line 1323, 6.1) holds only valid tokens for the
fixture emails, and its private key is not kept, so no later task can make these tokens.

Smallest fix: T600e also pre-signs, with the fixture key:

- a token with `email` "not an address";
- tokens with no email claim, with `email` 42, and with an array payload;

plus one token signed by a second key that is then thrown away. It adds a test `every_identity_case_token_is_present`.
T608a uses these tokens for the cases whose intent needs a valid signature, and the unsigned ones where the script's
intent is "malformed".

### N3. major (phase 4): Front's table and the system declarations break `club_wiring_test` between two merges

After T605f, `apps/club/app` links every system's declaration. D44 (line 107) makes its test require
`declare_tables_check` to return `DECLARE_OK`: every action names a declared tool, and every tool is run by exactly one
action. The two halves land in separate merges:

- T619a (line 1409, Front's table with calendar, shifts, labour and feedback actions) depends only on T605e, T610a and
  T610b.
- T616b (line 1403, Venue's `declare.rows` for those subsystems) is a separate merge.

Whichever lands first, the tree's `club_wiring_test` fails with `DECLARE_E_UNRUN` until both, and T616c, have merged. The
same holds for T650d against T650b and for T676d against T676b. T650d (line 1469) also binds `mcpserve.serve`'s slot 1 to
`call.request_2` before T650c adds Money's routes, so the emitted kind has no route: `event-without-subscriber`, the
finding D45 itself cites. D44's "this holds at every port step" is true per step, not per merge.

This was already in revision 5. It is not phase 3's problem: T605b, T605d and T605e land before `apps/club/app` exists in
round 8.

Smallest fix: state in 11.2, 11.4 and 11.5 that the lead merges each triple as one batch, with one merge check after the
last: T616b + T619a + T616c, T650b + T650d + T650c, and T676b + T676d + T676c. Or make T619a, T650d and T676d depend on
their system's declaration task and have the app task merge immediately after.

### N4. major (phase 6): the converter's layout test depends on old headers, and no removal step handles it

T606b's test `vendored_layouts_equal_old_headers` (line 1345) compares the `old_` structs with the old headers, so it
depends on `systems/club` packages. Section 9 deletes the old Venue modules in T698b. Line 1264 says "T694a's switch
leaves no other" dependency on `systems/club`, and T694a's `no_package_runs_the_old_side` (line 1516) excepts only
keyset's and euro's differential tests. So T694a's own test fails, and T698b breaks `tools/convert/venue`. The money and
books mappings (T651a-d) have the same problem if they carry the same test.

Smallest fix: name these tests beside keyset's and euro's. Each is deleted in the step that deletes the old module it
compares with (T698b for venue, T698a for money and books), and is excepted in `no_package_runs_the_old_side`. The
vendored structs keep their `_Static_assert`s on their own constants.

### N5. minor: D50's "they meet only where..." misses two meetings

- **Module against module.** Two modules meet when one is named `<m>` and the other `<m>_<word>`: `resv` and
  `resv_change`, `people` and `people_ask` and `people_view`, `invoices` and `invoices_ask`. If `resv` ever had a selector
  named `change`, its part type `resv_change` and its fold handlers `resv_change_on_*` would collide with
  `resv_change`'s own `resv_change_on_*`. The old slice's array is `change[]` (`resv.h` line 232), so the name is a
  natural choice.
- **Entry against module.** D50 says "no entry named in this file does" meet a module. But `d1.parse_next` beside module
  `d1_parse`, and `viva.parse_next` beside `viva_parse`, fit D50's own rule: the module is `<subsystem>_<word>`, and the
  entry word begins with `<word>_`.

Neither collides unless a module picks the wrong selector name, and `module-basename-twice` (T600f) catches neither.

Smallest fix: add to D50 that a module `<m>` has no selector named `<word>` where a sibling `<m>_<word>` exists. T604a
names its selectors (not `change`), and T673c and T674c avoid a selector named `next`.

### N6. minor: `host.md` 5.3 still names the old path

`host.md` line 4587 reads "the test table of `systems/venue/people/view/tests`". T603c is told to use "host 5.3's
table", and its path is `people_view`. `port.md` binds, but the lead should correct host 5.3 when the host design is next
touched (alongside R6).

## Phase 3 rows T600a to T609a, checked again

- **Paths.** Every path exists or is created by the row itself or by an earlier round. `tools/parity/golden/` is the
  exception (N1).
- **Round shape.** No two tasks of a round share a path. Rounds 1 to 6 hold 4, 3, 4, 4, 4 and 3 tasks, 22 in all, and 32
  tasks in 12 rounds.
- **Unique names.** Every module directory in phase 3 has a unique last name: `venue_calendar`, `venue_people`,
  `people`, `people_ask`, `people_view`, `resv`, `resv_change`, `reservations_ask` and `reservations_view`.
- **Merged headers.** Every header a phase 3 row needs is merged or made earlier:
  - library catalogs: `lib/mod/{clock,io,http,call,declare,endpoints,caller,mcpserve,signin,outcall}/catalog`, including
    `call_request_1_entry` and `endpoints_verdict`;
  - argument readers: `argtext_person_name`, `argtext_person_email`, `args_open`, `args_u64`, `args_bool` and
    `args_fail`;
  - views: `rows_prepare`, `rows_fill`, `rows_text_spaced` and `rows_text_masked`;
  - Front's table: `declare_table_check`, and `declare_family`, `_action`, `_server` and `_endpoint` (`lib/view/declare`);
  - the bench kit: `evtest_kit_refold`, `_step`, `_deliver` and `system_number`;
  - module contract: `ev_view_system` and `ev_view_blob`;
  - `fold_only`, and `lib/io/rs256` for T600e;
  - merged tasks: T511 to T522, T516c, T517c, T521 to T521d, T530a to T534g, T540a to T541c, T542 and T555.
- **Waiting.** T605b (T557) and T605f (T542b, T564) are not merged; they wait, as the rows say.

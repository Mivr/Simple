# Cutover readiness: wave5 (CU13, sb1, 2026-12-12)

## The candidate

wave5 = `6cb037a4f659fcef42954d3ec83f64ebf4889c66` (6cb037a4), fast-forwarded from d47dd36f with the lead's approval
(CU13 point 3): 99 commits of P751 and sint2's commits as they were, no merge commit. The commit that adds this note
(branch `sb1/cutover-readiness`) touches only plan pages: this one, the CU13 notes and the ruling.

## Whole tree under the lock (on 6cb037a4)

| Mode | Tests | Passed | Not passed |
|---|---|---|---|
| release | 22,728 | 22,721 | 7 |
| san | 22,728 | 22,720 | 8 |

wave5-check: 7 of 7 checks passed against origin/main.

Failing targets, each with its reason:

| Target | Cases | Mode | Reason |
|---|---|---|---|
| `//tools/parity/cases/d1:d1_new_test` | `pull_cold`, `website_missing` | both | Explained (CU11, CU12): the extra first warm poll after the cold pull is the case's last poll of the call, so it has no warm neighbour for the unanswered-repeat class; a longer case would mean re-recording the old side. The fifth lead slot stays free. |
| `//tools/parity/new:new_access_test` | `scripted_answers_reach_the_key_fetch` | both | P767, known: a sign-in check is refused while the keys fetch is in flight. |
| `//tools/parity/cases/feedback:feedback_new_get_test` | `get_cases_pass_the_comparison` | both | P767, known. |
| `//tools/parity/cases/feedback:feedback_new_list_test` | `list_cases_pass_the_comparison` | both | P767, known. |
| `//tools/loggen:loggen_smoke_new_test` | `the_new_runner_gives_the_golden_transcript` | both | P767, known (fourth target, CU13): steps 17 to 31 get "Refused: the server cannot check sign-ins right now. Try again in a minute.", which shifts the later R-numbers (4,167 bytes against 4,942). P767's acceptance: the smoke transcript byte-identical to the old one. |
| `//tools/bench/phase3:phase3_replay_test` | `a_verifying_replay_of_a_club_file_is_same` | both | Load-only flake: timed out at 10 s at host load 218 on 32 cores. Alone (load 28 to 35): passes, 8.9 s san and 9.0 s release. Too thin for a known cost (CU13 point 4): the first post-cutover item, P768 first. The timeout stays. |
| `//apps/club/clubd:people_test` | `serves_people_over_mcp_in_simulation` | san | Load-only flake: timed out at 10 s at the same load. Alone (load 28 to 35): passes, 5.8 s san and 7.2 s release. |

## P751 summary (cutover notes)

P751 switched the parity runner to the asked clock, which answers outside calls inline. Trial: 846/850 targets.
Differences are accepted only by written entries in these classes:
- end settle: a stamp moved forward to the step's settle end;
- boot lead: a stamp, or now a formatted local minute, the new run wrote inside its start rest, moved back by exactly the boot lead;
- forward-at calm landing;
- poll phase: one offset per call series of polls;
- poll-edge: a poll at the case's edge that one side lacks;
- restart cut: a pull cut short by a restart, in cases that have a restart;
- unanswered-repeat: d1 only, one per case; one unanswered status-0 poll whose nearest same-call neighbour (never the cold empty-cursor poll) has the same request.
Lead entries, 4 of 5 cases, each with a ruling and a cause:
- icash receipt_in_the_drift (CU8): 14 s of restart rest plus 3 s of outcall pacing;
- sync now_all (CU8): 3 s of outcall pacing;
- icash login_retries (CU10): two-tick outcall pacing plus retry, each hop the back-off plus 4 s;
- d1 want_restart (CU11): the interrupted pull resumes once changed is answered (CU9 point 1); the harness never answers changed, and the d1 head-of-line rule (P769) keeps the stream waiting.
The pacing itself is product code: sync modules and the outcall queue act only on clock ticks. It is accepted for the cutover.
Still failing:
- d1_new pull_cold and website_missing: an extra first warm poll after the cold pull has no warm neighbour inside the case.
- P767: new_access scripted_answers_reach_the_key_fetch, and feedback_new_get/list. Sign-in does not wait for the keys fetch. This is a known product finding, to be fixed after the cutover by the driver hold.
Post-cutover items:
- P766: known resumes (sint2);
- P767: sign-in waits for the keys fetch;
- P768: the state guard's cost per step (sint);
- P769: a failing d1 stream backs off on its own instead of blocking the others;
- P770: outside calls go back to back, with a per-service minimum interval (1 s by default) set by events. Its acceptance check is that the lead entries become plain matches.

## Post-cutover items, in order

1. P768: the state guard's cost per step (sint), first, because `phase3_replay` passes alone at 8.9 to 9.0 s against
   the 10 s timeout (CU13 point 4). The timeout is not raised.
2. P766: known resumes (sint2).
3. P767: a sign-in check waits for the keys fetch in flight (`plan/wave5/p767-signin-waits-for-fetch.md`; sint2,
   `sint/P767-signin-waits`). Acceptance: `new_access`, `feedback_new_get`, `feedback_new_list` and `loggen_smoke_new`
   pass, the smoke transcript byte-identical to the old one.
4. P769: a failing d1 stream backs off on its own instead of blocking the others
   (`plan/wave5/p769-d1-stream-backs-off-alone.md`).
5. P770: outside calls back to back, a per-service minimum interval (1 s by default) set by events
   (`plan/wave5/p770-outside-calls-back-to-back.md`). Acceptance: the four lead entries become plain matches.

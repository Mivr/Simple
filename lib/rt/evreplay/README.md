# evreplay: verification replay of a raw event file

`evreplay_run` opens a raw event file read-only, builds a plan of its own from the application it is given (strict
mode), and re-runs every step stored in the file with today's code, comparing each produced record with the stored
one byte for byte. It never writes the file, the poison mark or anything else: it opens with `read_only`, so a
torn tail is reported and not cut, and a poison mark does not stop it. It allocates nothing, uses no recursion and
keeps all its working memory in the caller's `memory`. `evreplay.h` is section 3.11 of
`plan/wave5/runtime.md` plus the two lines of T520b (`unrouted_step` and its padding); the contract is section 10.2 and
10.3 there.

Source files, by concern: `src/evreplay_run.c` (memory, configuration, plan, open, report), `src/evreplay_walk.c`
(the visit, stored-record checks, end of the walk), `src/evreplay_step.c` (re-running a step and comparing),
`src/evreplay_fold.c` (folding stored records, the refold after a refusal), `src/evreplay_link.c` (`evlink`,
IMPORT marks, pending), `src/evreplay_report.c` (result mapping, report fields), `src/evreplay_query.c` (states
and numbers after a replay).

## What it proves and what it does not

A replay that ends `EVREPLAY_SAME` proves that:

- every committed group of the file is intact (CRC, framing, group commits), apart from a torn tail it reports;
- the systems and catalogs of every OPEN record match the build (section 8.5), and every routed record was
  delivered in the order, with the kind and with the bytes the routes of the OPEN in force require;
- every step outside the imported range, re-run by today's code on the state folded from all earlier records,
  produces exactly the stored records, CRCs included, and no step crosses a group or is left unfinished;
- therefore the states replay ends with equal the fold of the file, which is what a host recovers.

A step that read blobs is re-run with the blob function of `evreplay_config`, under the host's rule of two blob
windows per handler call (`lib/rt/evstep/README.md` "Blobs"): a step the host refused with `EV_REFUSED_BLOB_WINDOWS`
is refused the same way and replays `SAME` (`evreplay_steps_test.c`, `replay_refuses_a_third_window_as_the_host_did`).

It does not prove:

- anything about the imported range beyond layout and `seq`: its records are folded, not re-run, and the links
  inside it are not checked (section 10.3);
- that a driver input is the one the outside world sent: the stored input is taken as given, so an input whose
  payload or stamp was changed and resealed still replays the same when its outputs do not depend on the change;
- anything about the fields of an OPEN record that only the host uses to place cursors or outlet sets beyond what
  `evlink_apply` checks (positions are checked not to skip a routed record, not to be exact);
- that the torn tail held nothing of value, or that records not yet delivered (`pending`) will ever be;
- anything about the steps of removed routes beyond layout, `seq` and links: they are folded, not re-run, and
  `report.unrouted` counts their records;
- anything when `fold_only` is set: then no step is re-run (below).

## The handle's state fields

- `in_step`: a step has been re-run and its produced records are being compared with the stored ones.
- `refused`: the step being compared was refused by `evstep_run`; at its end the system's states are refolded.
- `unrouted_step`: the records that follow belong to the step of a removed route and are folded, not re-run; cleared
  by any record that does not continue that step and by the end of the group.
- `unrouted_reserved`: padding, zero.

All are zero when `evreplay_run` starts, whatever the handle held before.

## The walk

1. Check the configuration and compute the memory it needs; build the plan in strict mode (`WIRING` when it does
   not build); zero the step area; start `evlink` in replay mode (recovery mode with `fold_only`).
2. Open the file with `rawfile_open`, `read_only`, `group_max` = `group_bytes`; `rawfile` checks the header, the
   records and the group commits, and visits each record of a committed group after its COMMIT.
3. For each EVENT or RECEIVED record: its system must be in the build (`SYSTEMS`); its kind must have an entry
   there and pass `evcat_layout`, and its `seq` must be the system's next number (`SEQUENCE`).
4. Inside a step: compare the record with the next produced record, bytes 4 onward first and the CRC last
   (`DIFFERENT` with the first differing byte); a record of another group is `DIFFERENT` at byte 0. Then apply it to
   `evlink`. When every produced record has been matched the step ends; after a refused step, the system's states
   are cleared and refolded from byte 64 to the end of that step.
5. Outside a step, every record goes to `evlink_apply` first (OPEN and IMPORT records end there; an ended IMPORT
   mark's last `seq` of each system must equal the last one walked, `SEQUENCE`).
6. An EVENT or RECEIVED record inside the imported range, or any with `fold_only`, is folded with `evstep_fold`
   and counted in `imported` when in the range.
7. Otherwise it must start a step: an EVENT with `cause` 0 or a RECEIVED (`ORPHAN` otherwise). `evstep_run` runs
   it as a stored input at the record's place in its group, with `check_states`. A RECEIVED whose route this build
   removed (the OPEN in force had it) is not an input any more (`EVSTEP_NOT_INPUT`): it is folded together with
   the EVENT records with a `cause` that follow it directly in the same system and group, the outputs the old
   build's step wrote; each goes through `evlink_apply` (so outputs routed onward are still delivered and checked),
   none is re-run, the step counts in `steps` and every record of it in `unrouted`. Any other `EVSTEP_NOT_INPUT`
   (an EVENT with `cause` 0) is `ORPHAN`.
8. At the end: a step still open is `DIFFERENT` at the offset where its next record should have been; a begun
   import without an ended mark is `IMPORT` (not with `fold_only`); then routed records not yet delivered are
   counted into `pending`.

## Results

| Result | Meaning | What the operator should conclude |
|---|---|---|
| `SAME` | every check passed | with `unrouted` 0, today's code reproduces the file; with `unrouted` N, it reproduces it apart from N records of steps of removed routes, folded and not re-run; `evreplay_state` gives the recovered states |
| `ARG` | a NULL or misaligned pointer, an empty or long name, a group or window size out of range, a system whose step does not fit a group, a file whose `group_max` exceeds `group_bytes` | fix the call; the file was not judged |
| `MEMORY` | `memory_bytes` below `evreplay_memory_bytes`, or plan tables too small | give more memory or larger tables |
| `WIRING` | the application does not build in strict mode; `report.wiring` says why | fix the application; the file was not read |
| `MISSING` | the file does not exist | check the name and the directory |
| `POISONED` | the guard says the file was poisoned in this process | a host failed a write; replay a copy after a restart |
| `IO` | a read failed | the storage failed; retry, then check the disk |
| `CORRUPT` | the header, a record, a CRC or a group commit is damaged, or an IMPORT body is malformed | the bytes on disk are not what a host wrote; restore from a copy |
| `CATALOG` | a catalog head of an OPEN record differs from the build's | the catalogs changed incompatibly since the file was written |
| `SYSTEMS` | a system name of an OPEN record, or a record's system number, does not match the build | the application's systems changed, or the file belongs to another application |
| `SEQUENCE` | a kind unknown to its system, a payload failing `evcat_layout`, a `seq` not next, IMPORT marks out of order, an ended mark whose last `seq` differs | the stream was edited or written by something other than a host or the converter |
| `ORPHAN` | a record outside a step that cannot start one (an EVENT with a `cause`), or a stored record left over after a step | the old code emitted something today's code does not, or records were inserted |
| `LINK` | a RECEIVED record not the next routed record, with the wrong kind or bytes, or with its origin in its own group, or an OPEN position past a routed record; `report.links` says which | delivery was wrong or the file was edited; the cursor of `report.system` is at fault |
| `IMPORT` | the file begins with an IMPORT mark and has no ended mark | the conversion did not finish; replay with `fold_only` to see its states |
| `DIFFERENT` | a re-run step produced other bytes, crossed a group, or did not finish | today's code would not write this file; see the difference report |

## The imported range and `fold_only`

A converted file begins with a begun IMPORT mark and ends its imported range with an ended mark. Every EVENT and
RECEIVED record before the ended mark (while `evlink_last_step_group` is 0) is checked for system, layout and `seq`
and folded; nothing is re-run and no link is checked. `report.imported` counts these records (the marks are not
counted). The ended mark lists each system's last `seq`, and replay checks them against the records it walked. A
file without IMPORT marks is replayed in full.

With `fold_only`, every record is treated as imported: checked, folded, never re-run; `evlink` runs in recovery mode
(identities and IMPORT order still checked, delivery not), and an unfinished import is not an error. The states it
ends with are the states a host recovers, so `fold_only` answers "what does this file hold" for files replay
cannot judge yet.

`verify_from` and `verify_to` (file offsets; 0 and 0 verify the whole file) bound which steps are re-run: a step whose
first record lies in a group that begins before `verify_from`, or at or after a nonzero `verify_to`, is folded like an
imported record, every other step is re-run and compared. Every record is still checked for system, layout and `seq`,
and `evlink` still runs in replay mode over the whole file, so a changed record outside the window fails its link
(`LINK`), not the comparison. Windows that meet end to end re-run every step once between them; a test that is too
slow to verify a whole file in one go splits it into such rounds (P764). `evreplay_window_test` holds the cases.

## The difference report

On `DIFFERENT` (and on every failure of a record) the report names:

- `system` (index) and `step_seq`: the step being compared (the input's `seq`);
- `offset`: the file offset of the stored record that differs, or where the missing record should be;
- `byte`: the first differing byte inside that record (0 for a record of another group or a missing one; 0 to 3
  only when nothing but the CRC differs);
- `steps`, `records`, `imported`, `unrouted` so far, and `links` when `evlink` refused the record.

On `SAME`, `system`, `step_seq`, `offset` and `byte` are 0, and `torn_bytes`, `pending` and `unrouted` hold the
tail, the undelivered count and the records of removed routes folded without a re-run.

## A plan built once (`evreplay_plan`, ruling CJ1)

`evreplay_plan(replay, application, tables, wiring)` clears the handle and builds its plan exactly as a run does
(`evplan_build` in strict mode, so `evreach_check` and with it `evwire_check` and `evcat_check` of every catalog);
`wiring` gets the same report a run would hold. Only on `SAME` is the handle marked planned (`planned` holds `EVREPLAY_PLANNED`; a dirty handle holds anything
else and counts as unplanned). A later
`evreplay_run` on that handle with the same application and the same tables (pointers and caps) keeps the plan,
clears every state to its initial value as a build does, and copies the planned wiring report into its own report;
everything else in the handle is cleared as before. A run with another application or other tables clears the whole
handle and builds its own plan. The plan is evreplay's own check: no caller can hand in a plan, and a run never
starts without one that passed. A failed run keeps the plan, but the accessors still answer only after `SAME`.
Tests: `tests/evreplay_plan_test.c` (a planned handle gives the counts, `seq` and states of fresh runs, fold-only
and full, twice; other tables or another application rebuild; a failed plan is not kept).

## Memory

`evreplay_memory_bytes` is `2 × round8(group_bytes + 40) + (systems + 1) × window_bytes`: the step area (one group
and its COMMIT), the walk buffer `rawfile_open` reads groups into (the two cannot share, because steps are re-run
while the walk buffer still holds the group), one cursor window per system for `evlink`, and one spare window for the
refold and the import check. `scratch` is passed to the handlers. Nothing else is used: the `evreplay` value, the
plan tables and the guard are the caller's. Stack frames are below 512 bytes.

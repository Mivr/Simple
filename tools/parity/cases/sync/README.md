# tools/parity/cases/sync: the sync family parity kit (T677d)

The parity proof of `plan/wave5/port.md` (T677d) for Outside's `sync` family (`get_sync_status`, `sync_now`) with all
three connectors configured at once (iCash, D1, Viva), scripted answers for each, and the Outside border check. No case
touches the network; `venue.txt` joins the three kits' invented venues and the bodies are copies of theirs
(`cases/bodies/<service>_*`).

## How a case is judged

As in the connector kits (`tools/parity/cases/icash`, `d1`, `viva`): the old bundle is committed (`sycase_golden
<case>`), `sync_old_test` requires it again, and `sync_new_test` compares the new bundle with `casecmp_run` and the
entries of `tools/parity/accepted/sync.txt`, then scans the raw file and the lake for every canary of the three
services (the credentials text and the exchange log are the positive controls). With three services the exchange
lines are written grouped by service, in each service's own order (`sycase_put_exchanges`), because the two sides
interleave independent services differently (the old side chains a pull in one instant, the new side sends one call a
tick per service); within a service the order is compared as it is.

The answers of a case are queued first and a `crash` step follows, so both sides start at the same case time; every
case queues answers for the website's change reads of each minute, so no unanswered read moves a failure minute.

## Cases (`cases/`)

| Case | What it covers |
|---|---|
| `status_all` | the three pulls at a start and `get_sync_status` for the four outside systems |
| `now_all` | `sync_now {}` after the start: every system pulls once more |
| `now_pos` | `sync_now {"system":"POS"}` (ASCII case ignored): only the point of sale pulls again |
| `arguments` | the refusals of both tools in the old order: unknown and empty names, a name with a space, a number, null, an unknown key before and after `system`, `systems`, an argument to `get_sync_status`, a 70-byte key cut to 64 |

## Differences found

None but timing: the entries of `tools/parity/accepted/sync.txt` are kind 5 of port.md 6.4, the same as those of the
connector kits (a receipt listing's window start, the money taken mark of the pass, a Viva window end that is "now",
a few seconds apart), accepted by the lead on 2026-12-11.

## The Outside border check

`tools/evborders.py` in the merge check (`tools/wave5-check.sh`, 7 of 7 at this kit's commit) reports no dependency
across Outside's border other than external events.

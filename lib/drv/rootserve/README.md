# rootserve: the composition root's places, drivers, settling and turns

A part of the composition root (`lib/drv/root`), split from it under the gate's driver cap of 1,000 lines (P723).
Everything here works on a `root_crew` (`lib/drv/rootsetup`). External names keep the `root_` prefix.

| File | What it holds |
|---|---|
| `src/rootserve_places.c` | `root_places_open` (the data directory, the lock `<dir>/events.raw.lock`, `<dir>/blobs`), `root_hosting_prepare` (the hosting config over `events.raw`, `reserve_bytes` = `evhost_drain_bytes`, `refusal_limit` 8), `root_push_mark` |
| `src/rootserve_drivers.c` | `root_drivers_init`: the blob, HTTPS and socket drivers, the slot table filled, the loop |
| `src/rootserve_open.c` | `root_events_open`: `evhost_open`, the poisoned and locked lines, the cut line |
| `src/rootserve_settle.c` | `root_settle`: the issuer push, the settings, the run until idle (at most four exchanges), the endpoint table check |
| `src/rootserve_settings.c` | `root_settings_check` (step 2, no state), `root_settings_push` (after the issuer, against the folded state; one inlet each), the retry, held and stop-cause reads of the setting inlets |
| `src/rootserve_turn.c` | `root_turn_one`, `root_serve_all` (the listen line, then turns), the low-space lines, the host stop line, `root_exit` (the one exit path) |

The behaviour and every text are those of `lib/drv/root/README.md` ("The start, in order", steps 4 to 8, and
"Serving and exits").

## Tests

Through the root: `root_open_test`, `root_start_test`, `root_settings_test`, `root_space_test`, `root_exit_test`, `root_drop_test`,
`root_lock_test` and the rest in `lib/drv/root/tests`.

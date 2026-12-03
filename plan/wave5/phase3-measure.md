# Phase 3 measurement

## M1. Code lines

| Set | Packages | Old | Predicted (4.6) | Measured | Of it glue | Old test lines | Measured test lines |
|---|---|---|---|---|---|---|---|
| people | old `people/people`, `people/peopletool`, `root/app/src/caller.c`; new `systems/venue/people/{catalog,people,people_ask,people_view}`, `systems/venue/shared/venue_people` | 1,181 | 1,590 | 2,002 | 506 | 2,829 | 6,100 |
| reservations | old `reservations/resv`, `reservations/resvtool`; new `systems/venue/reservations/{catalog,resv,resv_change,reservations_ask,reservations_view}` | 3,232 | 3,940 | 4,488 | 688 | 4,746 | 9,706 |
| both |  | 4,413 | 5,530 | 6,490 | 1,194 | 7,575 | 15,806 |
| also reported, not compared | `systems/venue/calendar/catalog`, `systems/venue/shared/venue_calendar`, `systems/venue/foreign`, `systems/venue/system`, `systems/front/**` (Front's table in `systems/front/system` included), `apps/club/**` | — | — | 1,907 | 111 | — | 6,377 |

## M2. Speed

| Figure | Old | New | Ratio |
|---|---|---|---|
| W1 calls per second, simulated file system | 7,060 | 2,506 | 0.35 |
| W1 calls per second, real file | 347 | 22 | 0.06 |
| W2 calls per second, simulated file system | 6,058 | 1,572 | 0.26 |
| stored records per W1 call (EVENT and RECEIVED records; the old log's records) | 2.0 | 18.8 | 9.41 |
| nanoseconds per stored record, W1, simulated | 70,826 | 21,199 | 0.30 |
| replay of the W1 file: records per second (old `hub_replay` of the old log; new `evreplay_run` verifying, and `fold_only`) | 70,204 | verifying 117; `fold_only` 103,465 | 0.0017; 1.47 |
| refold of the W1 file: milliseconds per MiB (`evhost_open`) | 143.6 | 54.8 | 0.38 |

## M3. Stored bytes

| Figure | Old | New | Predicted | Ratio |
|---|---|---|---|---|
| bytes per `people.update` | 208 | 2,050 | about 2,200 against 312 | 9.86 |
| bytes per `reservations.book` | 312 | 4,394 | about 3,000 against 416 | 14.08 |
| bytes per read call (`people.list`) | 0 | 32,566 | about 1,500 | — |
| bytes per `people.add` | 210 | 1,752 | — | 8.36 |
| bytes per `people.remove` | 208 | 1,956 | — | 9.41 |
| bytes per `reservations.list` | 0 | 28,918 | — | — |
| bytes per `reservations.get` | 0 | 3,174 | — | — |
| bytes per `reservations.update` | 208 | 3,959 | — | 19.03 |
| bytes per `reservations.cancel` | 312 | 4,055 | — | 13.00 |
| bytes per `reservations.reinstate` | 208 | 4,158 | — | 19.99 |
| bytes per idle hour, phase 3 (3 bindings) | 0 | 751,016 | about 640,000 | — |
| bytes per idle day from ticks, whole application (15 bindings) | 0 | 90,121,920 | about 78,000,000 | — |
| bytes per idle day from connector polls (M3b; phase 3 reports the prediction, T677a–c measure it) | 0 | not measured | about 57,000,000 | not measured |
| bytes per idle day, whole application, ticks and polls | 0 | not measured | about 135,000,000 | not measured |

- bytes per idle day from connector polls (M3b; phase 3 reports the prediction, T677a–c measure it): not measured: phase 3 has no Outside system and no connector; T677a–c measure the polls (M3b)
- bytes per idle day, whole application, ticks and polls: not measured: phase 3 has no Outside system and no connector; T677a–c measure the polls (M3b)

## M3b. Connector polls on an idle server

| Connector | Pulls a day while idle (periods of 4.7) | Bytes a pull, predicted | Bytes a day, predicted | Measured by |
|---|---|---|---|---|
| d1 | `RESV_CHANGED` 1,440 (60 s); `EVENTS` and `SERIES` 144 each (600 s); `RESV_ALL` and `RESV_MISSING` 24 each (3,600 s) | 1,500 (empty change list); 100,000 (36 KB of events and 90 puts); 10,200; about 310,000 (300 reservations and their puts); 1,500 | about 25,500,000 | T677b |
| icash | `ITEMS` and `GROUPS` 144 each (600 s); `COMPLETED`, `DELETED`, `OPEN` 96 each (900 s idle); side pass 144 (600 s); logins | 195,000 (75 KB of items and 300 puts); 17,700; 1,500 each; 1,500 | about 31,000,000 | T677a |
| viva | `SALES` 48 (1,800 s idle); `WALLETS` 96 (900 s); `ACCOUNT_TXNS` 48 (1,800 s); `BENEFICIARIES` 4 (21,600 s); token 24 | 1,500; 3,300; 1,500; 15,200; 1,200 | about 550,000 | T677c |
| all three |  |  | about 57,000,000 |  |

## M4. Bounds

| Figure | Venue | Front | Predicted (4.8), Venue | Predicted (4.8), Front |
|---|---|---|---|---|
| static step bound (`evplan`, the largest start kind) | 836,296 | 1,185,992 | at least 2,228,784 (a routed `call.request_1`) | 855,368 (`clock.tick`) plus about 135,000 |
| `step_bytes` (the budget) | 1,048,576 | 2,097,152 | 4,194,304 | 1,048,576 |
| largest step seen in W1 (bytes the step emitted) | 1,360 | 856 | — | — |

## M4. Marks of the phase 3 application

| Mark | Computed | Predicted (4.8) |
|---|---|---|
| F | 5,333,296 | 9,502,944 |
| S | 7,438,680 | 13,705,480 |
| D | 12,582,912 | 20,971,520 |
| P | 20,021,592 | 34,677,000 |

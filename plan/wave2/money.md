# Wave 2 contract: `money` (sales, forecast, moneytool)

*2026-11-29 · T200-money · contract designer · binds the implementers of `systems/club/money/**` and the designer of
the POS adapter*

## 1. Purpose and scope

The owners ask "how much did we take on a night". `sales` keeps per-night income built from the receipts of the
venue's point-of-sale system (POS) or, for nights before it, from imported night totals. `forecast` keeps the
expected income per night. `moneytool` answers per night and per range, joined with the calendar and the forecast.

Out of scope: talking to the POS (the adapter, designed after this, converts each outside receipt into one
`sales.put_receipt` command); converting forecast files and old night totals into commands (an import script,
see open question 6); per-item sales, stock, staff costs, VAT split, card terminal tips, money in the bank.

Words used below:

- **night**: as in `plan/wave2.md` 3.6, the local date of a moment minus 12 hours, as days since 1970-01-01
  (`eutime_night(utc, CLUB_UTC_OFFSET_S)`). Night N runs from `eutime_night_start_utc(N)` (local noon) to
  `eutime_night_start_utc(N + 1)`, called the **end** of night N. Valid nights are 10957 (2000-01-01) to 47481
  (2099-12-31) in both modules.
- **gross**: every amount is integer euro cents including VAT.
- **payments** of a receipt: `cash + card + other` cents. They include the tip.
- **income** of a receipt: payments minus tip. Income does not include tips.
- **sign** of a receipt: +1 for a sale, -1 for a refund. Amounts on the wire are never negative.

## 2. Event types

Sub-ranges of `CLUB_BASE_MONEY` (0x0500): `sales` commands 0x0500..0x050F and facts 0x0540..0x054F; `forecast`
commands 0x0510..0x051F and facts 0x0550..0x055F. No signals. Version 1, rank 0 for every row. Commands are
`EV_EPHEMERAL`, facts `EV_DURABLE`. Little-endian, no implicit padding, pinned by `_Static_assert` in the headers.

| id | name | kind | payload (bytes) | emitted by | consumed by |
|---|---|---|---|---|---|
| base+0x00 | `sales.put_receipt` | command | `sales_receipt_t` (40) | POS adapter `parse` | `sales_react` |
| base+0x01 | `sales.put_night_totals` | command | `sales_night_totals_t` (24) | `clubd import` | `sales_react` |
| base+0x02 | `sales.put_taken_up_to` | command | `sales_taken_up_to_t` (8) | POS adapter `parse` | `sales_react` |
| base+0x40 | `sales.receipt_set` | fact | `sales_receipt_t` (40) | `sales_react` | `sales_fold` |
| base+0x41 | `sales.night_totals_set` | fact | `sales_night_totals_t` (24) | `sales_react` | `sales_fold` |
| base+0x42 | `sales.night_totals_dropped` | fact | `sales_night_totals_t` (24) | `sales_react` | `sales_fold` |
| base+0x43 | `sales.taken_up_to` | fact | `sales_taken_up_to_t` (8) | `sales_react` | `sales_fold` |
| base+0x44 | `sales.rejected` | fact | `sales_rejected_t` (16) | `sales_react` | `sales_fold` |
| base+0x10 | `forecast.put` | command | `forecast_t` (56) | `clubd import`, `set_night_forecast` | `forecast_react` |
| base+0x11 | `forecast.drop` | command | `forecast_night_id_t` (8) | `clubd import` | `forecast_react` |
| base+0x50 | `forecast.set` | fact | `forecast_t` (56) | `forecast_react` | `forecast_fold` |
| base+0x51 | `forecast.cleared` | fact | `forecast_night_id_t` (8) | `forecast_react` | `forecast_fold` |
| base+0x52 | `forecast.rejected` | fact | `forecast_rejected_t` (8) | `forecast_react` | `forecast_fold` |

Thirteen rows in all (the wiring limit is 128 rows until T20B).

### Payloads

`sales_receipt_t` (40): `receipt` u32 at 0 (the POS's numeric receipt id, not 0), `night` i32 at 4,
`complete_utc` i64 at 8 (Unix seconds; 0 when the POS has no completion time), `cash_cents` i32 at 16,
`card_cents` i32 at 20, `other_cents` i32 at 24, `tip_cents` i32 at 28, `reg` u8 at 32 (1 door, 2 bar, 3 other),
`status` u8 at 33 (1 open, 2 complete, 3 void), `kind` u8 at 34 (1 sale, 2 refund), `reserved[5]` at 35 (zero).
The receipt id is stored as the u32 itself; no 16-byte id is needed (wave2 3.7).

`sales_night_totals_t` (24): `night` i32 at 0, `reserved` u32 at 4 (zero), `bar_cents` i64 at 8, `door_cents`
i64 at 16.

`sales_taken_up_to_t` (8): `up_to_utc` i64 at 0.

`sales_rejected_t` (16): `receipt` u32 at 0 (0 when the command has none), `night` i32 at 4 (0 for
`put_taken_up_to`), `command` u16 at 8 (the type id of the refused command), `reason` u8 at 10, `reserved[5]`
at 11 (zero).

`forecast_t` (56): `night` i32 at 0, `has` u8 at 4 (bits: 1 low, 2 high, 4 bar, 8 door), `source` u8 at 5
(1 import, 2 hand), `reserved[2]` at 6 (zero), `made_utc` i64 at 8 (when the forecast was made; for a hand edit
the call time), `low_cents` at 16, `expected_cents` at 24, `high_cents` at 32, `bar_cents` at 40, `door_cents`
at 48 (all i64; a field whose `has` bit is clear is 0).

`forecast_night_id_t` (8): `night` i32 at 0, `reserved` u32 at 4 (zero).

`forecast_rejected_t` (8): `night` i32 at 0, `command` u16 at 4, `reason` u8 at 6, `reserved` u8 at 7.

### Rejection reasons

| code | `sales_reject_t` | meaning |
|---|---|---|
| 1 | `SALES_REJECT_BAD_FIELD` | receipt id 0, `reg`/`status`/`kind` out of range, a reserved byte not zero |
| 2 | `SALES_REJECT_BAD_NIGHT` | night outside 10957..47481; a complete receipt whose `complete_utc` is not > 0 or whose night is not `eutime_night(complete_utc, CLUB_UTC_OFFSET_S)`; `complete_utc` < 0 |
| 3 | `SALES_REJECT_BAD_AMOUNT` | an amount < 0 or > `SALES_RECEIPT_MAX_CENTS` (10,000,000) on a receipt or > `SALES_NIGHT_MAX_CENTS` (100,000,000) on night totals; a tip above the payments |
| 4 | `SALES_REJECT_BAD_TIME` | `up_to_utc` <= 0 or >= `eutime_night_start_utc(47482)` |
| 5 | `SALES_REJECT_TOO_OLD` | a receipt not in the kept window whose night is <= `frozen_up_to_night` (section 3.3) |
| 6 | `SALES_REJECT_HAS_RECEIPTS` | night totals for a night that has POS receipts |
| 7 | `SALES_REJECT_FULL` | a new night while the night table holds 1,024 nights |

| code | `forecast_reject_t` | meaning |
|---|---|---|
| 1 | `FORECAST_REJECT_BAD_FIELD` | unknown `has` bits, `source` not 1 or 2, a reserved byte not zero, `made_utc` <= 0 |
| 2 | `FORECAST_REJECT_BAD_NIGHT` | night outside 10957..47481 |
| 3 | `FORECAST_REJECT_BAD_AMOUNT` | an amount < 0 or > `FORECAST_MAX_CENTS` (100,000,000); a field set without its `has` bit; low > expected; high < expected; bar + door > expected (an absent part counts 0) |
| 4 | `FORECAST_REJECT_OLDER` | the stored forecast of that night has a later `made_utc` |
| 5 | `FORECAST_REJECT_FULL` | a new night while the table holds 1,024 nights |

Rejections are durable for the reason `cal.rejected` is (wave 1): they are the recorded answer to a command and
the fold counts them.

## 3. `sales`

### 3.1 Commands, checks and facts

Every emitted fact copies `corr` and `mono_ms` from the command. A command whose type row or version does not
match, a non-command and NULL arguments produce nothing. Checks run in the order given; the first failure emits
`sales.rejected` with that reason, the command's receipt id (0 for a command without one) and night (as
received; 0 for `put_taken_up_to`) and the command's type id.

**`sales.put_receipt`** (at most 2 facts):

1. Normalise: when `status` is void, the four amounts are set to 0 (a void counts nothing, whatever the POS sent).
2. `BAD_FIELD`: `receipt == 0`, `reg` not 1..3, `status` not 1..3, `kind` not 1..2, `reserved` not zero.
3. `BAD_NIGHT`: `night` outside 10957..47481; `complete_utc < 0`; `status` complete and (`complete_utc == 0` or
   `eutime_night(complete_utc, CLUB_UTC_OFFSET_S) != night`). An open or void receipt may have
   `complete_utc == 0`; its night is the adapter's choice (section 6).
4. `BAD_AMOUNT`: an amount < 0 or > 10,000,000; `tip > cash + card + other`.
5. `TOO_OLD`: the receipt is not kept (3.3) and `night <= frozen_up_to_night`.
6. `FULL`: `night` is not in the night table and the table holds 1,024 nights.
7. Nothing: the receipt is kept and its kept record equals the normalised command in `night`, `reg`, `status`,
   `kind` and the four amounts (`complete_utc` alone changing changes nothing).
8. Otherwise: if the night of the command has source totals, emit `sales.night_totals_dropped` with that night's
   stored bar and door; then emit `sales.receipt_set` with the normalised payload.

**`sales.put_night_totals`** (at most 1 fact): `BAD_FIELD` reserved not zero; `BAD_NIGHT`; `BAD_AMOUNT` bar or door
< 0 or > 100,000,000; `HAS_RECEIPTS` the night has source receipts; `FULL` new night with a full table; nothing
when the night has source totals with the same bar and door; otherwise `sales.night_totals_set`.

**`sales.put_taken_up_to`** (at most 1 fact): `BAD_TIME` as in the table. Nothing when `up_to_utc <=` the stored
value, or when `up_to_utc - stored < SALES_TAKEN_STEP_S` (600) and both lie in the same night
(`eutime_night` equal). Otherwise `sales.taken_up_to`. So the stored value lags the adapter's newest mark by less
than 600 s, never across the end of a night; finality (3.5) is exact and the log grows by at most about 150
marks a day.

### 3.2 Receipt state machine

The **contribution** of a receipt record to the night `night` of that record, with `sign` +1 for a sale and -1
for a refund:

- complete: `receipts += 1` (sale) or `refunds += 1` (refund); the register column (`bar_cents`, `door_cents` or
  `other_reg_cents`) `+= sign * (cash + card + other - tip)`; `cash_cents += sign * cash`, `card_cents += sign *
  card`, `other_pay_cents += sign * other`, `tip_cents += sign * tip`;
- open: `open += 1`, `open_cents += sign * (cash + card + other)`;
- void: `voided += 1`.

`sales.receipt_set` subtracts the contribution of the kept record (if any) from its night and adds the
contribution of the new record to the new record's night. A repeated delivery therefore changes nothing and a
changed delivery corrects the totals exactly, also when the night, the register or the kind changes.

| kept record | delivered open | delivered complete | delivered void |
|---|---|---|---|
| none, night > frozen | add open | add complete | add voided |
| none, night <= frozen | `TOO_OLD` | `TOO_OLD` | `TOO_OLD` |
| open | nothing if equal, else replace | open out, complete in | open out, voided in |
| complete | complete out, open in | nothing if equal, else replace | complete out, voided in |
| void | voided out, open in | voided out, complete in | nothing if equal (night, reg, kind), else move |

The last delivery wins: the adapter delivers in the order it observed (one call in flight), so a later delivery
is the newer truth. Open receipts are kept apart and never count in income (open question 1).

### 3.3 Kept window and corrections that come too late

The slice keeps the last `SALES_KEPT_CAP` = 4,096 receipts by first sight, as a ring: a receipt not kept goes into
slot `kept_next`; if that slot holds a receipt, that receipt is evicted first and `frozen_up_to_night` becomes
`max(frozen_up_to_night, evicted night)`; `kept_next` advances modulo 4,096; an update of a kept receipt stays in
its slot. An evicted receipt keeps its last contribution for ever (an open one stays counted as open).

Assumption: about 100 receipts (plus about 10 voided orders) per night and 150 nights a year, so the window covers
about 37 nights, about 13 weeks. POS receipts are seen to change within about a day.

A delivery for a receipt that is not kept and whose night is <= `frozen_up_to_night` may be a correction of an
evicted receipt; applying it could count a receipt twice, so it is refused with `TOO_OLD`. The fold counts each
such rejection into the night's `refused` (when that night is in the table) and the tools print it. A genuinely
new receipt for so old a night is refused the same way, which is the safe side.

### 3.4 Two sources for one night

A night's `source` is none, receipts or totals. **POS receipts win.** Night totals for a night with source
receipts are refused (`HAS_RECEIPTS`). The first receipt (any status) that lands on a night with source totals
drops the totals: the reactor emits `sales.night_totals_dropped` (carrying the dropped amounts, so the log shows
them) before `sales.receipt_set`; the night then has source receipts, its totals bar and door are gone and
`totals_dropped` is 1, which the tools print. A night never counts both.

### 3.5 Final

`sales_night_final(s, N)` is true when the night has source totals, or when `taken_up_to_utc >=
eutime_night_start_utc(N + 1, CLUB_UTC_OFFSET_S)`: the adapter has taken in every receipt completed up to the end
of the night. Open receipts do not stop a night from being final (some stay open for days); they are printed.

### 3.6 Slice `SALES_SLICE` (`CLUB_SLICE_MONEY + 0`): `sales_slice_t`, 213,024 bytes

| field | bytes | |
|---|---|---|
| `nights[SALES_NIGHTS_CAP = 1024]` of `sales_night_t` (96) | 98,304 | ascending by night, first `n_nights` used |
| `kept[SALES_KEPT_CAP = 4096]` of `sales_kept_t` (28) | 114,688 | ring; `receipt == 0` means a free slot |
| `taken_up_to_utc` i64, `n_nights`, `n_kept`, `kept_next`, `frozen_up_to_night`, `n_rejected`, `reserved` | 32 | |

`sales_night_t` (96): `night`, `source`, `totals_dropped`, `reserved[2]`, `receipts`, `refunds`, `voided`,
`open`, `refused`, `reserved2` (u32 counters), then i64 `bar_cents`, `door_cents`, `other_reg_cents` (income by
register, tips excluded), `cash_cents`, `card_cents`, `other_pay_cents` (payments, tips included), `tip_cents`,
`open_cents`. Invariant for source receipts: `bar + door + other_reg == cash + card + other_pay - tip`. For source
totals only `bar_cents` and `door_cents` are set. `sales_kept_t` (28): `receipt`, `night`, the four amounts, `reg`,
`status`, `kind`, `reserved`.

The window and the totals share one slice because the fold of `receipt_set` needs the kept record to correct the
totals and a fold sees only its own slice. Zero is the empty slice. Until T20B the runtime copies and compares
these 213 KB around each sales fold call; with a few hundred receipt facts a night this is cheap, and a replay of
a year (about 50,000 facts) moves about 20 GB of memory.

Night table full: a command that needs a new night is refused with `FULL` (live receipts too, so a full table is
a real loss; the tools warn, see open question 4). At 150 nights a year 1,024 nights last about 6.8 years
including the imported history.

### 3.7 Fold rules (`sales_fold`)

- `receipt_set`: if the new night is missing and the table is full, `n_rejected += 1` and nothing else
  (unreachable through the reactor). Otherwise subtract the kept contribution, create the new night if missing
  (inserted in order, zeroed), and if its source is totals zero its bar and door and set `totals_dropped`; set
  source receipts; add the new contribution; store the kept record (ring rule of 3.3).
- `night_totals_set`: create the night if missing (no room: `n_rejected += 1`); a night with source receipts:
  `n_rejected += 1`, nothing else; otherwise source totals, bar and door set, the other amounts stay 0.
- `night_totals_dropped`: a night with source totals gets bar and door 0, source none, `totals_dropped` 1;
  otherwise nothing.
- `taken_up_to`: `taken_up_to_utc = max(taken_up_to_utc, up_to_utc)`.
- `rejected`: `n_rejected += 1` (saturating); reason `TOO_OLD` and the night in the table: `refused += 1`
  (saturating).
- Other types, wrong versions, NULL arguments: nothing. Every state fact applied twice equals once.

### 3.8 Selectors

| function | returns | bad input |
|---|---|---|
| `sales_night(s, night)` | the night record, or NULL when the night has none | NULL `s`: NULL |
| `sales_nights_between(s, from, to, out, cap)` | records with `from <= night <= to`, ascending, at most `cap`; the count | NULL `s`/`out`, `cap == 0`, `from > to`: 0 |
| `sales_night_final(s, night)` | as 3.5 | NULL `s`, night out of range: false |
| `sales_nights_full(s)` | `n_nights == SALES_NIGHTS_CAP` | NULL: false |
| `sales_taken_up_to(s)` | `taken_up_to_utc` (0: never) | NULL: 0 |
| `sales_receipt(s, receipt)` | the kept record of that receipt id, or NULL | NULL `s`, id 0: NULL |
| `sales_open_receipts(s, out, cap)` | ids of kept receipts with status open, ascending, the lowest `cap`; the count | NULL, `cap == 0`: 0 |
| `sales_frozen_up_to(s)` | `frozen_up_to_night` (0: nothing evicted) | NULL: 0 |

Pointers stay valid until the slice is next folded.

### 3.9 Wiring (`sales_module`)

Fold `sales_fold` on `SALES_SLICE`, 213,024 bytes, `in` = the five facts. Reactor `sales_react`, rank
`CLUB_RANK_DOMAIN`, `in` = the three commands, `reads` = {`SALES_SLICE`}, `emits` = the five facts, `max_emit` 2.

## 4. `forecast`

### 4.1 Commands

**`forecast.put`** (at most 1 fact), checks in order: `BAD_FIELD`, `BAD_NIGHT`, `BAD_AMOUNT`, `OLDER` (a stored
forecast with `made_utc` later than the command's), `FULL` (new night, 1,024 stored). Nothing when the stored
record is byte-identical. Otherwise `forecast.set`. A later forecast replaces the earlier one; an equal
`made_utc` with other values replaces it too (a re-import of a corrected file). Because a hand edit carries the
call time, re-importing an old file never undoes a hand correction (it is refused `OLDER` and the import counts
it).

**`forecast.drop`**: `BAD_FIELD` reserved not zero; `BAD_NIGHT`; nothing for a night without forecast; otherwise
`forecast.cleared`. Only `clubd import` sends it (open question 3).

### 4.2 Slice `FORECAST_SLICE` (`CLUB_SLICE_MONEY + 1`): `forecast_slice_t`, 57,352 bytes

`nights[FORECAST_NIGHTS_CAP = 1024]` of `forecast_t` ascending by night, `n_nights`, `n_rejected`. Full: `FULL`.
Fold: `set` replaces or inserts the record (no room: `n_rejected += 1`); `cleared` removes it (keeping order);
`rejected` counts. The tools never show an earlier forecast except once, in the answer of the
`set_night_forecast` call that replaces it; the log keeps every one.

### 4.3 Selectors and wiring

`forecast_night(s, night)`: the record or NULL (NULL `s`: NULL). `forecast_full(s)`: `n_nights ==
FORECAST_NIGHTS_CAP` (NULL: false). Module `forecast_module`: fold on `FORECAST_SLICE`, `in` = three facts;
reactor `forecast_react`, rank `CLUB_RANK_DOMAIN`, `in` = two commands, `reads` = {`FORECAST_SLICE`}, `emits` =
three facts, `max_emit` 1.

## 5. `moneytool`

`moneytool_ctx_t` holds the three slices and a copy of the `club_env_t`. `bind` reads `SALES_SLICE`,
`FORECAST_SLICE` and `CLUB_SLICE_CALENDAR` through `club_slice` and returns false if any is NULL or `env->call`
is NULL. `moneytool_toolset.name` is `"money"`. "Now" is `env.call->now_utc`. The calendar join uses
`cal_events_between(cal, eutime_night_start_utc(N), eutime_night_start_utc(N + 1), out,
MONEYTOOL_EVENTS_PER_NIGHT)` (wave2 section 7) and prints every event it returns, in its order, a cancelled one
(status 3) with ", cancelled".

### 5.1 Common text rules

- Amount: cents as `<-><euros>.<cc>`, no thousands separator (`1520.40`, `-12.05`, `0.00`). A difference always
  has a sign (`+120.40`, `-10.00`, `+0.00`).
- Percent: `diff * 100 / expected` to one decimal, rounded half away from zero, signed, `%` attached (`+8.6%`).
  When expected is 0 the percent is written `n/a`.
- Dates `YYYY-MM-DD` (`eutime_day_to_text`), weekday from the day number (day 0 was a Thursday): full English name
  in `get_night_income`, three letters in `list_income`. Times ISO 8601 UTC (`2026-12-06T10:00:00Z`).
- Event names: `cal_entry_t.name` as text up to the first NUL; empty: `(no name)`.
- Forecast text F: `<expected> EUR` then, when any optional part is set, ` (` + the set ones of `low L`, `high H`
  joined by `, `, then `; ` if both groups are present, then the set ones of `bar B`, `door D` joined by `, ` +
  `)`; then `, made <iso> by import` or `by hand`.
- Difference text D: `<+d> EUR (<p>)` for the total, then `; bar <+d> EUR (<p>)` and `; door <+d> EUR (<p>)` for
  each part the forecast has, comparing with the night's bar and door income.
- Argument errors (`*is_error = true`, nothing submitted), one line each:

| case | text |
|---|---|
| neither or both of `date`, `event_id` | `give either date or event_id.` |
| `date`/`from`/`to` not `YYYY-MM-DD` or out of 2000-01-01..2099-12-31 | `<arg>: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` |
| `event_id` not a UUID | `event_id: not a UUID.` |
| no such event | `event_id: no event with this id in the calendar.` |
| `to` before `from` | `to: must not be before from.` |
| more than 62 nights | `from, to: the range holds <n> nights; at most 62.` |
| an amount not a JSON number, negative, above 1000000 or with more than two decimals (exponents refused) | `<arg>: give euro as a number from 0 to 1000000 with at most two decimals.` |
| low above expected | `low: must not be above expected.` |
| high below expected | `high: must not be below expected.` |
| bar + door above expected | `bar, door: together must not be above expected.` |
| an unknown argument | `unknown argument: <name>.` |
| a missing required argument | `<arg>: required.` |
| context not bound | `the money data is not available.` |

### 5.2 `get_night_income`

Title `Get one night's income`. Flags `MCP_TOOL_READ_ONLY | MCP_TOOL_IDEMPOTENT`. Description (exact):

> Shows the income of one night at the club. Give either date (YYYY-MM-DD, the local date the night starts; a
> night runs from noon to noon local time) or event_id (the UUID of a calendar event; its night is the one its
> start falls in). The answer says whether the night is final (all its receipts taken in) or still running, and
> gives the calendar event(s) of the night, income split bar / door / other, payments split cash / card / other,
> tips, receipt counts, and the forecast with the difference to expected in euro and percent. All amounts are
> euro, gross (VAT included), from the receipts of the point-of-sale system (POS) or, for nights before it, from
> imported night totals (bar and door only). Income does not include tips. Tips are tips recorded at the bar's
> POS; tips given on the card terminal's own prompt are not included. Times are UTC. Reads only; changes
> nothing.

Schema:

```json
{"type":"object","properties":{
 "date":{"type":"string","description":"The night as YYYY-MM-DD, the local date it starts."},
 "event_id":{"type":"string","description":"UUID of a calendar event; its night is used."}},
 "additionalProperties":false}
```

The night N is `date`, or `eutime_night(event.start_utc)`. Let `end = eutime_night_start_utc(N + 1)`, `start =
eutime_night_start_utc(N)`, `taken = sales_taken_up_to`, `r = sales_night(N)` (source none counts as no record).
Lines, in order:

1. State: `Night <date> (<Weekday>): <state>.` where state is the first that applies:
   source totals: `final, from imported night totals (bar and door only, no tips)`; final with a record:
   `final`; final without a record: `final, no receipts`; `now < start` and no record: `not started; it starts
   <iso start>`; `taken == 0`: `not final, no receipts taken in yet; the night ends <iso end>`; else `not final,
   receipts taken in up to <iso taken>; the night ends <iso end>`.
2. `Events: <name> (event <uuid>)` joined by `, `, or `Events: none in the calendar.`
3. Income: no record: `No income recorded.` Source totals: `Income <bar+door> EUR (gross, VAT included): bar <b>,
   door <d>.` Source receipts: `Income <sum> EUR (gross, VAT included; tips not included): bar <b>, door <d>,
   other <o>.`; when not final it starts `Income so far`.
4. Source receipts only: `Paid <cash+card+other> EUR: cash <c>, card <k>, other <o>; this includes tips <t>.`
5. Source receipts only: `Tips <t> EUR: tips recorded at the bar's POS; tips given on the card terminal's own
   prompt are not included.`
6. Source receipts only: `Receipts <receipts>, refunds <refunds>, voided <voided>.`
7. Only when `open > 0`: `Open receipts, not counted until completed: <open>, paid <open_cents> EUR.`
8. Only when `refused > 0`: `Refused corrections: <refused> deliveries for receipts older than the kept window;
   the totals above may be off by them.`
9. Only when `totals_dropped`: `Imported night totals for this night were replaced by POS receipts.`
10. `Forecast: none.` or `Forecast <F>.`
11. Only with a forecast and `now >= start`: `Difference to expected: <D>.`; `Difference to expected so far:
    <D>.` when not final. Income of a night without a record is 0.
12. Only when `sales_nights_full`: `Warning: the income table is full (1024 nights); receipts for new nights are
    refused.`

Example (invented):

```
Night 2026-12-05 (Saturday): final.
Events: Deep Frequencies (event 3f1e9a52-7c4b-4d2e-9a61-0b5c8d7e2f10).
Income 1520.40 EUR (gross, VAT included; tips not included): bar 1180.40, door 340.00, other 0.00.
Paid 1563.20 EUR: cash 410.00, card 1153.20, other 0.00; this includes tips 42.80.
Tips 42.80 EUR: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not included.
Receipts 131, refunds 0, voided 3.
Open receipts, not counted until completed: 2, paid 18.50 EUR.
Forecast 1400.00 EUR (low 1100.00, high 1700.00; bar 1050.00, door 350.00), made 2026-12-01T09:30:00Z by import.
Difference to expected: +120.40 EUR (+8.6%); bar +130.40 EUR (+12.4%); door -10.00 EUR (-2.9%).
```

Running night: `Night 2026-12-05 (Saturday): not final, receipts taken in up to 2026-12-06T01:12:00Z; the night
ends 2026-12-06T10:00:00Z.` and `Income so far ...`, `Difference to expected so far: ...`.

Empty night (no receipts, no totals, no forecast, past and taken in):

```
Night 2026-12-09 (Wednesday): final, no receipts.
Events: none in the calendar.
No income recorded.
Forecast: none.
```

Imported night: `Night 2025-03-14 (Friday): final, from imported night totals (bar and door only, no tips).`,
`Income 980.00 EUR (gross, VAT included): bar 700.00, door 280.00.`

### 5.3 `list_income`

Title `List income by night`. Flags `MCP_TOOL_READ_ONLY | MCP_TOOL_IDEMPOTENT`. Description (exact):

> Lists income night by night for a range of nights, with a totals line. Give from and to (YYYY-MM-DD, the local
> dates the nights start, both included, at most 62 nights). Lists only nights that have income, a forecast or a
> calendar event. Each line gives the night's state (final, not final, not started, or imported for nights
> before the point-of-sale system), income split bar / door / other, payments cash / card / other, tips,
> receipts and voids, the forecast with the difference to expected, and the event names. All amounts are euro,
> gross (VAT included). Income does not include tips. Tips are tips recorded at the bar's POS; tips given on the
> card terminal's own prompt are not included. Reads only; changes nothing.

Schema:

```json
{"type":"object","properties":{
 "from":{"type":"string","description":"First night, YYYY-MM-DD."},
 "to":{"type":"string","description":"Last night, YYYY-MM-DD, at most 61 days after from."}},
 "required":["from","to"],"additionalProperties":false}
```

Line 1: `<k> nights from <from> to <to> with income, a forecast or an event. Amounts in EUR, gross (VAT
included); income does not include tips.` Then one line per listed night, ascending, segments joined by ` | `:

1. `<date> <Wkd>`;
2. state: `imported`, `final`, `not started` (as 5.2) or `not final`;
3. income: `income <sum> = bar <b> + door <d> + other <o>` (source receipts), `income <sum> = bar <b> + door <d>`
   (imported), or `no income`;
4. source receipts only: `cash <c>, card <k>, other <o>`, then `tips <t>`, then `receipts <n>, voided <v>` with
   `, open <o>` and `, refused <r>` appended when not zero;
5. `forecast none`, `forecast <expected>` (night not started), or `forecast <expected>, diff <+d> (<p>)`;
6. `events: <name>; <name>` (at most `MONEYTOOL_NAMES_PER_LINE` = 4, then `; and <n> more`) or `no events`.

When k > 0, then: `Totals over <k> nights: income <sum> = bar <b> + door <d> + other <o> | cash <c>, card <k>,
other <o> | tips <t> | receipts <n>, voided <v> | forecast <sum expected> vs income <sum income>, diff <+d> (<p>)
over <m> nights with a forecast.` The forecast comparison uses only nights that have a forecast and have started
(m of them); with m = 0 that segment is `no forecast to compare`. Then `<j> of these nights are not final.` when
j > 0, the warning of 5.2 line 12 when the table is full, and last `Tips: tips recorded at the bar's POS; tips
given on the card terminal's own prompt are not included.`

Example (invented):

```
3 nights from 2026-12-04 to 2026-12-10 with income, a forecast or an event. Amounts in EUR, gross (VAT included); income does not include tips.
2026-12-04 Fri | final | income 1320.50 = bar 1010.50 + door 310.00 + other 0.00 | cash 400.00, card 958.10, other 0.00 | tips 37.60 | receipts 118, voided 2 | forecast 1200.00, diff +120.50 (+10.0%) | events: Friday Session
2026-12-05 Sat | final | income 1520.40 = bar 1180.40 + door 340.00 + other 0.00 | cash 410.00, card 1153.20, other 0.00 | tips 42.80 | receipts 131, voided 3, open 2 | forecast 1400.00, diff +120.40 (+8.6%) | events: Deep Frequencies
2026-12-10 Thu | not started | no income | forecast 600.00 | events: Vinyl Thursday
Totals over 3 nights: income 2840.90 = bar 2190.90 + door 650.00 + other 0.00 | cash 810.00, card 2111.30, other 0.00 | tips 80.40 | receipts 249, voided 5 | forecast 2600.00 vs income 2840.90, diff +240.90 (+9.3%) over 2 nights with a forecast.
Tips: tips recorded at the bar's POS; tips given on the card terminal's own prompt are not included.
```

With k = 0 only line 1 is written. Output is at most about 20 KB.

### 5.4 `set_night_forecast`

Title `Set a night's forecast`. Flags `MCP_TOOL_IDEMPOTENT` (not read-only; replacing is a correction, not a
removal, so not destructive). Description (exact):

> Sets the forecast for one night by hand: expected income, optionally low and high, optionally the expected bar
> and door parts. Give date (YYYY-MM-DD, the local date the night starts) and amounts in euro, gross (VAT
> included), with at most two decimals; low must not be above expected, high not below it, and bar plus door not
> above it. The forecast replaces any earlier forecast of that night, imported or by hand; the earlier one is
> not kept for display. It is refused when the stored forecast was made later than this call. The change is
> immediate and lives only in this system; nothing is sent to an outside system. It does not change income.

Schema:

```json
{"type":"object","properties":{
 "date":{"type":"string","description":"The night as YYYY-MM-DD, the local date it starts."},
 "expected":{"type":"number","minimum":0,"maximum":1000000,"description":"Expected income in euro, gross."},
 "low":{"type":"number","minimum":0,"maximum":1000000,"description":"Low end of the forecast in euro."},
 "high":{"type":"number","minimum":0,"maximum":1000000,"description":"High end of the forecast in euro."},
 "bar":{"type":"number","minimum":0,"maximum":1000000,"description":"Expected bar income in euro."},
 "door":{"type":"number","minimum":0,"maximum":1000000,"description":"Expected door income in euro."}},
 "required":["date","expected"],"additionalProperties":false}
```

Submits one `forecast.put` with `source` hand, `made_utc` = now, `has` bits for the given parts, amounts parsed
exactly from the number text (`json_number_text`). Before submitting it copies the stored forecast of the night.
Answer, by the facts returned:

| facts | first line | `is_error` |
|---|---|---|
| `forecast.set`, no earlier forecast | `Set.` | false |
| `forecast.set`, an earlier one | `Set; it replaces the forecast made <iso> by import\|by hand (expected <e> EUR).` | false |
| none | `Unchanged.` | false |
| `forecast.rejected` `OLDER` | `Refused: the stored forecast of <date> was made later (<iso>) than this call; nothing changed.` | false |
| `forecast.rejected` `FULL` | `Refused: the forecast table is full (1024 nights); nothing changed.` | false |
| `forecast.rejected`, other reason | `Refused: the forecast is not valid (reason <code>); nothing changed.` | false |
| `club_submit` not `CLUB_SUBMIT_OK` | `Not set: the change could not be recorded.` (no second line) | true |

Second line: `Forecast for night <date> (<Weekday>): <F>, gross (VAT included).` or `Forecast for night <date>
(<Weekday>): none.`

Example (invented): `{"date":"2026-12-12","expected":1450,"low":1200,"bar":1100,"door":350}` gives

```
Set; it replaces the forecast made 2026-12-01T09:30:00Z by import (expected 1300.00 EUR).
Forecast for night 2026-12-12 (Saturday): 1450.00 EUR (low 1200.00; bar 1100.00, door 350.00), made 2026-11-29T14:03:11Z by hand, gross (VAT included).
```

## 6. Adapter-facing interface (for the POS adapter designer)

The adapter builds on exactly this:

- **One `sales.put_receipt` per outside receipt per delivery**, carrying the receipt as it is now: id, register kind
  (from configuration: which register ids are door and bar; any other register is other), status (complete for a
  finished sale or refund; open for one the POS holds open; void for one deleted at the POS), kind (refund for a
  return receipt), cash / card / other cents of its payments (absolute values; tips included), tip cents (the sum
  of its tip lines), `complete_utc` and the night. For a complete receipt the night must be
  `eutime_night(complete_utc, CLUB_UTC_OFFSET_S)`. For an open or void receipt without a completion time the
  adapter picks the night from the best time it has (the device's completion time, else the creation time); a
  later delivery may move the receipt to another night and the totals follow.
- Deliver in the order observed; repeated unchanged deliveries are free (nothing is appended). A refused
  delivery appends one `sales.rejected` every time. `parse` does not see slices, but the sync reactor and `build`
  do: they should use `sales_receipt` to fetch a full receipt only when it is unknown or its listed status
  differs from the kept one, which also keeps a refused receipt from being fetched and refused at every poll of
  the overlap (a refused receipt is unknown, so the sync module needs its own short memory of refused ids;
  that is the adapter designer's choice).
- **`sales.put_taken_up_to`** after a poll pass has issued every receipt completed at or before `up_to_utc`
  (for example the pass's upper completion bound). Resume the next pass from `sales_taken_up_to(s) - overlap`,
  with an overlap of at least `SALES_TAKEN_STEP_S` (600 s); 0 means "never": start from configuration.
- `sales_receipt(s, id)` tells whether a receipt is known and in which status, so a list row whose status did not
  change needs no full fetch. `sales_open_receipts(s, out, cap)` lists the open receipts to re-check.
  `sales_frozen_up_to(s)`: deliveries for unknown receipts of nights up to this one are refused `TOO_OLD`.
- Rejection reasons the adapter must expect: `BAD_FIELD`, `BAD_NIGHT`, `BAD_AMOUNT`, `TOO_OLD`, `FULL` (for
  receipts) and `BAD_TIME` (for the mark). Each carries the receipt id and night.

## 7. Tests the implementers write (wave2 section 9)

**sales**: layout of every payload, `sales_night_t`, `sales_kept_t` and the slice; type table passes
`ev_table_check`; fold per fact (each rule of 3.7, including the unreachable drops); reactor per command and every
rejection reason in check order (one test per reason, plus "first failure wins" for a receipt with two faults);
normalisation of void amounts; state machine: every cell of 3.2, a night move, a register change, a refund (counts
and negative amounts), tip in payments and not in income (the invariant of 3.6 after a mixed sequence);
idempotence (same receipt twice: no fact; same fact folded twice: same bytes); `complete_utc` change alone: no
fact; two sources: totals then receipt (dropped fact first, `totals_dropped`, totals gone), receipt then totals
(`HAS_RECEIPTS`), same totals twice (no fact); taken-up-to: first mark, step under 600 s (no fact), 600 s (fact),
night crossing under 600 s (fact), earlier mark (no fact), `BAD_TIME`; capacity: night 1,024 accepted, 1,025
refused `FULL` (receipts and totals), receipt 4,096 kept, 4,097 evicts the oldest and sets `frozen_up_to_night`,
a correction of the evicted receipt refused `TOO_OLD` and counted in `refused`, a kept receipt of a frozen night
still corrected; each selector including order, cap and bad input; `sales_night_final` at `end - 1` and `end`;
replay (facts into a zeroed slice give the same bytes); one test through the real runtime with `sales_module`
(the wiring validates, a receipt sequence gives the expected night).

**forecast**: layout; fold per fact; reactor per command and every reason; later and equal `made_utc` replace,
earlier refused `OLDER`; identical set gives no fact; drop of a known and an unknown night; capacity 1,024 then
`FULL`, a replace still accepted when full; selectors; replay; runtime test with `forecast_module`.

**moneytool**: every argument error of 5.1; date and event_id resolution (event night, unknown event); every
state line of 5.2 (final, final no receipts, imported, not started, not final with and without a mark), optional
lines 7, 8, 9, 11, 12 present and absent; amount and percent formatting (negative, zero, half-up rounding, `n/a`);
list: 62 nights accepted, 63 refused, empty nights skipped, k = 0, totals line with m = 0 and m > 0, not-final
count, more than 4 event names; set: every answer row of 5.4 using a fake `club_env_t` sink, parsing of `1450`,
`1450.5`, `1450.50`, refusal of `1450.505`, `-1`, `1e3`; `bind` with a missing slice. Tool text is checked whole
against the examples above (with the same invented data).

## 8. Implementation tasks

| task | paths | depends on |
|---|---|---|
| money/sales | `systems/club/money/sales/**` | kit; a real `lib/fmt/eutime` (its tests need real nights) |
| money/forecast | `systems/club/money/forecast/**` | kit |
| money/moneytool | `systems/club/money/moneytool/**` | sales and forecast merged; calendar's `cal_events_between`; T201 (`mcp_tool_t.flags`, toolsets); eutime |

Each writes its `README.md`, tests and real sources; the headers here are fixed. sales and forecast run in
parallel; moneytool starts when its dependencies are merged.

## 9. Departures from `plan/wave2.md` and notes for the lead

- Rule 3.1 ("never silence"): commands that change nothing (an identical receipt, an old mark, an identical
  forecast, a drop of an unknown night) produce no fact, as `cal` does for identical imports. Only refusals answer
  with `*.rejected`.
- Rule 3.7: the POS receipt id is kept as `uint32_t`, not a 16-byte id; nothing needs the 16-byte form.
- The `sales` slice is 213 KB (under the 256 KB aim) and cannot be split, because the correcting fold needs the
  kept record and the totals together.
- `mcp_tool_t` has no `flags` yet and `cal_events_between` does not exist yet, so the stub `moneytool_toolset` has
  no tools.
- `set_night_forecast` is not marked destructive although it overwrites; say if the lead reads 8 ("removes or
  cancels") otherwise.

## 10. Open questions (with recommendations)

1. **Do open POS receipts count in income?** The POS holds some receipts open for days with payments recorded;
   whether its own reports count them is not established. Recommended: no; they are printed apart and count when
   they complete.
2. **Do the old night totals include tips?** Unknown. Recommended: import them as given, as income; the tools say
   "bar and door only, no tips".
3. **A tool to clear a forecast?** The brief names three tools. Recommended: none for now; `forecast.drop` goes
   through `clubd import`.
4. **Night table full** (about 6.8 years at 150 nights a year, fewer with a long imported history). Recommended:
   refuse and warn as specified; raise `SALES_NIGHTS_CAP` before it fills (2,048 nights fits 256 KB only with
   `SALES_KEPT_CAP` 2,048; past that the slice needs more than 256 KB, justified, or T20B).
5. **Local or UTC times in the text?** Wave 1 shows UTC. Recommended: UTC, as specified, for one rule across tools.
6. **Who converts the forecast files and the old totals into `forecast.put` / `sales.put_night_totals` records
   for `clubd import`?** Recommended: a small stdlib Python script in the private repository (it sees real data).

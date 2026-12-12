# venue: the club's venue configuration at start (T679a)

The club reads the venue's register map, Viva tills and D1 brands from the host's credentials file at every start,
as the old app did, and hands them to Outside as events (`plan/wave5/decisions.md`, "T679a: venue configuration at
start"). The rows are `club_settings[5]`, given to the root as `root_config.settings` (`apps/club/clubd/clubd_root.c`);
the root runs each row's `make` twice: without a state at step 2 (a refusal exits 1 before the open) and after the
issuer with the folded state of its selector (it posts only when the file's value differs).

| Row | Keys (local values only) | Event | Selector |
|---|---|---|---|
| 0 | `ICASH_DOOR_REGISTERS`, `ICASH_BAR_REGISTERS`, `ICASH_CASH_PAY_TYPES`, `ICASH_CARD_PAY_TYPES`, `ICASH_TIP_ITEMS` | `icash.tills_set` (224 bytes) | `icash.tills` |
| 1 | `VIVA_TILL_TERMINALS`, `VIVA_SALES_FROM` | `viva.config_set` (72 bytes) | `viva.config` |
| 2 | `D1_BRAND_1` to `D1_BRAND_8` | `d1.brands_set` (8 bytes, then 96 per brand) | `d1.brands` |
| 3 | none (fixed, `CLUB_HOLD_SLOTS` 1) | `signin.hold` (8 bytes) to Front | `signin.pace` |
| 4 | `VIVA_ACCOUNT_CLIENT_ID`, `VIVA_ACCOUNT_CLIENT_SECRET` (presence only) | `viva.account_set` (8 bytes) | `viva.sync` |

Row 3 (P767) reads no key: it sets how many requests may wait for a keys fetch in flight (one), and posts only
while `signin.pace` `hold_slots` differs.

Row 4 (CW8) reads no value: `keys` is 1 only when both account keys are given for `accounts.vivapayments.com`
(`secrets_for_host`), and it posts only while `viva.sync` `account_keys` differs. A file without the keys (the venue's
today) posts nothing on a fresh log, so the account path stays off with no call, no refusal and no status line.

## Formats and refusals

A key with no value or an empty value is missing. A refusal names the key and the rule, never the value.

- **Id lists** (the four iCash lists, the Viva terminals): comma-separated whole numbers 1 to 4,294,967,295, at most
  10 digits, no leading zero, no empty part, no repeat; at most 8 ids (iCash) or 16 (Viva).
- **iCash map**: all five keys or none (none is the unconfigured map). Checked in the old order: door, bar, cash,
  card, then a bar register that is also a door register, then a card pay type that is also a cash pay type, then
  the tips: 1 to 4 items of 1 to 20 bytes 0x21 to 0x7E.
- **Viva**: no terminals means every terminal is a till; `VIVA_SALES_FROM` is a day `YYYY-MM-DD`
  (`eutime_day_from_text`), and without it the connector keeps its own default start.
- **D1 brand n**: `<outside id> <address> <name>`: a canonical lowercase uuid, one space, an address of 1 to 40 bytes
  0x21 to 0x7E, one space, a name of 1 to 28 bytes of UTF-8 with no byte up to 0x1F and no 0x7F (spaces allowed). No
  outside id twice. Brand n gets brand number n; the rows are packed in slot order.

`ICASH_RECEIPTS_FROM` is not read (T672b dropped it; no selector holds it).

## Departures from the old app

The old app ran with a connector "not configured" when its keys were invalid or missing; here an invalid value or a
partial iCash map refuses the start, and with no map at all the iCash connector still calls and classifies no
register, pay type or tip.

## Files

| File | Content |
|---|---|
| `club_venue.h` | keys, rules, the refusal, the brands buffer, `club_settings`, the parsers |
| `src/club_venue_ids.c` | key names, rule texts, the id lists and the tip items |
| `src/club_venue_icash.c`, `_viva.c`, `_d1.c` | the three parsers |
| `src/club_venue_settings.c` | the five `make` functions and `club_settings` |
| `tests/club_venue_icash_test.c`, `_viva_test.c`, `_d1_test.c` | every format, edge and refusal by value |
| `tests/club_venue_settings_test.c` | the rows, posting without a state, nothing posted for an equal state, refusal texts |
| `tests/venue_old.c`, `venue_parity.c`, `club_venue_parity_test.c` | parity with the old loaders (`icash_map_load`, `viva_terminals_parse`, `viva_start_day`, `d1_config_read` with `d1_session_load`) on synthetic values |
| `tests/club_venue_fuzz.c` | shaped values for each parser compared with the old loaders (id lists with edge numbers and long runs of distinct ids, names with control and delete bytes) |

The start itself is tested in `apps/club/app/tests/club_venue_start_test.c` (posted once, replay, the same file twice,
a changed value, removed keys, no keys, an invalid value).

## Fuzz and mutants

`club_venue_fuzz` stops on any value that the old loaders and these parsers answer differently (accepted against
refused, or another value). Its repeatable run, used for the mutation check:
`setarch -R <club_venue_fuzz__bin> -seed=1 -runs=200000 -reload=0`. Forty-four mutants of the parsers' guards (every
limit, character range, digit and nibble, repeat, overlap, missing key, key named and clearing) and three of the rows'
`posted` were each killed by a directed test. The fuzz run kills 41 of the 44 parser mutants. It misses
`value.len <= URL_AT` made `<`, which changes only the rule named in the refusal, never whether the value is refused;
dropping the brand key step, which changes only the key named; and dropping the `byte < '0'` test of an id digit,
which the directed id tests kill.

## Reads with the folded configuration

The classification itself (register, pay type and tip of an iCash receipt; till terminals and the start day of Viva;
the brand of a D1 calendar event) is the Outside modules' own, ported from the old connectors; the folded value equals
the old loader's value field by field (`club_venue_parity_test`, the fuzz), and the folds are tested in
`icash_parse_receipts_tills_test`, `viva_parse_config_test` and `d1_parse_brands_test`. Old and new answering the same
reads end to end through the whole club with a configured credentials file is left to the Outside parity kits (T677a
to T677c), which can now give these keys.

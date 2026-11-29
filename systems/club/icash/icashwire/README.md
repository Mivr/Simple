# icashwire: the codec of the POS adapter

The stateless wire module of the `icash` adapter. `icash_build` writes one HTTPS request to the venue's
point-of-sale system (the POS, the vendor's product "iCash"); `icash_parse` turns one answer into command records for
`pos` (`catalog`), `money` (`sales`) and the adapter's own sync module, and into the 48 `done_arg` bytes. Both are pure
functions of their arguments: no clock, no I/O, no statics, no allocation, no recursion. The contract is
`plan/wave2/icash.md` (sections 2, 4, 6, 7, 8, 10 and 12); `plan/wave2.md` section 11 wins where they differ.

The type table `icash_types` (one command, six signals, all `EV_EPHEMERAL`, version 1, rank 0) lives here and is
used by `icashsync`. The `icash_adapter` row is defined by `icashsync` next to its module; this module supplies its
`build` and `parse`.

## Secrets

The API key, the secret and the POS session value appear only in the request scratch and in the session memory.
`build` reads `ICASH_KEY` and `ICASH_SECRET` from `config` on every call and never copies them into the session; no
command record and no `done_arg` byte carries any of the three.

## Session memory (`icash_session_t`, 304 bytes, owned by the root)

| field | written by | meaning |
|---|---|---|
| `last_nonce` | `build` on success; `parse` adds 3,600 after `Bad signature or nonce` (saturating) | the last nonce sent |
| `state` | `build` (`LOGIN_SENT` when it sends a login), `parse` (`OPEN` on a login success, `NONE` on any other login answer and on a lost session) | |
| `ses`, `ses_len` | `parse` (login success), `build` (cleared when it sends a login) | the POS session value |
| `map` | `build` on success, from configuration | door and bar registers, cash and card pay types, tip items, for `parse` |

A session counts as open only with `state` `OPEN` and `ses_len` 1..64; otherwise `build` sends the login instead of
the wanted call.

## Configuration

| key | rule |
|---|---|
| `ICASH_KEY` | 1..128 bytes of 0x21..0x7E |
| `ICASH_SECRET` | 1..128 bytes |
| `ICASH_USER`, `ICASH_WAREHOUSE` | 1..10 digits, no leading 0, at most 4294967295 |
| `ICASH_DOOR_REGISTERS`, `ICASH_BAR_REGISTERS`, `ICASH_CASH_PAY_TYPES`, `ICASH_CARD_PAY_TYPES` | 1..8 ids by the rule above, separated by `,`, no spaces, no repeats; no bar id is a door id, no card id is a cash id |
| `ICASH_TIP_ITEMS` | 1..4 entries of 1..20 bytes of 0x21..0x7E other than `,` |
| `ICASH_RECEIPTS_FROM` | optional, exactly `YYYY-MM-DD` |

`icash_map_load` checks and fills the five mapping keys; `build` checks all keys on every call.

## Requests (`icash_build`)

`build` returns false and writes nothing to `request` or the session (the scratch keeps its earlier content) when an
argument is NULL, the adapter is not `CLUB_ADAPTER_ICASH`, the op is not 1..7, `now_utc <= 0`, a key is missing or
invalid, the `from` time cannot be written, the nonce would overflow, for ADD and UPDATE the catalog slice is missing
or the change is unknown, not waiting, at another rev, or of the wrong kind (ADD needs `pos_id` 0, UPDATE a POS id),
or the request does not fit the scratch. The wanted call is checked in full even when a login is sent instead.

Every string of the request points into the scratch: method `POST`, host `icash_host`, path `/clientapi/v1/<method>`,
content type `application/x-www-form-urlencoded`, an empty authorization, and a body of `name=value` pairs joined by
`&` with every value percent-encoded (`url_pct_encode`). The body starts with `api_key`, `nonce` and `signature`:

| call | method | then |
|---|---|---|
| login | `login` | `WareHouseID`, `UserID` |
| ITEMS | `get-sale-items` | `ses`, `sort=SaleItemID&order=ASC` unless `ICASH_ARG_SORT_OFF`, `offset`, `count=100` |
| COMPLETED | `operations-list` | `ses`, `OperationStatus=NORMAL`, `OperationType=Sell%2CReturnClient`, `OperationCompleteDateFrom`, `sort=OperationCompleteDate&order=ASC`, `offset`, `count=100` |
| DELETED | `operations-list` | `ses`, `OperationStatus=DELETED`, the type filter, `OperationCreateDateFrom`, `sort=OperationID&order=ASC`, `offset`, `count=100` |
| OPEN | `operations-list` | `ses`, `OperationStatus=POS_OPEN`, the type filter, `sort=OperationID&order=ASC`, `offset`, `count=100` |
| RECEIPT | `get-operation` | `ses`, `OperationID` |
| ADD | `add-sale-item` | `ses`, `SaleItemInventoryID`, `SaleItemName`, `SaleItemCashRegisterName`, `SaleItemType=PRODUCT`, `SaleItemPrimaryMeasureUnitID`, `SaleItemTaxGroupID`, `SaleItemSellPrice`, `SaleItemForbidSales`, `SaleItemSaleItemGroupID` |
| UPDATE | `update-sale-item` | `ses`, `EditSaleItemID`, then by mask: name (`SaleItemName`, `SaleItemCashRegisterName`), price, group, sales |

- **Nonce**: `max(last_nonce + 1, now_utc)`. **Signature**: `icash_sign`, HMAC-SHA256 keyed with the secret over the
  nonce digits, the warehouse text and the key, as 64 upper-case hex digits; false for `nonce <= 0`, an empty part,
  or a warehouse or key longer than 128 bytes.
- **From**: `icash_local_text`, local wall time `YYYY-MM-DD HH:MM:SS`. COMPLETED with `from_utc <= 0` starts at local
  midnight of `ICASH_RECEIPTS_FROM`, or 7 days before `now_utc` without it. DELETED with `from_utc <= 0` starts one
  day before `now_utc`.
- **Price**: euro with two decimals (`650` is `6.50`, `-5` is `-0.05`).

## Answers (`icash_parse`)

`parse` always writes all 48 `done_arg` bytes (zero, then the fields below); with a NULL `done_arg` it returns
`CLUB_NET_BAD_ANSWER` and touches nothing. NULL arguments or a `wanted` for another adapter or op are `MALFORMED`.
When the session was `LOGIN_SENT`, the answer is read as the login answer, and any outcome but `LOGGED_IN` sets
`state` `NONE`.

| case | answer | outcome |
|---|---|---|
| HTTP 429 | `HTTP_ERROR` | `LIMITED` |
| HTTP 401, 403 | `HTTP_ERROR` | `UNAUTHORIZED` |
| other HTTP status but 200 | `HTTP_ERROR` | `BAD_ANSWER` |
| not one valid JSON object, a repeated top-level `status`, `error_message` or `data` (or `Data`, `TotalRecords`, `SaleItemID`, `session_id` inside `data`), no `status`, a `status` other than `0` or `1` (number or string), a list answer whose `data.Data` is not one array, a command that returned false, an arena without room | `MALFORMED` | `BAD_ANSWER` |
| `status` 0, `error_message` exactly `Session expired` or `Missing value for ses` | `SESSION_LOST` (state `NONE`) | `REFUSED` |
| `status` 0, starting `Access denied`, or exactly `Authentication Error` | `ACCESS_DENIED` | `UNAUTHORIZED` |
| `status` 0, exactly `Bad signature or nonce` | `BAD_SIGNATURE` (nonce + 3,600) | `UNAUTHORIZED` |
| `status` 0, starting `sort must be in list`, ITEMS | `SORT_REFUSED` | `REFUSED` |
| `status` 0, other text (or none), ADD or UPDATE | `CHANGE_REFUSED`, one `pos.change_refused` | `REFUSED` |
| `status` 0, other text, other calls | `API_ERROR` | `REFUSED` |
| `status` 1 to a login, `data.session_id` of 1..64 bytes `0-9 A-Z a-z` | `LOGGED_IN` | `OK` |
| `status` 1 to a login without such a value, or to an ADD without a positive `data.SaleItemID` | `MALFORMED` | `BAD_ANSWER` |
| `status` 1, ADD / UPDATE | `CHANGE_DONE`, one `pos.change_done` | `OK` |
| `status` 1, other calls | `DATA` | `OK` |

A `pos.change_refused` reason is `error_message` cut to 64 bytes on a character boundary, control bytes, DEL and NUL
written as spaces.

### Reading the body

The body is read twice with `jpull` (depth 16, `skip_overlong`, a 4,096-byte string scratch) and never copied. Pass
one validates the whole document and finds the top-level fields, so **a broken document issues nothing**. Pass two
runs only for a data answer and issues commands as each record ends. The only partial effect is a command that
returns false: the commands for the records before it stay issued, the answer is `MALFORMED`, the rest is not
issued, and `done_arg` carries only the answer. Unknown keys and strings longer than 4,096 bytes are skipped; a
field the adapter needs that is longer, of the wrong type, or given twice in its record makes the record invalid.
A record that fails validation is skipped and counted in `done.skipped`; an array element that is not an object is
a row and is skipped too. Ids and flags are JSON integers or strings of digits; money is a string or number matching
`-?[0-9]{1,13}(\.[0-9]{1,6})?`, rounded to cents half away from zero (`icash_cents`).

`parse` takes from `arena` one block of about 4,700 bytes (scratch and readers), about 2,200 more for an ITEMS page,
and gives all of it back before it returns.

### Commands by call

| call | per valid record | at the end of the page |
|---|---|---|
| ITEMS | each named group of the first 4 not yet put by this answer: `pos.put_group`; then `pos.put_item`; then `pos.put_item_name` (skipped and counted when the name holds a NUL) | on the last page (fewer than 100 rows, or `offset + rows >= TotalRecords`): `pos.pull_complete {largest id read in the pull, arg.count + put}`, count 0 when unsorted |
| COMPLETED | first, when `arg.mark_utc > 0`: `sales.put_taken_up_to`; rows `NORMAL`, `Sell`/`ReturnClient`, with a valid `OperationCompleteDate`: their ids in `icash.listed {COMPLETED}` chunks of 16 | the last chunk |
| DELETED | rows `DELETED` with a valid type: `sales.put_receipt` void, night of `OperationCompleteDate`, else of `OperationCreateDate` | - |
| OPEN | rows `POS_OPEN` with a valid type and `OperationCreateDate`: `sales.put_receipt` open, `other = |OperationPayedSum|` (null is 0), and the id into an `icash.listed {OPEN}` chunk | the last chunk, `END` on the last page (an empty last page sends one chunk with no ids) |
| RECEIPT | `data` an object with `OperationID == arg.id`: one `sales.put_receipt` | - |

ITEMS: `prev_pos_id` is `arg.prev_id` for the first row, then the id of the last row whose id was read (put or
not). From the first id not above the one before, or with `ICASH_ARG_UNSORTED`, every put carries
`prev_pos_id = pos_id` and `done.flags` has `UNSORTED`. Groups: one id takes the whole `SaleItemGroupName`; several
take its `,`-separated parts, leading spaces removed, only when there are as many parts as ids; a group without a
known name is not put. More than 4 ids set `GROUPS_CUT`; a name over 56 bytes or an inventory number over 20 bytes is
cut on a character boundary with `NAME_CUT` / `INV_CUT`. Required fields: `SaleItemID` (1..4294967295),
`SaleItemStatus` (`Normal` 0 or `Deleted` 1), `SaleItemForbidSales` (0 or 1), `SaleItemSellPrice`,
`SaleItemInventoryID` and `SaleItemName` (strings); `SaleItemTaxGroupID` and `SaleItemPrimaryMeasureUnitID` missing
or null are 0; `SaleItemGroupID` null, missing or empty is ungrouped.

OPEN chunks: `prev_id` is the id before `ids[0]` in the pass, chained from `arg.prev_id`; `UNSORTED` from the first id
not above the one before (or with `ICASH_ARG_UNSORTED`) on. A chunk is sent when a 17th id arrives, so the `END` flag
always lands on the true last chunk.

RECEIPT: register by `OperationCashRegisterID` (door 1, bar 2, anything else 3); status `NORMAL` 2, `POS_OPEN` and
`TEMP` 1, `DELETED` 3, other values skipped; kind `Sell` 1, `ReturnClient` 2, other skipped; `cash`, `card`,
`other` sum `|PaymentSum|` of `OperationPayments` by `PaymentPayTypeID` (missing or unknown type is other), each
capped at `INT32_MAX`; a payment without a valid sum skips the receipt. The tip sums, over `OperationSaleItems` with
`OperationSaleItemStatus` `NORMAL` and `SaleItemInventoryID` equal to a tip item, `q5 x p5 / 10^8` rounded half away
from zero (`q5` = `OperationSaleItemPMUQuantity` in 10^-5, a decimal string such as `1.00000`; `p5` =
`OperationSaleItemPrice` in 10^-5 EUR; each at most 10^9 in size); a tip line whose quantity or price is missing,
null, not a decimal or over that size skips the receipt, so a tip is never read as zero. Lines that are not tip
lines are not read further. Then the tip's absolute value, at most `cash + card + other`. A complete receipt
needs a valid `OperationCompleteDate` (`icash_local_utc`), and its night is the night of that time; an open or void
one has `complete_utc` 0 and the night of `OperationPosCompleteDate`, else `OperationCompleteDate`, else
`OperationCreateDate`. `done.status` is the status put, or `ICASH_FETCHED_SKIPPED` with `done.skipped` 1.

### `done_arg` (`icash_done_t`)

`rows` (elements of `data.Data`), `total` (`TotalRecords`, 0 when absent or not an integer), `last_id` (ITEMS,
COMPLETED, DELETED: id of the last row whose id was read; OPEN: the last id listed; else `arg.prev_id`), `put`,
`skipped`, `newest_utc` (COMPLETED), `pos_id` (ADD), `answer`, `flags` (`END`, `UNSORTED`), `status` (RECEIPT).

## Readings of the contract

- A list answer whose `data` or `data.Data` is missing is `MALFORMED`, not an empty last page: an empty last page of
  a catalog pull would mark every remaining item gone. The vendor sends `Data: []` past the end.
- `last_id` of OPEN follows the listed ids, so the next page's chunks chain from the last listed receipt.
- `Bad signature or nonce` is matched exactly, like the session texts.
- The contract does not name the receipt line fields for quantity and unit price. `OperationSaleItemPMUQuantity`
  and `OperationSaleItemPrice` were confirmed from live answers on 2026-11-29.

## Layout

- `icashwire.h`: the public contract (fixed).
- `src/icashwire_internal.h`: shared internal types.
- `src/icashwire_types.c` (type table, host), `src/icashwire_text.c` (decimals, ids, local time, cuts),
  `src/icashwire_sign.c`, `src/icashwire_config.c`, `src/icashwire_build.c` and `src/icashwire_body.c` (requests),
  `src/icashwire_read.c` and `src/icashwire_walk.c` (the pull reader, objects, lists, command issue, chunks),
  `src/icashwire_survey.c` (pass one), `src/icashwire_parse.c` (the answer table), `src/icashwire_items.c`,
  `src/icashwire_ops.c` (COMPLETED, DELETED, OPEN), `src/icashwire_receipt.c`.
- `tests/`: `icashfx.c` (fake configuration, command recorder, answer documents written with `'` for `"`) and
  `icashfx_pos.c` (a catalog run through `hub` with `catalog_module`); one test binary per area: layout, text, build,
  refuse, answer, items, lists, receipt; `icash_parse_fuzz` (every call type from arbitrary bytes, raw or inside a
  list or receipt skeleton, with a seeded session) and `icash_build_fuzz` (arbitrary wanted bytes, session bytes and
  configuration values).

# icashwire: the codec of the POS adapter

The stateless wire module of the `icash` adapter. `icash_build` writes one HTTPS request to the venue's
point-of-sale system (the POS, the vendor's product "iCash"); `icash_parse` turns one answer into command records for
`pos` (`catalog`), `money` (`sales`) and the adapter's own sync module, and into the 48 `done_arg` bytes. Both are pure
functions of their arguments: no clock, no I/O, no statics, no allocation, no recursion. The contract is
`plan/wave2/icash.md` (sections 2, 4, 6, 7, 8, 10 and 12) and, for categories (the POS's item groups),
`plan/wave2/categories.md` section 11.1; `plan/wave2.md` section 11 wins where they differ.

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
argument is NULL, the adapter is not `CLUB_ADAPTER_ICASH`, the op is not 1..10, `now_utc <= 0`, a key is missing or
invalid, the `from` time cannot be written, the nonce would overflow, for ADD and UPDATE the catalog slice is missing
or the change is unknown, not waiting, at another rev, of the wrong kind (ADD needs `pos_id` 0, UPDATE a POS id), or
names a category still waiting to be added (a local group ref), for GROUP_ADD and GROUP_UPDATE the catalog slice is
missing or `pos_category_push(catalog, arg.id)` is false, not waiting, at another rev or not pushable, GROUP_ADD with
a change that is not an ADD or `arg.group` not 0, GROUP_UPDATE with a change that is not an UPDATE, a group of 0 or
above `ICASH_GROUP_ID_MAX`, or a group other than `arg.group`, or the request does not fit the scratch. The wanted call
is checked in full even when a login is sent instead.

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
| GROUPS | `get-sale-item-groups` | `ses`, `sort=SaleItemGroupID&order=ASC` (always, `ICASH_ARG_SORT_OFF` is ignored), `offset`, `count=100` |
| GROUP_ADD | `add-sale-item-group` | `ses`, `SaleItemGroupName`, then `SaleItemGroupOrder` only when the push says `send_order` |
| GROUP_UPDATE | `add-sale-item-group` | `ses`, `EditSaleItemGroupID`, `SaleItemGroupName`, `SaleItemGroupOrder`, always all three |

**Categories.** The POS replaces every field of a group on an update and blanks the ones left out, so an update always
sends the id, the name and the order, with the values `pos_category_push` gives: the requested ones and, for the rest,
the mirror's (a requested rename sends the order read from the POS back, a new order sends the POS name back). An update
the catalog cannot fill completely is not pushable (the list has not described the category, it is gone, it holds a
stand, remark, picture, accounting code or unknown field, or its POS name is cut and no new name is asked), and `build`
refuses it. No stand, remark, picture or accounting field is ever sent. The order is a signed decimal without leading
zeros (`-3`).

**`edit-sale-item-group` is never called.** On the POS it ignores the id and creates a new group. The path of every
request comes from the one table of method names in `src/icashwire_build.c`, indexed by op; both group writes map to
`add-sale-item-group`, and no other string of the module names a group write. `icashwire_build_test` builds every op
0..255 in every session state and `icash_build_fuzz` builds arbitrary input; both assert that each path is one of the
eight methods and that no path, method, host or content type contains `edit-`.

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
| not one valid JSON object, a repeated top-level `status`, `error_message` or `data` (or `Data`, `TotalRecords`, `SaleItemID`, `session_id`, `SaleItemGroupID`, `mode` inside `data`), no `status`, a `status` other than `0` or `1` (number or string), a list answer whose `data.Data` is not one array, a command that returned false, an arena without room | `MALFORMED` | `BAD_ANSWER` |
| `status` 0, `error_message` exactly `Session expired` or `Missing value for ses` | `SESSION_LOST` (state `NONE`) | `REFUSED` |
| `status` 0, starting `Access denied`, or exactly `Authentication Error` | `ACCESS_DENIED` | `UNAUTHORIZED` |
| `status` 0, exactly `Bad signature or nonce` | `BAD_SIGNATURE` (nonce + 3,600) | `UNAUTHORIZED` |
| `status` 0, starting `sort must be in list`, ITEMS | `SORT_REFUSED` | `REFUSED` |
| `status` 0, other text (or none), ADD or UPDATE | `CHANGE_REFUSED`, one `pos.change_refused` | `REFUSED` |
| `status` 0, other text (or none), GROUP_ADD or GROUP_UPDATE | `CHANGE_REFUSED`, one `pos.category_refused` | `REFUSED` |
| `status` 0, other text, other calls | `API_ERROR` | `REFUSED` |
| `status` 1 to a login, `data.session_id` of 1..64 bytes `0-9 A-Z a-z` | `LOGGED_IN` | `OK` |
| `status` 1 to a login without such a value, or to an ADD without a positive `data.SaleItemID` | `MALFORMED` | `BAD_ANSWER` |
| `status` 1, ADD / UPDATE | `CHANGE_DONE`, one `pos.change_done` | `OK` |
| `status` 1, GROUP_ADD, `data.mode` exactly `created` and `data.SaleItemGroupID` 1..`ICASH_GROUP_ID_MAX` | `CHANGE_DONE`, one `pos.category_done {arg.id, arg.rev, id}`, `done.pos_id` = id | `OK` |
| `status` 1, GROUP_ADD otherwise (no id, a bad id, `mode` missing, `updated` or anything else) | `MALFORMED` | `BAD_ANSWER` |
| `status` 1, GROUP_UPDATE, `data.mode` exactly `updated` and `data.SaleItemGroupID` equal to `arg.group` | `CHANGE_DONE`, one `pos.category_done {arg.id, arg.rev, 0}` | `OK` |
| `status` 1, GROUP_UPDATE, `data.mode` exactly `created` | `CHANGE_REFUSED`, one `pos.category_refused` with the reason `the POS made a new category instead of changing this one` | `REFUSED` |
| `status` 1, GROUP_UPDATE otherwise (another id, no id, `mode` missing or other) | `MALFORMED` | `BAD_ANSWER` |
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
| ITEMS | each named group of the first 4 not yet put by this answer: `pos.put_group`; then `pos.put_item`; then `pos.put_item_name` (skipped and counted when the name holds a NUL) | on the last page (see "The end of the item and group lists"): `pos.pull_complete {largest id read in the pull, arg.count + put}`, count 0 when unsorted or not concluded |
| COMPLETED | first, when `arg.mark_utc > 0`: `sales.put_taken_up_to`; rows `NORMAL`, `Sell`/`ReturnClient`, with a valid `OperationCompleteDate`: their ids in `icash.listed {COMPLETED}` chunks of 16 | the last chunk |
| DELETED | rows `DELETED` with a valid type: `sales.put_receipt` void, night of `OperationCompleteDate`, else of `OperationCreateDate` | - |
| OPEN | rows `POS_OPEN` with a valid type and `OperationCreateDate`: `sales.put_receipt` open, `other = |OperationPayedSum|` (null is 0), and the id into an `icash.listed {OPEN}` chunk | the last chunk, `END` on the last page (an empty last page sends one chunk with no ids) |
| RECEIPT | `data` an object with `OperationID == arg.id`: one `sales.put_receipt` | - |
| GROUPS | `pos.put_category_name {group, name cut to 56, NAME_CUT}`, then `pos.put_category {group, prev_group, order, stand, flags, stand name cut to 52}` | on the last page (as ITEMS): `pos.categories_complete {largest id read in the list, arg.count + put}`, count 0 when unsorted or not concluded |

GROUPS: a row is valid when `SaleItemGroupID` is 1..`ICASH_GROUP_ID_MAX` (integer or digits), `SaleItemGroupName` a
string without a NUL in its first 56 bytes (empty is allowed), `SaleItemGroupOrder` an `int32_t` (integer, or digits
with an optional `-`; null is 0) and `SaleItemGroupStandID` null or 0..`ICASH_GROUP_ID_MAX`; these four must be
present. `StandName` is null, missing or a string, and a stand name without a stand makes the row invalid. `EXTRAS`
(the category is locked against changes from here) is set when the remark, the picture or one of the four
`SaleItemGroupBulmar...` fields holds anything but null or `""`, when the stand is not null or 0, or when a key
outside the 13 known names holds anything but null, `""`, `0` or `"0"` (objects and arrays included).
`SaleItemGroupCreateUserID` and `SaleItemGroupCreateDate` are not read. A name over 56 bytes or a stand name over 52
bytes is cut on a character boundary with `NAME_CUT` / `STAND_CUT`. `prev_group` and `UNSORTED` follow the items rule
below, from the id of the last row whose id was valid; an `arg.prev_id` above `ICASH_GROUP_ID_MAX` makes the page
unsorted.

ITEMS: an id in `SaleItemGroupID` above `ICASH_GROUP_ID_MAX` makes the item invalid (skipped and counted).
`prev_pos_id` is `arg.prev_id` for the first row, then the id of the last row whose id was read (put or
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

### The end of the item and group lists (ruling 38)

A count other than 0 in `pos.pull_complete` or `pos.categories_complete` lets the catalog mark every record the list
did not name as gone, so ITEMS and GROUPS conclude only from the answer's own `TotalRecords` (an integer or a digit
string). With `seen = offset + rows`:

| answer | `done.flags` | complete command |
|---|---|---|
| a valid total, `seen == total` | `END` | `{largest id, arg.count + put}` (0 when unsorted) |
| a valid total, `seen < total`, `rows > 0` (short pages too) | none: the next page starts at `offset + rows` | none |
| a valid total, `seen < total`, `rows == 0` | the answer is `MALFORMED`, outcome `BAD_ANSWER` (a failed pull) | none |
| a valid total, `seen > total` (the total is below the rows already seen) | `END` | `{largest id, 0}`: nothing concluded |
| no total, or one that is not a number (null, a string that is not digits, negative, a fraction, an object) | `END` when `rows < 100`, else none | `{largest id, 0}` on `END` |

The sync module continues a list at `pull_offset + done.rows` (it already does), so a POS that sends fewer rows than
`count=100` asks for is read page by page to its total. COMPLETED, DELETED and OPEN keep the rule "fewer than 100
rows, or `offset + rows >= TotalRecords`".

### `done_arg` (`icash_done_t`)

`rows` (elements of `data.Data`), `total` (`TotalRecords`, 0 when absent or not an integer), `last_id` (ITEMS,
COMPLETED, DELETED, GROUPS: id of the last row whose id was read; OPEN: the last id listed; else `arg.prev_id`), `put`,
`skipped`, `newest_utc` (COMPLETED), `pos_id` (ADD, GROUP_ADD), `answer`, `flags` (`END`, `UNSORTED`), `status`
(RECEIPT).

## Readings of the contract

- A list answer whose `data` or `data.Data` is missing is `MALFORMED`, not an empty last page: an empty last page of
  a catalog pull would mark every remaining item gone. The vendor sends `Data: []` past the end.
- `last_id` of OPEN follows the listed ids, so the next page's chunks chain from the last listed receipt.
- `Bad signature or nonce` is matched exactly, like the session texts.
- A group row must carry `SaleItemGroupStandID` (null allowed) as well as the id, the name and the order: the catalog
  marks a listed category as one whose order and stand are known, so a row without the stand field is not listed.
  `StandName` is only the stand's joined name; when it is missing it is read as null.
- A group id above `ICASH_GROUP_ID_MAX` is not "read": it is neither the previous id of the next row nor the largest id
  of the list, so no command ever carries an id the catalog would take for a local ref.
- An add answered with an id another category already holds is passed on as `pos.category_done`; the catalog answers it
  with `pos.category_failed` (`the POS gave it a number another category has`), never with `pos.category_applied`.
  `parse` sees no slice and cannot check it itself; `icashwire_groups_answer_test` runs the command through the catalog.
- `ICASH_ARG_SORT_OFF` is not honoured for GROUPS: the contract fixes the sort for the group list.
- The contract does not name the receipt line fields for quantity and unit price. `OperationSaleItemPMUQuantity`
  and `OperationSaleItemPrice` were confirmed from live answers on 2026-11-29.

## Layout

- `icashwire.h`: the public contract (fixed).
- `src/icashwire_internal.h`: shared internal types.
- `src/icashwire_types.c` (type table, host), `src/icashwire_text.c` (decimals, ids, local time, cuts),
  `src/icashwire_sign.c`, `src/icashwire_config.c`, `src/icashwire_build.c` and `src/icashwire_body.c` (requests),
  `src/icashwire_read.c` and `src/icashwire_walk.c` (the pull reader, objects, lists, command issue, chunks),
  `src/icashwire_survey.c` (pass one), `src/icashwire_parse.c` (the answer table), `src/icashwire_items.c`,
  `src/icashwire_ops.c` (COMPLETED, DELETED, OPEN), `src/icashwire_receipt.c`, `src/icashwire_groups.c` (the group
  list), `src/icashwire_groups_build.c` (the category push check) and `src/icashwire_groups_answer.c` (the answers to
  the two group writes).
- `tests/`: `icashfx.c` (fake configuration, command recorder, answer documents written with `'` for `"`),
  `icashfx_pos.c` (a catalog run through `hub` with `catalog_module`, including category commands) and
  `icashfx_groups.c` (group list documents in the live shape); one test binary per area: layout, text, build, refuse,
  answer, items, lists, receipt, groups build, groups (rows), groups list (pages), groups answer; `icash_parse_fuzz`
  (every call type from arbitrary bytes, raw or inside a list, receipt or write skeleton, plus generated group rows and
  write answers, with a seeded session; every category command is checked against the catalog's rules) and
  `icash_build_fuzz` (arbitrary wanted bytes, session bytes, configuration values and category entries; every path is
  one of the eight methods, and every group write carries exactly the fields above with the catalog's values).

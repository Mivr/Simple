# Wave 2 contract: `icash` (the POS adapter)

*2026-11-29 · task T200-icash · binds `systems/club/icash/icashwire` and `systems/club/icash/icashsync`*

## 1. Purpose and scope

The venue's point-of-sale system (the POS, the vendor's product "iCash") is the truth for the menu and for
receipts. This adapter mirrors the POS's sale items into `pos` (`catalog`), sends the changes asked for in chat
back to it, and mirrors its receipts into `money` (`sales`). `icashwire` is the stateless codec (one request, one
answer); `icashsync` is the state machine that decides the next call; `root` does the exchange.

Out of scope: item groups (the POS has no call for them; groups are read from items only and are never written),
stock, per-store prices, barcodes, invoices, creating or printing receipts, anything about staff or users of the
POS, any tool (status and "sync now" are `synctool`'s, `plan/wave2/platform.md` section 7).

Binding: `plan/wave2.md` sections 2, 3, 4, 7, 8, 9 and 11 (rulings 1 to 22), `plan/wave2/platform.md` section 5,
`plan/wave2/pos.md` section 10, `plan/wave2/money.md` section 6. The headers `icashwire.h` and `icashsync.h` are
the code form of this file: names, types, constants and signatures are fixed.

Everything about the outside API comes from the vendor document "iCash Client API v.1.3" (the authority) and from
read-only live probes. Field names below are the vendor's. Every value in an example is invented.

## 2. How one call runs

```
CLUB_TICK ──▶ icash_react ── icash.started (signal) + CLUB_NET_WANTED {op, arg} ──▶ root
root: icash_build(session, config, slices, wanted) ──▶ HTTPS POST ──▶ icash_parse(session, wanted, body)
      parse issues pos.* / sales.* / icash.listed commands (each runs through the hub at once)
root ──▶ CLUB_NET_DONE {outcome, http_status, done_arg} ──▶ icash_react ── icash.ended (signal)
```

- One call in flight at most. A call starts only on a `CLUB_TICK`, never on `CLUB_NET_DONE`, and only in a wall
  second later than the previous start: at most one call per second, five per 5 s against the POS's 20 per 5 s,
  and the nonce (section 6) can be the wall second itself.
- `build` and `parse` are pure: their only memory is the root-owned session (`icash_session_t`, 304 bytes).
  The session holds the POS session id, the last nonce, the login state, and a copy of the non-secret mapping
  keys that `build` writes and `parse` reads (`parse` gets no `config`). The API key and the secret are read from
  `config` by `build` on every call and are never copied into the session, a slice, an event or done bytes.
- All sync state is in one slice, `icash_slice_t` (4,368 bytes), changed only by `icash_fold`, and only by the
  module's own signals (ruling 26): none of it is stored, it starts zeroed at every start (9.5), and the
  module appends nothing to the log. What must survive a restart is already durable elsewhere: the catalog
  (`pos`), the receipts and the "taken up to" mark (`sales`), and the POS itself.

## 3. Event types

Version 1, rank 0, every row `EV_EPHEMERAL`. The module has **no facts** (ruling 26): its bookkeeping travels as
signals that its own fold consumes and no reactor consumes, so the runtime folds them and then hands them to the
root as effects, which the root ignores (it acts only on `CLUB_NET_WANTED`); `hub_replay` never sees them because
they are never in the log. The reactor also emits the root signal `CLUB_NET_WANTED`. Table `icash_types` (defined in `icashwire`, referenced by `icashsync_module`).

| id | name | kind | payload | bytes | emitted by | consumed by |
|---|---|---|---|---|---|---|
| 0x0800 | `icash.listed` | command | `icash_listed_t` | 72 | `icash_parse` | `icash_react` |
| 0x0880 | `icash.started` | signal | `icash_started_t` | 64 | `icash_react` | `icash_fold` |
| 0x0881 | `icash.ended` | signal | `icash_ended_t` | 72 | `icash_react` | `icash_fold` |
| 0x0882 | `icash.queued` | signal | `icash_queued_t` | 72 | `icash_react` | `icash_fold` |
| 0x0883 | `icash.counts` | signal | `icash_counts_t` | 8 | `icash_react` | `icash_fold` |
| 0x0884 | `icash.sync_requested` | signal | `icash_sync_requested_t` | 8 | `icash_react` | `icash_fold` |
| 0x0885 | `icash.rejected` | signal | `icash_rejected_t` | 8 | `icash_react` | `icash_fold` |

Commands `parse` issues to other subsystems: `pos.put_group`, `pos.put_item`, `pos.put_item_name`,
`pos.pull_complete`, `pos.change_done`, `pos.change_refused`, `sales.put_receipt`, `sales.put_taken_up_to`.

Wiring (`icashsync_module`, name `icashsync`): fold `icash_fold` on `ICASH_SLICE` (= `CLUB_SLICE_ICASH`, 4,368
bytes), `in` = the six signals. Reactor `icash_react`, rank `CLUB_RANK_SYNC`, `in` = {`CLUB_TICK`, `CLUB_SYNC_NOW`,
`CLUB_NET_DONE`, `icash.listed`}, `reads` = {`ICASH_SLICE`, `CLUB_SLICE_POS`, `SALES_SLICE`,
`CLUB_SLICE_CALENDAR`}, `emits` = the six signals and `CLUB_NET_WANTED`, `max_emit` = `ICASH_MAX_EMIT` = 3
(ruling 15). No reactor (of this module or any other) may list an `icash.*` signal in `in`: a consumed one
would no longer reach the root, and the hub's outbox rule would not apply. They are not outputs in the sense of
platform 1.2 (a fold consumes them), so the hub adds no outbox entry for them. Fan-out: W(`CLUB_TICK`) = 3, W(`CLUB_NET_DONE`) = 1, W(`CLUB_SYNC_NOW`) = 1, W(`icash.listed`) = 1.
Slices `CLUB_SLICE_ICASH + 1 .. + 3` stay unused.

`icash_adapter`: name `pos` (what `get_sync_status` and `sync_now` show), id `CLUB_ADAPTER_ICASH`, `sync_slice`
`ICASH_SLICE`, `session_bytes` `sizeof(icash_session_t)` (304), `build` `icash_build`, `parse` `icash_parse`,
`status` `icash_status`.

### 3.1 `icash.listed` (command)

Issued by `parse` for list rows whose receipt may need a full fetch. `pass`: `ICASH_PASS_COMPLETED` 1 (rows of the
completed list) or `ICASH_PASS_OPEN` 2 (rows of the open list); `n` 0..16 ids in `ids[0..n)`, the rest 0; `prev_id`
(open pass only: the id of the row before `ids[0]` in the same pass, 0 for the first); `flags`
`ICASH_LISTED_END` 1 (the last chunk of the pass), `ICASH_LISTED_UNSORTED` 2 (the pass is not in ascending id
order). Rejection: `icash.rejected {command 0x0800, reason ICASH_REJECT_BAD_COMMAND 1}` when `pass` is not 1 or 2,
`n` > 16, an id below `n` is 0, an id at or above `n` is not 0, a reserved byte is not 0, or flags has other bits.
`parse` never issues such a command; the rejection exists so a defect is counted (`n_rejected`, for the session).
Output: at most one `icash.queued` (9.5), else nothing.

### 3.2 Signals

All six are signals, including `icash.sync_requested` and `icash.rejected`: neither records anything the
adapter cannot get again (a lost sync request is a sync that happens at its period anyway; a rejection only
counts a defect of `parse`), so nothing of this module is stored.

| signal | fields | meaning |
|---|---|---|
| `icash.started` | `call` (from 1, +1 per call), `op` (`icash_op_t`), `arg` (`icash_arg_t`, the exact `CLUB_NET_WANTED.arg`) | a call was asked of the root |
| `icash.ended` | the layout of `club_net_done_t` (`retry_after_s` included) with `adapter` replaced by `note` (`ICASH_NOTE_*`); `done` is `icash_done_t` | the call ended (or was given up) |
| `icash.queued` | `pass`, `n` 0..16, `overflow` 0/1, `ids` | receipts to fetch one by one |
| `icash.counts` | `waiting`, `failed` | `pos_change_counts` as last seen |
| `icash.sync_requested` | all zero | `sync_now` was asked |
| `icash.rejected` | `command`, `reason` | a bad `icash.listed` |

`note`: `NONE` 0; `STALE` 1 (a push whose `build` refused because the change moved on); `NOT_CONFIGURED` 2 (a
`build` refusal for any other reason); `GIVEN_UP` 3 (no `CLUB_NET_DONE` within `ICASH_GIVE_UP_S` = 60 s: only
in the same process, which the root's guarantee in platform 5.2 rules out; kept as a defence).

## 4. Payloads that travel between wire and sync

### 4.1 `icash_arg_t` (the 56 argument bytes of `CLUB_NET_WANTED`)

| field | ops | meaning |
|---|---|---|
| `now_utc` | all | wall seconds of the tick that started the call (> 0); the nonce and every "now" of `build` |
| `from_utc` | COMPLETED, DELETED | lower time bound of the pass (0 for COMPLETED = "from configuration", 6.3) |
| `mark_utc` | COMPLETED offset 0 | a "taken up to" mark that `parse` issues first (0 none) |
| `offset` | list ops | row offset of the page |
| `prev_id` | ITEMS, OPEN | id of the last row read on earlier pages of the same pull or pass (0 on the first) |
| `count` | ITEMS | items put by earlier pages of the pull |
| `id` | RECEIPT, ADD, UPDATE | OperationID, or the change id |
| `rev` | ADD, UPDATE | the change's rev being pushed |
| `flags` | ITEMS, OPEN | `ICASH_ARG_SORT_OFF` 1 (send no sort), `ICASH_ARG_UNSORTED` 2 (an earlier page broke the order) |

Ops (`icash_op_t`): `ITEMS` 1 get-sale-items page, `COMPLETED` 2 operations-list of completed receipts,
`DELETED` 3 operations-list of deleted receipts, `OPEN` 4 operations-list of open receipts, `RECEIPT` 5
get-operation, `ADD` 6 add-sale-item, `UPDATE` 7 update-sale-item. `deadline_ms` is `ICASH_DEADLINE_LIST_MS`
15,000 for ops 1 to 4 and `ICASH_DEADLINE_MS` 10,000 otherwise.

### 4.2 `icash_done_t` (the 48 `done_arg` bytes, written only by `parse`; all zero when `parse` did not run)

`newest_utc` (largest completion time on a COMPLETED page), `rows` (array length of `data.Data`), `total`
(`data.TotalRecords`), `last_id` (id of the last row whose id was read, else `arg.prev_id`), `put` (items or
receipts put), `skipped` (records that failed validation), `pos_id` (an add's new SaleItemID), `answer`
(`icash_answer_t`), `flags` (`ICASH_DONE_END` 1 = the last page of the pull or pass, `ICASH_DONE_UNSORTED` 2),
`status` (RECEIPT: the `sales` status put, 1..3, or `ICASH_FETCHED_SKIPPED` 0).

## 5. The slice `icash_slice_t` (4,368 bytes; ruling 14: far under 64 KB)

| part | capacity | bytes | full |
|---|---|---|---|
| `arg`, `call`, `op` (0 = idle), `started_utc` | one call | 72 | - |
| times and counters of status, back-off, the pull, the three receipt passes, the detail budget, the mark | - | 200 | - |
| `queue[ICASH_QUEUE_CAP]` receipt ids to fetch, FIFO from `queue_head`, `queue_len` used | 512 | 2,048 | ids that do not fit are dropped and `overflow` is recorded; a completed pass that overflowed sets no mark, so its receipts are listed again by the next pass |
| `fetched[ICASH_FETCHED_CAP]` ring of {receipt, status fetched} (the "refused memory") | 256 | 2,048 | the oldest entry is overwritten |

Assumptions: about 100 receipts and 10 voids a night, 150 nights a year, up to 30 receipts stuck open at once,
216 items in three pages. The queue holds five nights of receipts (a first start with seven nights of history fills
it over two passes); the ring remembers about two nights of fetches. A zeroed slice is a fresh start: nothing in
flight, nothing pulled, every pass due at once.

## 6. Authentication

All on `config` and the session, inside `build` and `parse`:

1. **Nonce.** `nonce = max(session.last_nonce + 1, arg.now_utc)`, decimal, no sign. `arg.now_utc` is the tick's
   wall second, and calls start in strictly later seconds (2), so the nonce normally equals the wall second and
   grows across restarts without being stored. `session.last_nonce` is set only when `build` returns true.
2. **Signature.** `icash_sign(secret, nonce, warehouse, key)`: HMAC-SHA256 (`lib/fmt/hmac`) with key = the bytes of
   `ICASH_SECRET` and message = the ASCII bytes of the nonce digits, then `ICASH_WAREHOUSE` as written, then
   `ICASH_KEY`, no separators; written as 64 upper-case hex digits. False for `nonce <= 0`, an empty part, or a
   failed HMAC. Test vector (invented): secret `s3cret`, nonce `1764964800`, warehouse `4711`, key `k3y` hash the
   message `17649648004711k3y`; the test checks against an independently computed tag.
3. **Login.** When `session.state` is not `ICASH_SESSION_OPEN`, `build` writes the login request instead of the
   wanted op and sets `state = LOGIN_SENT`. `parse` then reads the login answer: `data.session_id` a string of 1 to
   64 bytes of `0-9 A-Z a-z` → copied to `session.ses`, `state = OPEN`, answer `LOGGED_IN`, outcome OK. The wanted
   op did not run; its cursor did not move, so the next tick starts it again (one more call). Any other login
   answer sets `state = NONE`.
4. **Session lost.** An answer with `status` 0 and `error_message` exactly `Session expired` or `Missing value
   for ses` sets `state = NONE`, answer `SESSION_LOST`, outcome `CLUB_NET_REFUSED`; the fold neither backs off nor
   records a failure; the next call logs in and the op is repeated. More than `ICASH_RELOGINS_MAX` = 3
   `LOGGED_IN` / `SESSION_LOST` answers in a row without a data answer count as an `UNAUTHORIZED` failure.
5. **Access denied.** `error_message` starting with `Access denied` (the POS says `Access denied!` for a key whose
   user lacks API rights) or exactly `Authentication Error` (login): answer `ACCESS_DENIED`, outcome
   `CLUB_NET_UNAUTHORIZED`, status "the credentials were refused", back-off (9.4). For a push this is not a
   refusal of the change: the change stays waiting and goes through once the key's rights are fixed. The session
   is kept, except after a login answer.
6. **Bad signature.** `Bad signature or nonce`: answer `BAD_SIGNATURE`, outcome `UNAUTHORIZED`, and
   `session.last_nonce += ICASH_NONCE_BUMP_S` (3,600): if the cause was a nonce the POS had already seen (the wall
   clock went back), the next call passes; if the secret is wrong, the status shows it.
7. HTTP 429 keeps the session (vendor rule); no login loop.

## 7. Requests (`icash_build`)

`build(session, config, slices, wanted, scratch, request)` returns false, writing nothing to `request` and
nothing to the session, when: any argument is NULL; `wanted->adapter` is not `CLUB_ADAPTER_ICASH`; `op` is not
1..7; `arg.now_utc <= 0`; a required config key is missing or invalid (section 10); for ADD and UPDATE the
catalog slice is missing, `pos_change_get(catalog, arg.id)` is false, the change is not WAITING, its rev is not
`arg.rev`, or ADD with `pos_id != 0` / UPDATE with `pos_id == 0`; or the request does not fit `scratch`. The root
then answers `CLUB_NET_REFUSED` with status 0 and no exchange: **a missing key causes no outside call.**

Otherwise every string of `request` points into `scratch`: method `POST`, host `icash_host` (`v5.icash.bg`, the
vendor's production host), path `/clientapi/v1/<method>`, content type `application/x-www-form-urlencoded`,
authorization empty (the credentials are form fields), body `name=value` pairs joined by `&`, every value
percent-encoded with `url_pct_encode` (so `Sell,ReturnClient` is `Sell%2CReturnClient`), in exactly this order:

| op | method | fields after `api_key`, `nonce`, `signature` |
|---|---|---|
| login | `login` | `WareHouseID`, `UserID` |
| ITEMS | `get-sale-items` | `ses`, [`sort=SaleItemID`, `order=ASC` unless `SORT_OFF`], `offset`, `count=100` |
| COMPLETED | `operations-list` | `ses`, `OperationStatus=NORMAL`, `OperationType=Sell,ReturnClient`, `OperationCompleteDateFrom=<from>`, `sort=OperationCompleteDate`, `order=ASC`, `offset`, `count=100` |
| DELETED | `operations-list` | `ses`, `OperationStatus=DELETED`, `OperationType=Sell,ReturnClient`, `OperationCreateDateFrom=<from>`, `sort=OperationID`, `order=ASC`, `offset`, `count=100` |
| OPEN | `operations-list` | `ses`, `OperationStatus=POS_OPEN`, `OperationType=Sell,ReturnClient`, `sort=OperationID`, `order=ASC`, `offset`, `count=100` |
| RECEIPT | `get-operation` | `ses`, `OperationID` |
| ADD | `add-sale-item` | `ses`, `SaleItemInventoryID=<inv>`, `SaleItemName=<name>`, `SaleItemCashRegisterName=<name>`, `SaleItemType=PRODUCT`, `SaleItemPrimaryMeasureUnitID=<unit>`, `SaleItemTaxGroupID=<tax group>`, `SaleItemSellPrice=<price>`, `SaleItemForbidSales=<forbid>`, `SaleItemSaleItemGroupID=<group>` |
| UPDATE | `update-sale-item` | `ses`, `EditSaleItemID=<pos id>`, then by mask in this order: NAME `SaleItemName`, `SaleItemCashRegisterName`; PRICE `SaleItemSellPrice`; GROUP `SaleItemSaleItemGroupID`; SALES `SaleItemForbidSales` |

Explicit status and type filters are always sent: live, an unknown or missing status filter returned every status
and a stock count appeared without the type filter. `<from>` is `icash_local_text(from)`: local wall time
`YYYY-MM-DD HH:MM:SS` (`eutime_local_day` and `eutime_offset_s` with `CLUB_UTC_OFFSET_S`). COMPLETED with
`from_utc` 0 uses local midnight of `ICASH_RECEIPTS_FROM`, or `now_utc - ICASH_DEFAULT_HISTORY_S` (7 days) without
the key. `<price>` is euro with two decimals from `price_cents` (`650` → `6.50`); numbers are decimal without
leading zeros. A retire is UPDATE with mask SALES and `SaleItemForbidSales=1`; a restore sends `0`.

Example (invented values; `ses` and signature shortened here, full length on the wire):

```
POST /clientapi/v1/get-operation
api_key=k3y&nonce=1764964800&signature=9F2C...E41A&ses=0a1b...9f&OperationID=5021
```

## 8. Answers (`icash_parse`)

`parse(session, wanted, http_status, body, arena, out, done_arg)` first zeroes `done_arg`. Its result and
`done.answer`:

| case | answer | outcome |
|---|---|---|
| `http_status` 429 | `HTTP_ERROR` | `CLUB_NET_LIMITED` |
| 401, 403 | `HTTP_ERROR` | `CLUB_NET_UNAUTHORIZED` |
| any other status but 200 | `HTTP_ERROR` | `CLUB_NET_BAD_ANSWER` |
| not one valid JSON object, no top-level `status`, a command returned false | `MALFORMED` | `CLUB_NET_BAD_ANSWER` |
| `status` 0 (number or `"0"`), by `error_message` | 6.4, 6.5, 6.6, below | as there |
| `sort must be in list` (prefix), op ITEMS | `SORT_REFUSED` | `CLUB_NET_REFUSED` |
| any other text, op ADD or UPDATE | `CHANGE_REFUSED` | `CLUB_NET_REFUSED` |
| any other text, other ops | `API_ERROR` | `CLUB_NET_REFUSED` |
| `status` 1, login sent | `LOGGED_IN` | `CLUB_NET_OK` |
| `status` 1, ADD with a valid `data.SaleItemID`, or UPDATE | `CHANGE_DONE` | `CLUB_NET_OK` |
| `status` 1, other ops | `DATA` | `CLUB_NET_OK` |

Errors arrive as HTTP 200 with `status` 0; the HTTP status is judged first because a 429 may come from the web
server without the API fields. Any answer that is not a login success while `state == LOGIN_SENT` sets `state =
NONE`.

**Robustness.** The body is outside input of at most 1 MiB (the root's limit). It is read twice with `jpull`, never
copied: pass 1 validates the whole document and finds the top-level `status` and `error_message` (keys may come
in any order); pass 2, only for `status` 1, walks `data` and issues commands. So a broken document issues
nothing. Limits: depth `ICASH_JSON_DEPTH` 16, `skip_overlong` on, scratch `ICASH_STRING_MAX_BYTES` 4,096 from
`arena` (a longer string, such as an electronic receipt text, is validated and skipped; a longer field that the
adapter needs makes its record invalid). Unknown keys are ignored. Ids and flags are accepted as JSON integers or
as strings of digits; money as strings or numbers matching `-?[0-9]{1,13}(\.[0-9]{1,6})?` (no exponent), converted
by `icash_cents` to cents rounded half away from zero. A record that fails validation is skipped and counted in
`done.skipped`. A `pos.change_refused` reason is `error_message` with control bytes and NUL as spaces, cut by
`icash_cut_text` to 64 bytes on a character boundary (jpull guarantees UTF-8). Fuzzed (section 13).

### 8.1 ITEMS: one page of sale items

Per row of `data.Data`, valid when: `SaleItemID` 1..4294967295; `SaleItemStatus` `Normal` (status 0) or `Deleted`
(1); `SaleItemForbidSales` 0 or 1; `SaleItemSellPrice` money; `SaleItemTaxGroupID` and
`SaleItemPrimaryMeasureUnitID` integers 0..4294967295 (null is 0); `SaleItemInventoryID` a string; `SaleItemGroupID`
null, empty, or a comma list of positive integers (spaces around entries allowed); `SaleItemName` a string. Then:

1. Groups: the first 4 ids (`GROUPS_CUT` if more). Names from `SaleItemGroupName`: with one id the whole string;
   with more, the string split at `,` with leading spaces removed, used only when the part count equals the id
   count. Each group with a known name that was not yet put by this answer: `pos.put_group {group, name cut to 56,
   NAME_CUT}`. A group whose name is unknown is not put (the item still names it).
2. `pos.put_item {pos_id, prev_pos_id, price (cents, clamped to int32), tax_group, unit, groups, n_groups, status,
   forbid, flags, inv}`: inventory number cut to 20 bytes with `INV_CUT`.
3. `pos.put_item_name {pos_id, name cut to 56, NAME_CUT}`, skipped (and counted) when the name is not valid text.

`prev_pos_id`: for the first row `arg.prev_id`, then the id of the last row whose id was read (put or not, so an
item that fails validation is not taken for gone). **Fallback:** when a row's id is not above that previous id, or
`arg.flags` has `UNSORTED`, the put carries `prev_pos_id = pos_id` (gone detection off for it), as does every later
put of this answer, and `done.flags` gets `UNSORTED`. **The last page** (`rows < 100`, or `offset + rows >=
TotalRecords`) sets `END` and then issues `pos.pull_complete {last_pos_id = largest id read in the pull, count =
arg.count + put}`, with `count = 0` when the pull was unsorted, which yields nothing in `catalog` (pos 6.2): gone
detection is switched off, never wrong. The vendor document marks `SaleItemID` sortable; if the POS answers
`sort must be in list...` the sync module restarts the pull without `sort` and unsorted for the rest of the
session (9.3).

### 8.2 COMPLETED: completed receipts by completion time

First, when `arg.mark_utc > 0`: `sales.put_taken_up_to {arg.mark_utc}`. Then the rows with `OperationStatus`
`NORMAL`, `OperationType` `Sell` or `ReturnClient`, an id and a valid `OperationCompleteDate`
(`icash_local_utc`): their ids, in list order, as `icash.listed {COMPLETED, n, ids}` in chunks of 16. Other rows
are skipped and counted. `done.newest_utc` is the largest completion time. The list row carries no payments and no
lines, so it cannot give cash, card or tip: each new receipt needs one `get-operation` (8.5).

### 8.3 DELETED: voided orders by creation time

Each row with `OperationStatus` `DELETED` and a valid type: `sales.put_receipt {receipt, night, complete_utc 0,
amounts 0, reg (10), status void, kind}`; night `eutime_night` of `OperationCompleteDate` if valid, else of
`OperationCreateDate`; neither: skipped. No fetch: a void counts nothing, and repeated puts are free.

### 8.4 OPEN: receipts held open on the POS

Each row with `OperationStatus` `POS_OPEN` and a valid type: `sales.put_receipt {status open, complete_utc 0,
cash 0, card 0, other = |OperationPayedSum| in cents, tip 0, reg, kind, night of OperationCreateDate}` (an open
receipt counts only in `open_cents`, money 3.2, so the split does not matter yet). The ids go as `icash.listed
{OPEN, n, prev_id, ids}` in chunks of 16 in list order, `prev_id` chained from `arg.prev_id`, `UNSORTED` as in 8.1
when an id is not above the one before, and `END` on the last chunk of the last page (an empty last page sends
one `icash.listed {OPEN, 0, prev_id, END}`). The sync module uses these ranges to find receipts that left the open
state (9.5).

### 8.5 RECEIPT: one full receipt

`data` must be an object with `OperationID == arg.id`; otherwise skipped (`done.status` 0). Conversion to one
`sales.put_receipt`:

| field | from |
|---|---|
| `receipt` | `OperationID` |
| `reg` | `OperationCashRegisterID` in `ICASH_DOOR_REGISTERS` → door 1, in `ICASH_BAR_REGISTERS` → bar 2, anything else or null → other 3 |
| `status` | `OperationStatus` `NORMAL` → complete 2; `POS_OPEN`, `TEMP` → open 1; `DELETED` → void 3; any other value (`EDITED`, `FOR_DOWNLOAD`, `DOWNLOADED`, unknown) → skipped |
| `kind` | `OperationType` `Sell` → sale 1, `ReturnClient` → refund 2, other → skipped |
| `cash`, `card`, `other` | sum of `|PaymentSum|` over `OperationPayments` by `PaymentPayTypeID`: in `ICASH_CASH_PAY_TYPES` → cash, in `ICASH_CARD_PAY_TYPES` → card, else other; each sum clamped to `INT32_MAX` |
| `tip` | sum over `OperationSaleItems` with `OperationSaleItemStatus` `NORMAL` and `SaleItemInventoryID` byte-equal to an entry of `ICASH_TIP_ITEMS` of `round(qty x price)`, exactly: `q5` = quantity in units of 10^-5, `p5` = unit price in 10^-5 EUR, `|q5|` and `|p5|` at most 10^9 (else skipped), cents = `q5 x p5 / 10^8` rounded half away from zero; then absolute value, then at most `cash + card + other` |
| `complete_utc` | complete: `icash_local_utc(OperationCompleteDate)` (no valid time: skipped); open and void: 0 |
| `night` | complete: `eutime_night(complete_utc, CLUB_UTC_OFFSET_S)`; open and void: of `OperationPosCompleteDate`, else `OperationCompleteDate`, else `OperationCreateDate` (none valid: skipped) |

`icash_local_utc(text)`: exactly `YYYY-MM-DD HH:MM:SS` (19 bytes, a real date, hours 00-23, minutes and seconds
00-59) read as local wall time and converted with `eutime_local_to_utc(day, second, CLUB_UTC_OFFSET_S)` (its README
fixes the skipped and the repeated hour); `0000-00-00 00:00:00`, empty and null are "no time" (false). The POS
gives no offset; its strings are local wall time (inferred from the fiscal receipt stamp; see the checklist).

### 8.6 ADD and UPDATE

ADD success: `pos.change_done {change = arg.id, rev = arg.rev, pos_id = data.SaleItemID}`; `done.pos_id` set. A
success without a positive `data.SaleItemID` is `MALFORMED` (outcome unknown, 9.4). UPDATE success:
`pos.change_done {arg.id, arg.rev, pos_id 0}`. A POS error that is not 6.4 to 6.6: `pos.change_refused {arg.id,
arg.rev, reason}`. Nothing is issued for a transport failure, a 429, or a lost session (pos section 10).

## 9. The sync module

### 9.1 Reactor (`icash_react`)

| input | condition | emits |
|---|---|---|
| `CLUB_TICK {now}` | `now <= 0` | nothing |
| | `pos_change_counts` differs from `waiting`/`failed` | `icash.counts` (first) |
| | a call in flight and `now >= started_utc + 60` | `icash.ended {call, op, note GIVEN_UP, outcome TIMEOUT, http 0, now}` |
| | idle and `icash_pick(...)` gives a call | `icash.started {call + 1, op, arg}` then `CLUB_NET_WANTED {call + 1, op, CLUB_ADAPTER_ICASH, deadline, arg}` |
| `CLUB_SYNC_NOW {adapter}` | adapter is `CLUB_ADAPTER_ICASH` and some wanted flag is 0, or `retry_at_utc` > 0 and the last outcome is not LIMITED, or `config_retry_utc` > 0 | `icash.sync_requested` |
| `CLUB_NET_DONE` | adapter `CLUB_ADAPTER_ICASH`, a call in flight, `call` equal | `icash.ended` (a copy, `adapter` replaced by `note`): note STALE when outcome REFUSED, status 0, `done_arg` zero, op ADD/UPDATE and the change is gone, not waiting or at another rev; note NOT_CONFIGURED for any other such build refusal; else NONE |
| | anything else | nothing |
| `icash.listed` | bad (3.1) | `icash.rejected` |
| | COMPLETED | `icash.queued {COMPLETED, ids with icash_needs_fetch(s, sales, id, SALES_STATUS_COMPLETE), overflow}` when n > 0 or overflow |
| | OPEN, not UNSORTED | complement (9.5): `icash.queued {OPEN, ...}` when n > 0 or overflow |

At most 3 events per input (`counts`, `started`, `CLUB_NET_WANTED`). A tick with nothing to do emits nothing.

### 9.2 `icash_pick(sync, catalog, sales, cal, now, out)`: the next call

False when a call is in flight, when `now <= started_utc` and `now >= started_utc - ICASH_CLOCK_BACK_S` (5: a
clock moved back by more is not waited for), when `now < retry_at_utc`, or when `not_configured` and `now <
config_retry_utc`. Otherwise the first that applies:

| # | when | call |
|---|---|---|
| 1 | `pull_active` | ITEMS {`pull_offset`, `pull_prev`, `pull_count`, flags `SORT_OFF` if `sort_off`, `UNSORTED` if `pull_unsorted`} |
| 2 | `pos_next_waiting(catalog, 0)` = c > 0 | with `pull_before_push` or `pull_done_utc == 0`: ITEMS offset 0 (a pull first); else ADD {c, rev} when the change's `pos_id` is 0, UPDATE {c, rev} otherwise |
| 3 | `pass_active` | COMPLETED {`pass_from_utc`, `pass_offset`} |
| 4 | `deleted_active` | DELETED {`deleted_from_utc`, `deleted_offset`} |
| 5 | `open_active` | OPEN {`open_offset`, `open_prev`, `UNSORTED` if `open_unsorted`} |
| 6 | `queue_len > 0`, `now >= detail_pause_utc`, and `detail_calls < ICASH_DETAIL_BUDGET` (900) or `now >= detail_window_utc + 3600` | RECEIPT {queue head} |
| 7 | `pull_wanted` or `now >= pull_started_utc + ICASH_CATALOG_S` (600) | ITEMS offset 0 |
| 8 | `pass_wanted` or `now >= pass_started_utc + period`, period `ICASH_RECEIPTS_RUNNING_S` 120 when `icash_running`, else `ICASH_RECEIPTS_IDLE_S` 900 | COMPLETED offset 0, `from_utc` = `max(sales_taken_up_to - ICASH_OVERLAP_S, 1)` or 0 when nothing was taken, `mark_utc` = `mark_utc` when `queue_len == 0`, else 0 |
| 9 | `deleted_wanted` or `now >= deleted_started_utc + 600` | DELETED offset 0, `from_utc = now - ICASH_DELETED_WINDOW_S` (1 day) |
| 10 | `open_wanted` or `now >= open_started_utc + 600` | OPEN offset 0 |

Every call carries `arg.now_utc = now`. Row 1 before row 2 keeps every push out of a running pull (pos 10.4);
pushes come before everything else ("at once": the root ticks right after every tool call that writes).

**Running night** (`icash_running`): true when `cal_events_between(cal, now, now + 1, ...)` returns a known event
(ruling 20, `core.brand != 0`) with status published or completed and `start_utc - 3600 <= now < end_utc + 3600`,
or when a receipt completed in the last `ICASH_ACTIVE_S` (1,800 s: `now - newest_utc < 1800`). Why the calendar:
the reactor cannot read configuration, the calendar is the venue's own statement of when it is open, and it is
already in `clubd` behind a fixed selector; the activity rule covers sales on a night nobody entered. Without
either, receipts are read every 15 minutes, so a night's first receipt shows within 15 minutes and the rest within
2.

### 9.3 Folds (`icash_fold`)

The fold consumes only the module's six signals. Applying one of them twice gives the bytes of once (`started`
with `call <= call` and `ended` with no call in flight or another call are ignored; `queued` skips ids already
queued), except `rejected`, which counts. Other types, wrong versions and NULL change nothing.

**`icash.started`**: `call`, `op`, `arg`, `started_utc = arg.now_utc`. Offset 0 of ITEMS: `pull_active` 1,
`pull_wanted` 0, `pull_started_utc`, cursor 0, `pull_unsorted = sort_off`. Offset 0 of COMPLETED: `pass_active` 1,
`pass_wanted` 0, `pass_started_utc`, `pass_from_utc`, `pass_offset` 0, `pass_overflow` 0. Offset 0 of DELETED and
OPEN: likewise for their fields (`open_prev` 0, `open_unsorted` 0). RECEIPT: a new detail window (`detail_window_utc
= now`, `detail_calls` 1) when none or the last is 3,600 s old, else `detail_calls` + 1.

**`icash.ended`** (t = `now_utc`, or `started_utc` when 0): `op` = 0, then the first matching row:

| case | effect |
|---|---|
| note NOT_CONFIGURED | `not_configured` 1, `config_retry_utc = t + 900`, failure time t, `last_outcome = CLUB_NET_NOT_CONFIGURED` |
| note STALE | nothing more (the next tick pushes the new rev) |
| answer LOGGED_IN or SESSION_LOST | `relogins` + 1; above 3: a failure UNAUTHORIZED (9.4), `relogins` 0 |
| answer SORT_REFUSED | `sort_off` 1, `pull_unsorted` 1, pull cursor 0 (the pull starts over, unsorted) |
| answer CHANGE_REFUSED | failure time t, `last_outcome` REFUSED, `pull_wanted` 1; no back-off (the POS answered) |
| outcome OK | success: `last_ok_utc = t`, `last_outcome` 0, streaks 0, `not_configured` 0, `relogins` 0, `skipped += done.skipped`; then the op row below |
| any other outcome (also note GIVEN_UP) | failure (9.4) |

On success, by op:

| op | effect |
|---|---|
| ITEMS | END: `pull_active` 0, `pull_done_utc = t`, `pull_before_push` 0. Else `pull_offset += rows`, `pull_prev = last_id`, `pull_count += put`, `pull_unsorted` \|= UNSORTED; when `pull_offset >= ICASH_PULL_PAGES_MAX x 100` (800) the pull stops without `pull_complete` |
| COMPLETED | `newest_utc = max`; if `arg.mark_utc > 0` and `mark_utc <= arg.mark_utc`: `mark_utc` 0 (issued). END: `pass_active` 0 and, unless `pass_overflow`, `mark_utc = max(mark_utc, pass_started_utc - ICASH_COMPLETE_LAG_S)`. Else `pass_offset += rows`, stop at 2,000 rows without a mark |
| DELETED, OPEN | END: active 0. Else offset `+= rows` (stop at 1,000); OPEN also `open_prev = last_id`, `open_unsorted` \|= UNSORTED |
| RECEIPT | the queue head is removed when it equals `arg.id`; `fetched` gets {`arg.id`, `done.status`}; `head_attempts` 0 |
| ADD, UPDATE | `pull_wanted` 1 (a pull right after every push) |

**`icash.queued`**: each id not already queued is appended while there is room; `overflow` with pass COMPLETED
sets `pass_overflow`. **`icash.counts`**: the two counts. **`icash.sync_requested`**: `pull_wanted`,
`pass_wanted`, `deleted_wanted`, `open_wanted` 1; `config_retry_utc` 0; `retry_at_utc` 0 and `fail_streak` 0 unless
`last_outcome` is LIMITED. **`icash.rejected`**: `n_rejected` + 1, saturating.

### 9.4 Failures and back-off

A failure records `last_failure_utc = t` and `last_outcome`. Then:

- **LIMITED** (429). Let r = `min(ended.retry_after_s, ICASH_RETRY_AFTER_MAX_S)` (3,600; ruling 27: the root's copy
  of the `Retry-After` header, 0 when there was none). For RECEIPT, details pause until `t + r` when r > 0, else
  until `max(detail_window_utc + 3600, t + ICASH_DETAIL_PAUSE_S)`, and `retry_at_utc = t + 10`; for any other op
  `limited_streak` + 1 and `retry_at_utc = t + r` when r > 0, else `t + min(10 x 2^(streak-1), 900)`. The request
  did not run (vendor rule), so nothing else changes. The cap keeps a wrong header from stopping a whole night.
- **every other outcome**: `fail_streak` + 1 (at most 8) and `retry_at_utc = t + min(ICASH_RETRY_BASE_S x
  2^(streak-1), ICASH_RETRY_CAP_S)`: 60, 120, 240, 480, 900, 900 s. This is the push retry schedule too.
- an ADD that ended TIMEOUT, UNREACHABLE, BAD_ANSWER, TOO_LARGE or GIVEN_UP may have reached the POS:
  `pull_before_push` 1 and `pull_wanted` 1. The next push waits for a complete pull, in which `catalog` binds the
  add by its inventory number `CLUB-<key>` if it arrived (pos 6.1); otherwise the add is sent again.
- a RECEIPT that ended REFUSED, BAD_ANSWER or TOO_LARGE: `head_attempts` + 1; at 3 the head is removed, recorded
  in `fetched` as skipped, and `skipped` + 1, so one bad receipt cannot stop the queue.
- cursors of an active pull or pass are kept: the same page is asked again after the back-off.

### 9.5 Receipts, the mark, and what a restart resumes

- **Completed pass** from `taken - 1800 s`. A listed id is fetched when `icash_needs_fetch`: not queued, and
  `sales_receipt` is unknown or not complete, and `fetched` has no entry for it with status complete or skipped
  (a receipt `sales` refused is fetched once, not at every poll of the overlap).
- **Open pass and its complement.** For an `icash.listed {OPEN}` chunk, the receipts that `sales_open_receipts`
  (lowest 256) holds as open and that lie strictly between `prev_id` and `ids[0]`, between consecutive ids, or above
  the last id when `END`, are no longer open on the POS (paid, or deleted): they are queued unless `fetched` holds
  them with a status other than open. At most 16 per chunk; more set `overflow` and are found 10 minutes later.
- **Deleted pass** of the last day puts voids directly.
- **The mark.** A completed pass that read every page without overflow sets `mark_utc = start - 120 s`: every
  receipt completed by then was listed. It is sent to `sales.put_taken_up_to` by the first page of the next
  completed pass, and only when the queue is empty, so every listed receipt has been put (or skipped) first. The
  mark lags by one period; `sales` keeps it in 600 s steps.
- **Restart.** Slice and session start zeroed. The first tick: `icash.counts` if changes are waiting, then one
  call: ITEMS offset 0, because `pull_done_utc` is 0 (row 2 or row 7 of 9.2), and its build is a login, because
  the session is empty; the next tick repeats ITEMS for real. No push goes out before that full pull, so an add
  whose answer was lost before the restart is bound by its inventory number instead of being sent twice. Then
  the completed pass (due, `pass_started_utc` 0) from `sales_taken_up_to - 1800 s`, the deleted and open passes,
  and the details they queue. The lost queue is rebuilt: the overlap lists the recent completed receipts again,
  the open pass finds the open receipts that left, and no mark is sent until a pass of this session completes
  with an empty queue. The lost back-off, detail window and refused memory cost at most a few repeated calls.

### 9.6 Calls and limits per hour (about 100 receipts a night)

| calls | per hour (night) | per hour (day) |
|---|---|---|
| catalog pull, 3 pages every 10 min | 18 | 18 |
| completed pass (one page) | 30 | 4 |
| deleted and open passes | 12 | 12 |
| receipt details | about 40 at the peak | 0 |
| logins | a few | a few |

At most one call per second, so at most 5 per 5 s (limit 20). Details are capped at 900 per window of 3,600 s
(limit 1,000): a first start with seven nights of history (about 700 receipts) fits one window. Voids and open
receipts need no detail call.

## 10. Configuration (credentials file, platform 5.4)

Keys must be `A-Z 0-9 _` (platform 5.4), so `icash.key` of the brief is `ICASH_KEY`, and so on. Values are never
printed, logged or put in an event, a slice, a reply or a fixture.

| key | required | value |
|---|---|---|
| `ICASH_KEY` | yes | the API key: 1..128 bytes, 0x21..0x7E |
| `ICASH_SECRET` | yes | the secret: 1..128 bytes, used as the HMAC key as written |
| `ICASH_USER` | yes | `UserID` of the login: 1..10 digits, no leading 0, 1..4294967295 |
| `ICASH_WAREHOUSE` | yes | `WareHouseID`: same rule; signed as written |
| `ICASH_DOOR_REGISTERS` | yes | register ids of the door: comma list, 1..8 ids, no spaces, no repeats |
| `ICASH_BAR_REGISTERS` | yes | register ids of the bar: same rule, none also a door id |
| `ICASH_CASH_PAY_TYPES` | yes | `PayTypeID`s that are cash (the `value.PayTypeID` of get-pay-types, not the list index) |
| `ICASH_CARD_PAY_TYPES` | yes | `PayTypeID`s that are card, none also cash |
| `ICASH_TIP_ITEMS` | yes | inventory numbers of the tip items: 1..4 entries of 1..20 bytes, 0x21..0x7E except `,` |
| `ICASH_RECEIPTS_FROM` | no | `YYYY-MM-DD`: the first local day of receipts to read when `sales` has none; default 7 days back |

Missing or invalid required key, or an invalid `ICASH_RECEIPTS_FROM`: `build` refuses every call, no outside call is
made, the fold records `not_configured`, `build` is tried again every 15 minutes or on `sync_now` (no outside call
while it refuses), and the status reads as a failure with `CLUB_NET_NOT_CONFIGURED` ("not configured", ruling 28).
`icash_map_load(config, out)` is the part of this check that fills `icash_map_t`.

## 11. Status (`icash_status`)

False for NULL arguments. Otherwise `last_ok_utc` (the last call with outcome OK that was not a login),
`last_failure_utc`, `last_outcome` (the outcome of the last failure, platform departure 7), `waiting_changes` and
`failed_changes` from the last `icash.counts` (at most one tick old), `in_flight` = `op != 0`, reserved 0.

## 12. Selectors

| function | returns | bad input |
|---|---|---|
| `icash_status(slice, out)` | section 11 | NULL: false |
| `icash_running(sync, cal, now)` | 9.2 | NULL `sync`: false; NULL `cal`: the activity rule only |
| `icash_pick(sync, catalog, sales, cal, now, out)` | 9.2; fills `out` (`call = sync->call + 1`) | NULL `sync` or `out`: false; NULL `catalog` skips rows 2; NULL `sales` gives `from_utc` 0 |
| `icash_needs_fetch(sync, sales, receipt, status)` | 9.5; `status` is `SALES_STATUS_COMPLETE` for a completed row and `SALES_STATUS_OPEN` for a receipt that left the open list | NULL, receipt 0: false |
| `icash_queue_head(sync)` / `icash_queue_len(sync)` / `icash_skipped(sync)` | the head id (0 if empty), the length, the skipped count | NULL: 0 |

Wire helpers (`icashwire.h`): `icash_sign` (6.2), `icash_cents` (8), `icash_local_utc` (8.5), `icash_local_text`
(19 bytes written, 0 when `cap < 19` or `utc <= 0`), `icash_cut_text(text, cap)` (the length of the longest prefix
of at most `cap` bytes that ends on a character boundary), `icash_map_load` (10), `icash_type(id)`.

## 13. Costs, and the disk

- **Log.** The module stores nothing (ruling 26). What the adapter adds to the log are the domain facts its
  commands cause in `pos` and `sales`: one or two per new or changed item, one per receipt and status change, a
  `sales.taken_up_to` at most every 600 s; unchanged pulls add nothing.
- **Disk syncs** (`lib/rt/dlog` writes the facts of one input in one synced batch; each command `parse` issues is
  one input). A first pull of a page of 100 new items is about 200 inputs with facts (`item_set`, `item_named`,
  `group_set`): at 2 to 10 ms per sync that blocks the loop 0.4 to 2 s for that page. It is split across loop
  turns by page: one page per call, one call per tick, so a first pull of 216 items is three pauses of at most
  about 2 s, a second apart. In steady state an unchanged page issues 200 commands and no facts (no sync).
  A receipt detail is one input with one or two facts. If the measured sync time is worse,
  `ICASH_PAGE_ROWS` can go to 50 without changing anything else.

## 14. Tests the implementers write

**icashwire** (through `icashwire.h`; a fake `club_config_t`, a fake `club_commands_t` that records commands, a
catalog slice built with `catalog_module` through `hub`):

- layout: size and offsets of every struct of the header; `icash_types` passes `ev_table_check`; ids and classes as
  in section 3.
- signature: the invented vector of 6.2 against an independently computed tag; upper-case hex; NULL and nonce 0.
- nonce: equals `now_utc`; `last + 1` when `now` is not later; unchanged on a refused build; bumped by 3,600 after
  `Bad signature or nonce`.
- build: login substituted while not OPEN (fields and order, byte for byte), each op's body byte for byte with
  invented values, percent-encoding of a Cyrillic name and of `Sell,ReturnClient`, SORT_OFF, `from` text in summer
  and winter time, `from_utc` 0 with and without `ICASH_RECEIPTS_FROM`, ADD and UPDATE for each mask bit, every
  refusal of section 7 (each missing and each invalid config key, stale rev, not waiting, wrong kind, small
  scratch), and that no secret appears in the session.
- parse: every row of the table of section 8 including a 429 without a JSON body, `status` as `"1"`, keys in any
  order, `status` after `data`, a broken document after valid rows (nothing issued), login success and every login
  failure, session lost, access denied (also for a push: no `change_refused`), sort refused.
- ITEMS: groups split by name count (one id with a comma in its name, mismatch), 5 groups cut to 4, group put once
  per answer, name and inventory number cut on a character boundary with the flags, price `9.000000`, `"0.005"`
  and `-0.005` rounding, a deleted item, an invalid row skipped and still the `prev` for the next put, unsorted
  rows from the first and from a later page, last page by short page and by `TotalRecords`, `pull_complete` with
  `count` 0 when unsorted, ids as strings.
- COMPLETED, DELETED, OPEN: mark issued first, chunks of 16 (16, 17 and 33 rows), rows of a wrong status ignored,
  void night from create date, open with `OperationPayedSum`, OPEN `prev` chaining across pages, empty last page
  sends one END chunk, unsorted.
- RECEIPT: cash and card by mapping, an unknown pay type to other, register mapping and null register, tip from
  two tip lines and a deleted tip line, tip above payments cut, a refund, every status value, completion time
  `0000-00-00 00:00:00`, the skipped and the repeated local hour, an id mismatch, a quantity or price over the
  bound skipped.
- `icash_parse_fuzz` and `icash_build_fuzz` (`c_fuzz`): arbitrary bodies for every op and session state, arbitrary
  config values and wanted bytes; no crash, no overflow, `done_arg` always written, every command valid for
  `ev_get` of its row.

**icashsync** (section 9 of `plan/wave2.md`; `hub` with `catalog_module`, `sales_module`, `cal_module` and
`icashsync_module`; slices driven by real commands):

- layout of the slice; the wiring opens in `hub` (fan-out of `CLUB_TICK` 3).
- fold: every row of 9.3 and 9.4 (LIMITED with and without `retry_after_s`, and above the cap) (each answer, each outcome, each op), idempotence of every signal but
  `rejected`; a run through `hub` appends no fact of this module and its signals reach the root's signal callback
  (`hub_memlog_t.signals`); `hub_replay` of the domain facts of a scripted session leaves the sync slice zeroed.
- reactor: each row of 9.1; a stale `CLUB_NET_DONE` and one of another adapter give nothing; give-up after 60 s;
  counts only when changed; `sync_now` twice gives one signal; the first tick from a zeroed slice (9.5).
- pick: each row of 9.2 in priority order; one call per wall second, a clock moved back by 6 s; back-off 60 to
  900; LIMITED for details and for others; not configured waits 15 minutes and `sync_now` clears it; a pull before
  the first push and after an add of unknown outcome; no push during a pull; the detail budget (900th call
  accepted, 901st waits for the window); running by a calendar event (lead and tail edges, cancelled event, entry
  without core) and by activity.
- receipts: `icash_needs_fetch` for unknown, open, complete, refused-and-fetched; queue full sets overflow and no
  mark; mark only with an empty queue; complement of the open pass for ranges before, between, after END, and
  nothing when unsorted; three failed fetches remove the head.
- one end-to-end test with the real wire module and a scripted fake exchange: login, a catalog pull of two pages,
  an add pushed then bound by a pull after a timeout, a completed pass, two details, the mark on the next pass.

## 15. Implementation tasks

| task | paths | depends on |
|---|---|---|
| T20I-wire | `systems/club/icash/icashwire/**` | kit; `catalog` header (in tree; its tests need T200A for `pos_change_get`); `sales` header; `lib/fmt/jpull`, `hmac`, `pct`, `eutime`; `hub` for the build tests |
| T20I-sync | `systems/club/icash/icashsync/**` | T20I-wire merged (headers suffice to start); `catalog`, `sales`, `cal` implemented (T200A, money/sales, T206) for its tests; `hub` |

Each writes its `README.md` (the tables of this file that concern it), tests and real sources. The lead registers
`icashsync_module` and `icash_adapter` at the end of the registry (ruling 18).

## 16. Live checklist before go-live (the lead runs it by hand)

On a scratch product, in one sitting, with the production key, writing down every answer verbatim:

1. [ ] `add-sale-item` of a scratch product (inventory number `CLUB-TEST-1`, a test group, price 0.10, sales
   forbidden 1): status 1 and a `SaleItemID`? An `Access denied!` here means the key may read but not write.
2. [ ] The same `add-sale-item` again with the same inventory number: error text, or a second item, or an update?
   (If it creates a duplicate, the pull-before-retry rule of 9.4 is the only protection; record it in pos.)
3. [ ] `add-sale-item` with a group id that does not exist: refused or created?
4. [ ] `update-sale-item` by `EditSaleItemID`: rename (Cyrillic, 56 bytes), price 0.20, group change, `SaleItemForbidSales=1`,
   then `SaleItemForbidSales=0`: does `0` really clear the flag, or is it read as "empty, keep"?
5. [ ] Is `SaleItemSellPrice` with VAT on add and on update (compare `SaleItemSellPriceWithoutVat` in the list)?
6. [ ] How long until each change shows on the bar's device, and does the device need a restart or a sync?
   Does a long `SaleItemCashRegisterName` print cut, or is it refused?
7. [ ] `get-sale-items` with `sort=SaleItemID&order=ASC&count=100`: accepted, ascending over all pages?
8. [ ] A session left unused for an hour and for a night: when does `Session expired` come?
9. [ ] One receipt rung up and paid by card with a tip at the bar: its `OperationCompleteDate` against the clock
   (local time? within 120 s of payment?), its tip line's `SaleItemInventoryID`, its `PaymentPayTypeID`.
10. [ ] One order opened and deleted at the POS: does it appear as `DELETED` by `OperationCreateDateFrom`?
11. [ ] One of the receipts stuck in `POS_OPEN`: when it is closed, which `OperationCompleteDate` does it get (now,
    or the old print time)? Does it ever pass through `EDITED`?
12. [ ] Retire the scratch product (`SaleItemForbidSales=1`) and leave it: the POS cannot delete items.
13. [ ] Run `clubd` against the POS for one night with the scratch product's changes; compare the night's income
    with the back office's report (cash, card, tips, open receipts).

## 17. Departures and open questions

Departures (decided here):

1. Credentials keys are upper case (`ICASH_KEY`, ...), because platform 5.4 allows only `A-Z 0-9 _` (ruling 25).
2. `build` substitutes the login request for the wanted op when there is no session; the op is repeated on a
   later tick. This keeps the session entirely out of events.
3. `parse` gets no `config`, so `build` copies the non-secret mapping into the session for it.
4. `status` sees only the sync slice, so the reactor mirrors `pos_change_counts` into it with `icash.counts`.
5. An unsorted pull ends with `pos.pull_complete {count 0}` to switch gone detection off (pos 6.2 gives it that
   meaning), and `prev_pos_id` names the last row read, not the last row put.
6. `plan/wave2/platform.md` names `plan/wave2/adapters.md`; there is none: this file is the adapter contract.

Open questions 1 to 3 of the first round are answered by rulings 26 (bookkeeping as signals), 27
(`retry_after_s`) and 28 (`CLUB_NET_NOT_CONFIGURED`), and are applied above.

Open questions, each with a recommendation:

1. **Receipts in statuses `EDITED`, `FOR_DOWNLOAD`, `DOWNLOADED`** are skipped and counted. *Recommendation:* keep;
   the checklist (item 11) shows whether `EDITED` happens here.
2. **No `ICASH_RECEIPTS_FROM`** means seven days of history at first start. *Recommendation:* set it in the
   deployment's credentials file to the day the POS went live.

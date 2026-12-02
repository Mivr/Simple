# Wave 5 inventory: measured facts about the first application

*2026-12-02 · facts only, no design · base commit `aa74b42` (branch `task/D504-inventory`) · all numbers measured on the files of that commit*

Scope: `systems/club` (17 subsystems, 52 module directories) and `lib/` (6 tiers, 53 modules). Nothing was built, compiled or run; every number comes from reading the source files and the `BUCK` files with the scripts of appendix A.
Where a number could not be determined the cell says `unknown` and why. Systems for the border columns: Venue = calendar, people, reservations, staff, feedback; Money = money, bank, invoices, books, pos; Outside = icash, d1, viva; Front = access, notify, root; `base` (hub, kit) belongs to none (shown as Base).
Sections 1 to 12 follow the task list; section 13 records the spot checks; section 14 lists where the measurements differ from the statements in `plan/wave5.md` and `docs/architecture.md`; appendix A holds the scripts.

Conventions used by every table: a *module* is a directory `systems/club/<subsystem>/<module>`; a *code line* is a non-blank line of a `.c` or `.h` file after comments are removed; a file under `tests/` is a test file; a *type* is a row of an `ev_type_t` table; a *slice* is the memory of one fold.

## 0. Headline numbers

- Modules: 52 directories, 70386 code lines, 114181 test lines; kinds (a module can have two): event 24, tool 15, connector 4, wire 4, other 9 (including 3 test-only `joint` modules).
- Event types: 240 in 24 tables: 119 DURABLE, 121 EPHEMERAL, 0 SESSION; payloads 8 to 72 bytes, 108 of them 72 bytes; every size is pinned by an assert.
- State: 31 slices in 23 modules, 24523984 bytes pinned for 30 of them (`cal` is not pinned).
- Reads: 31 reactors declare 91 slice reads, 51 of them of another module's slice.
- Tools: 15 families, 99 actions (58 write, 41 read only) in 15 tool modules.
- Cross-border function calls (call sites, caller system -> defining system): Front->Venue 6, Money->Front 7, Money->Venue 12, Outside->Front 2, Outside->Money 22, Outside->Venue 9, Venue->Front 4, Venue->Money 7; total across a border 69, inside one system 941.
- Limits (`systems/club`): 56 functions with a body over 20 lines, 314 functions with more than 4 parameters, 1 file over 500 lines, out of 5820 functions in 685 files.
- Mutable file-scope data outside tests: 1 object in `systems/club`, 2 in `lib`.
- Tests: 510 `c_test` + 267 in `lib` = 777; `c_fuzz` 27 + 5 = 32.
- Libraries: 53 modules; those no `systems/` module reaches: see section 9.

## 1. Modules

Produced by `s01_modules.py` (appendix A). Code lines: non-blank lines of `.c`/`.h` files outside `tests/` after comments are removed; files: the same set; test lines: the same count over files under `tests/`. Targets: `c_test(` and `c_fuzz(` calls in the module `BUCK`. Kind: `event` = defines a `club_module_t`, `tool` = a `club_toolset_t`, `connector` = a `club_adapter_t` (non-extern definition in a non-test source), `wire` = module name ends in `wire` and defines none of the three; otherwise `other` with its role from the module README line 1.

| subsystem | module | system | kind | code lines | files | test lines | c_test | c_fuzz |
|---|---|---|---|---|---|---|---|---|
| access | keysync | Front | event+connector | 427 | 6 | 1151 | 6 | 0 |
| access | keywire | Front | wire | 524 | 4 | 1483 | 5 | 1 |
| access | tokencheck | Front | other: sign-in token check | 403 | 7 | 3037 | 10 | 1 |
| bank | banktool | Money | tool | 1937 | 15 | 1939 | 7 | 1 |
| bank | cardpay | Money | event | 736 | 10 | 1641 | 9 | 0 |
| bank | payreq | Money | event | 805 | 10 | 1535 | 10 | 0 |
| bank | wallet | Money | event | 935 | 12 | 1554 | 11 | 0 |
| base | hub | Base | other: runtime composition (hub) | 856 | 9 | 1779 | 8 | 0 |
| base | kit | Base | other: shared contracts and 5 root event types (kit) | 298 | 2 | 466 | 4 | 1 |
| books | bankbook | Money | event | 1449 | 15 | 1773 | 12 | 0 |
| books | booktool | Money | tool | 5601 | 42 | 2932 | 12 | 1 |
| books | closetool | Money | tool | 4413 | 41 | 2506 | 11 | 1 |
| books | fiscal | Money | event | 1104 | 11 | 1877 | 10 | 0 |
| books | monthcheck | Money | event | 1100 | 12 | 1548 | 8 | 0 |
| books | monthend | Money | event | 789 | 10 | 1233 | 9 | 0 |
| books | recon | Money | event | 1357 | 14 | 2096 | 11 | 0 |
| calendar | cal | Venue | event | 807 | 15 | 2622 | 16 | 1 |
| calendar | caltool | Venue | tool | 860 | 11 | 1885 | 9 | 1 |
| d1 | d1sync | Outside | event+connector | 833 | 9 | 2547 | 10 | 0 |
| d1 | d1wire | Outside | wire | 2183 | 17 | 3849 | 17 | 2 |
| d1 | joint | Outside | other: tests only (joint) | 0 | 0 | 1721 | 3 | 0 |
| feedback | reqtool | Venue | tool | 1654 | 16 | 2061 | 7 | 1 |
| feedback | requests | Venue | event | 957 | 11 | 2108 | 10 | 0 |
| icash | icashsync | Outside | event+connector | 1018 | 11 | 4040 | 14 | 0 |
| icash | icashwire | Outside | wire | 2380 | 18 | 4149 | 13 | 2 |
| icash | joint | Outside | other: tests only (joint) | 0 | 0 | 2809 | 7 | 0 |
| invoices | invoices | Money | event | 2274 | 18 | 3255 | 16 | 0 |
| invoices | invtool | Money | tool | 2682 | 27 | 1960 | 10 | 1 |
| money | forecast | Money | event | 320 | 7 | 1217 | 8 | 0 |
| money | ledger | Money | event | 1762 | 17 | 3562 | 17 | 0 |
| money | ledgertool | Money | tool | 2607 | 20 | 3126 | 12 | 1 |
| money | moneytool | Money | tool | 1159 | 11 | 1316 | 5 | 1 |
| money | sales | Money | event | 822 | 11 | 2755 | 13 | 0 |
| notify | alerts | Front | event | 801 | 11 | 1967 | 13 | 0 |
| notify | alerttool | Front | tool | 846 | 10 | 1502 | 8 | 1 |
| people | people | Venue | event | 555 | 10 | 1480 | 9 | 1 |
| people | peopletool | Venue | tool | 541 | 7 | 1179 | 7 | 1 |
| pos | catalog | Money | event | 2981 | 20 | 5001 | 18 | 0 |
| pos | postool | Money | tool | 1741 | 19 | 2429 | 11 | 1 |
| reservations | resv | Venue | event | 1788 | 15 | 2797 | 11 | 1 |
| reservations | resvtool | Venue | tool | 1444 | 12 | 1949 | 8 | 1 |
| root | app | Front | other: composition root | 2264 | 18 | 5649 | 22 | 0 |
| root | clubd | Front | other: server binary and loop | 773 | 7 | 856 | 4 | 0 |
| root | route | Front | other: HTTP rules of the MCP endpoint | 125 | 2 | 313 | 1 | 0 |
| root | synctool | Front | tool | 388 | 6 | 937 | 3 | 1 |
| staff | contracts | Venue | event | 2138 | 22 | 1998 | 11 | 0 |
| staff | labourtool | Venue | tool | 2767 | 28 | 1722 | 7 | 1 |
| staff | shifts | Venue | event | 1898 | 19 | 2319 | 12 | 0 |
| staff | shifttool | Venue | tool | 1985 | 17 | 2248 | 14 | 1 |
| viva | joint | Outside | other: tests only (joint) | 0 | 0 | 1605 | 4 | 0 |
| viva | vivasync | Outside | event+connector | 666 | 8 | 2516 | 8 | 0 |
| viva | vivawire | Outside | wire | 1633 | 15 | 2182 | 9 | 2 |
| **all** | **52 modules** | | | **70386** | **685** | **114181** | **510** | **27** |

Totals by kind (a module with two kinds is counted once, under the combined kind):

| kind | modules | code lines | share of code lines | files | test lines |
|---|---|---|---|---|---|
| event+connector | 4 | 2944 | 4.2% | 34 | 10254 |
| wire | 4 | 6720 | 9.5% | 54 | 11663 |
| other | 9 | 4719 | 6.7% | 45 | 18235 |
| tool | 15 | 30625 | 43.5% | 282 | 29691 |
| event | 20 | 25378 | 36.1% | 270 | 44338 |

Modules with an `event` kind: 24; `tool`: 15; `connector`: 4; `wire`: 4. Tool modules hold 30625 of 70386 code lines (43.5%).

| system | modules | code lines | test lines |
|---|---|---|---|
| Front | 9 | 6551 | 16895 |
| Money | 20 | 36574 | 45255 |
| Base | 2 | 1154 | 2245 |
| Venue | 12 | 17394 | 24368 |
| Outside | 9 | 8713 | 25418 |

## 2. Event types

Produced by `s02_events.py`, `s03_events_md.py` (appendix A). Every row of every `ev_type_t` table in non-test sources under `systems/club` (24 tables; the table of `base/kit` holds the 5 root types). `id` is resolved from the enum constants; bytes come from the `_Static_assert(sizeof(T) == N` that names the row's payload struct, shown in the last column (`file:line`). Where no equality assert exists the cell says `unknown`; no row is unknown. `flow`: `E` = some reactor lists the type in `emits`, `R` = some reactor lists it in `in`, `F` = some fold lists it in `in`, `-` = none of these. No row has class `EV_SESSION`. The `module` column is the directory whose source holds the table (the `icash_types` table sits in `icash/icashwire`, `viva_types` in `viva/vivawire`).

| module | constant | id | name string | class | payload struct | bytes | pinned by | flow |
|---|---|---|---|---|---|---|---|---|
| access/keysync | KEYSYNC_WANTED | 0x0A00 | access.keys_wanted | EPHEMERAL | keysync_wanted_t | 16 | access/keysync/keysync.h:88 | R |
| access/keysync | KEYSYNC_ASKED | 0x0A80 | access.fetch_asked | EPHEMERAL | keysync_asked_t | 8 | access/keysync/keysync.h:90 | EF |
| access/keysync | KEYSYNC_STARTED | 0x0A81 | access.fetch_started | EPHEMERAL | keysync_started_t | 16 | access/keysync/keysync.h:91 | EF |
| access/keysync | KEYSYNC_ENDED | 0x0A82 | access.fetch_ended | EPHEMERAL | keysync_ended_t | 24 | access/keysync/keysync.h:93 | EF |
| bank/cardpay | CARDPAY_PUT_SALE | 0x0C00 | cardpay.put_sale | EPHEMERAL | cardpay_sale_t | 48 | bank/cardpay/cardpay.h:88 | R |
| bank/cardpay | CARDPAY_PUT_TAKEN_UP_TO | 0x0C01 | cardpay.put_taken_up_to | EPHEMERAL | cardpay_taken_up_to_t | 8 | bank/cardpay/cardpay.h:99 | R |
| bank/cardpay | CARDPAY_SALE_SET | 0x0C40 | cardpay.sale_set | DURABLE | cardpay_sale_t | 48 | bank/cardpay/cardpay.h:88 | EF |
| bank/cardpay | CARDPAY_TAKEN_UP_TO | 0x0C41 | cardpay.taken_up_to | DURABLE | cardpay_taken_up_to_t | 8 | bank/cardpay/cardpay.h:99 | EF |
| bank/cardpay | CARDPAY_REJECTED | 0x0C42 | cardpay.rejected | DURABLE | cardpay_rejected_t | 24 | bank/cardpay/cardpay.h:100 | EF |
| bank/payreq | PAYREQ_REQUEST | 0x0C10 | payreq.request | EPHEMERAL | payreq_request_t | 72 | bank/payreq/payreq.h:97 | R |
| bank/payreq | PAYREQ_PUT_REASON | 0x0C11 | payreq.put_reason | EPHEMERAL | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | R |
| bank/payreq | PAYREQ_MARK_PAID | 0x0C12 | payreq.mark_paid | EPHEMERAL | payreq_paid_t | 40 | bank/payreq/payreq.h:105 | R |
| bank/payreq | PAYREQ_CANCEL | 0x0C13 | payreq.cancel | EPHEMERAL | payreq_cancel_t | 16 | bank/payreq/payreq.h:110 | R |
| bank/payreq | PAYREQ_ADDED | 0x0C50 | payreq.added | DURABLE | payreq_request_t | 72 | bank/payreq/payreq.h:97 | EF |
| bank/payreq | PAYREQ_REASON_SET | 0x0C51 | payreq.reason_set | DURABLE | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | EF |
| bank/payreq | PAYREQ_PAYMENT_MARKED | 0x0C52 | payreq.payment_marked | DURABLE | payreq_paid_t | 40 | bank/payreq/payreq.h:105 | EF |
| bank/payreq | PAYREQ_CANCEL_RECORDED | 0x0C53 | payreq.cancel_recorded | DURABLE | payreq_cancel_t | 16 | bank/payreq/payreq.h:110 | EF |
| bank/payreq | PAYREQ_REJECTED | 0x0C54 | payreq.rejected | DURABLE | payreq_rejected_t | 16 | bank/payreq/payreq.h:112 | EF |
| bank/wallet | WALLET_PUT_BALANCE | 0x0C08 | wallet.put_balance | EPHEMERAL | wallet_balance_t | 48 | bank/wallet/wallet.h:112 | R |
| bank/wallet | WALLET_PUT_BENEFICIARY | 0x0C09 | wallet.put_beneficiary | EPHEMERAL | wallet_beneficiary_t | 72 | bank/wallet/wallet.h:116 | R |
| bank/wallet | WALLET_PUT_BENEFICIARY_NAME | 0x0C0A | wallet.put_beneficiary_name | EPHEMERAL | wallet_name_t | 72 | bank/wallet/wallet.h:122 | R |
| bank/wallet | WALLET_PUT_TXN | 0x0C0B | wallet.put_txn | EPHEMERAL | wallet_txn_t | 72 | bank/wallet/wallet.h:124 | R |
| bank/wallet | WALLET_BALANCE_SET | 0x0C48 | wallet.balance_set | DURABLE | wallet_balance_t | 48 | bank/wallet/wallet.h:112 | EF |
| bank/wallet | WALLET_BENEFICIARY_SET | 0x0C49 | wallet.beneficiary_set | DURABLE | wallet_beneficiary_t | 72 | bank/wallet/wallet.h:116 | EF |
| bank/wallet | WALLET_BENEFICIARY_NAMED | 0x0C4A | wallet.beneficiary_named | DURABLE | wallet_name_t | 72 | bank/wallet/wallet.h:122 | EF |
| bank/wallet | WALLET_TXN_SET | 0x0C4B | wallet.txn_set | DURABLE | wallet_txn_t | 72 | bank/wallet/wallet.h:124 | EF |
| bank/wallet | WALLET_REJECTED | 0x0C4C | wallet.rejected | DURABLE | wallet_rejected_t | 24 | bank/wallet/wallet.h:129 | EF |
| base/kit | CLUB_TICK | 0x0F00 | club.tick | EPHEMERAL | club_tick_t | 16 | base/kit/kit.h:124 | R |
| base/kit | CLUB_SYNC_NOW | 0x0F01 | club.sync_now | EPHEMERAL | club_sync_now_t | 8 | base/kit/kit.h:125 | R |
| base/kit | CLUB_NET_DONE | 0x0F02 | club.net_done | EPHEMERAL | club_net_done_t | 72 | base/kit/kit.h:128 | R |
| base/kit | CLUB_CALLED | 0x0F40 | club.called | DURABLE | club_called_t | 16 | base/kit/kit.h:131 | - |
| base/kit | CLUB_NET_WANTED | 0x0F80 | club.net_wanted | EPHEMERAL | club_net_wanted_t | 72 | base/kit/kit.h:126 | E |
| books/bankbook | BANKBOOK_PUT_ACCOUNT | 0x1000 | bankbook.put_account | EPHEMERAL | bankbook_account_t | 72 | books/bankbook/bankbook.h:236 | R |
| books/bankbook | BANKBOOK_PUT_STATEMENT | 0x1001 | bankbook.put_statement | EPHEMERAL | bankbook_statement_t | 64 | books/bankbook/bankbook.h:246 | R |
| books/bankbook | BANKBOOK_PUT_LINE | 0x1002 | bankbook.put_line | EPHEMERAL | bankbook_line_t | 72 | books/bankbook/bankbook.h:259 | R |
| books/bankbook | BANKBOOK_PUT_TEXT | 0x1003 | bankbook.put_text | EPHEMERAL | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | R |
| books/bankbook | BANKBOOK_VOID | 0x1004 | bankbook.void | EPHEMERAL | bankbook_void_t | 24 | books/bankbook/bankbook.h:277 | R |
| books/bankbook | BANKBOOK_ACCOUNT_SET | 0x1040 | bankbook.account_set | DURABLE | bankbook_account_t | 72 | books/bankbook/bankbook.h:236 | EF |
| books/bankbook | BANKBOOK_STATEMENT_SET | 0x1041 | bankbook.statement_set | DURABLE | bankbook_statement_t | 64 | books/bankbook/bankbook.h:246 | EF |
| books/bankbook | BANKBOOK_LINE_SET | 0x1042 | bankbook.line_set | DURABLE | bankbook_line_t | 72 | books/bankbook/bankbook.h:259 | EF |
| books/bankbook | BANKBOOK_TEXT_SET | 0x1043 | bankbook.text_set | DURABLE | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | EF |
| books/bankbook | BANKBOOK_REJECTED | 0x1044 | bankbook.rejected | DURABLE | bankbook_rejected_t | 16 | books/bankbook/bankbook.h:284 | EF |
| books/bankbook | BANKBOOK_VOIDED | 0x1045 | bankbook.voided | DURABLE | bankbook_void_t | 24 | books/bankbook/bankbook.h:277 | EF |
| books/fiscal | FISCAL_PUT_DEVICE | 0x1020 | fiscal.put_device | EPHEMERAL | fiscal_device_t | 72 | books/fiscal/fiscal.h:198 | R |
| books/fiscal | FISCAL_PUT_REPORT | 0x1021 | fiscal.put_report | EPHEMERAL | fiscal_report_t | 72 | books/fiscal/fiscal.h:212 | R |
| books/fiscal | FISCAL_DEVICE_SET | 0x1060 | fiscal.device_set | DURABLE | fiscal_device_t | 72 | books/fiscal/fiscal.h:198 | EF |
| books/fiscal | FISCAL_REPORT_SET | 0x1061 | fiscal.report_set | DURABLE | fiscal_report_t | 72 | books/fiscal/fiscal.h:212 | EF |
| books/fiscal | FISCAL_REJECTED | 0x1062 | fiscal.rejected | DURABLE | fiscal_rejected_t | 16 | books/fiscal/fiscal.h:225 | EF |
| books/monthend | MONTHEND_MARK | 0x1030 | monthend.mark | EPHEMERAL | monthend_mark_t | 72 | books/monthend/monthend.h:163 | R |
| books/monthend | MONTHEND_CLOSE | 0x1031 | monthend.close | EPHEMERAL | monthend_close_t | 72 | books/monthend/monthend.h:173 | R |
| books/monthend | MONTHEND_REOPEN | 0x1032 | monthend.reopen | EPHEMERAL | monthend_reopen_t | 72 | books/monthend/monthend.h:177 | R |
| books/monthend | MONTHEND_PUT_CLASS | 0x1033 | monthend.put_class | EPHEMERAL | monthend_class_t | 24 | books/monthend/monthend.h:181 | R |
| books/monthend | MONTHEND_MARKED | 0x1070 | monthend.marked | DURABLE | monthend_mark_t | 72 | books/monthend/monthend.h:163 | EF |
| books/monthend | MONTHEND_CLOSED | 0x1071 | monthend.closed | DURABLE | monthend_close_t | 72 | books/monthend/monthend.h:173 | EF |
| books/monthend | MONTHEND_REOPENED | 0x1072 | monthend.reopened | DURABLE | monthend_reopen_t | 72 | books/monthend/monthend.h:177 | EF |
| books/monthend | MONTHEND_CLASS_SET | 0x1073 | monthend.class_set | DURABLE | monthend_class_t | 24 | books/monthend/monthend.h:181 | EF |
| books/monthend | MONTHEND_REJECTED | 0x1074 | monthend.rejected | DURABLE | monthend_rejected_t | 16 | books/monthend/monthend.h:186 | EF |
| books/recon | RECON_ADD_MEMBER | 0x1010 | recon.add_member | EPHEMERAL | recon_member_t | 72 | books/recon/recon.h:190 | R |
| books/recon | RECON_DISSOLVE | 0x1011 | recon.dissolve | EPHEMERAL | recon_dissolve_t | 24 | books/recon/recon.h:202 | R |
| books/recon | RECON_PUT_TEXT | 0x1012 | recon.put_text | EPHEMERAL | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | R |
| books/recon | RECON_MEMBER_ADDED | 0x1050 | recon.member_added | DURABLE | recon_member_t | 72 | books/recon/recon.h:190 | EF |
| books/recon | RECON_DISSOLVED | 0x1051 | recon.dissolved | DURABLE | recon_dissolve_t | 24 | books/recon/recon.h:202 | EF |
| books/recon | RECON_TEXT_SET | 0x1052 | recon.text_set | DURABLE | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | EF |
| books/recon | RECON_REJECTED | 0x1053 | recon.rejected | DURABLE | recon_rejected_t | 16 | books/booktool/src/booktool_submit.c:25 | EF |
| calendar/cal | CAL_PUT_EVENT | 0x0100 | cal.put_event | EPHEMERAL | cal_event_core_t | 40 | calendar/cal/cal.h:102 | R |
| calendar/cal | CAL_PUT_NAME | 0x0101 | cal.put_name | EPHEMERAL | cal_event_text_t | 72 | calendar/cal/cal.h:107 | R |
| calendar/cal | CAL_PUT_SLUG | 0x0102 | cal.put_slug | EPHEMERAL | cal_event_text_t | 72 | calendar/cal/cal.h:107 | R |
| calendar/cal | CAL_PUT_BRAND | 0x0103 | cal.put_brand | EPHEMERAL | cal_brand_t | 72 | calendar/cal/cal.h:109 | R |
| calendar/cal | CAL_DROP_EVENT | 0x0104 | cal.drop_event | EPHEMERAL | cal_event_id_t | 16 | calendar/cal/cal.h:112 | R |
| calendar/cal | CAL_EVENT_SET | 0x0110 | cal.event_set | DURABLE | cal_event_core_t | 40 | calendar/cal/cal.h:102 | EF |
| calendar/cal | CAL_EVENT_NAMED | 0x0111 | cal.event_named | DURABLE | cal_event_text_t | 72 | calendar/cal/cal.h:107 | EF |
| calendar/cal | CAL_EVENT_SLUGGED | 0x0112 | cal.event_slugged | DURABLE | cal_event_text_t | 72 | calendar/cal/cal.h:107 | EF |
| calendar/cal | CAL_BRAND_SET | 0x0113 | cal.brand_set | DURABLE | cal_brand_t | 72 | calendar/cal/cal.h:109 | EF |
| calendar/cal | CAL_EVENT_REMOVED | 0x0114 | cal.event_removed | DURABLE | cal_event_id_t | 16 | calendar/cal/cal.h:112 | EF |
| calendar/cal | CAL_REJECTED | 0x0115 | cal.rejected | DURABLE | cal_rejected_t | 24 | calendar/cal/cal.h:113 | EF |
| calendar/cal | CAL_PUT_EVENT_SERIES | 0x0105 | cal.put_event_series | EPHEMERAL | cal_event_series_t | 32 | calendar/cal/cal.h:121 | R |
| calendar/cal | CAL_PUT_SERIES | 0x0106 | cal.put_series | EPHEMERAL | cal_series_t | 72 | calendar/cal/cal.h:123 | R |
| calendar/cal | CAL_DROP_SERIES | 0x0107 | cal.drop_series | EPHEMERAL | cal_series_id_t | 16 | calendar/cal/cal.h:125 | R |
| calendar/cal | CAL_DROP_EVENT_GAP | 0x0108 | cal.drop_event_gap | EPHEMERAL | cal_gap_t | 40 | calendar/cal/cal.h:126 | R |
| calendar/cal | CAL_DROP_SERIES_GAP | 0x0109 | cal.drop_series_gap | EPHEMERAL | cal_gap_t | 40 | calendar/cal/cal.h:126 | R |
| calendar/cal | CAL_EVENT_SERIES_SET | 0x0116 | cal.event_series_set | DURABLE | cal_event_series_t | 32 | calendar/cal/cal.h:121 | EF |
| calendar/cal | CAL_SERIES_SET | 0x0117 | cal.series_set | DURABLE | cal_series_t | 72 | calendar/cal/cal.h:123 | EF |
| calendar/cal | CAL_SERIES_REMOVED | 0x0118 | cal.series_removed | DURABLE | cal_series_id_t | 16 | calendar/cal/cal.h:125 | EF |
| d1/d1sync | D1_STARTED | 0x0980 | d1.started | EPHEMERAL | d1_started_t | 72 | d1/d1sync/d1sync.h:117 | EF |
| d1/d1sync | D1_ENDED | 0x0981 | d1.ended | EPHEMERAL | club_net_done_t | 72 | base/kit/kit.h:128 | EF |
| d1/d1sync | D1_COUNTS | 0x0982 | d1.counts | EPHEMERAL | d1_counts_t | 8 | d1/d1sync/d1sync.h:115 | EF |
| d1/d1sync | D1_WAKE | 0x0983 | d1.wake | EPHEMERAL | d1_wake_t | 8 | d1/d1sync/d1sync.h:121 | EF |
| feedback/requests | REQUESTS_OPEN | 0x0300 | requests.open | EPHEMERAL | requests_open_t | 24 | feedback/requests/requests.h:134 | R |
| feedback/requests | REQUESTS_PUT_TEXT | 0x0301 | requests.put_text | EPHEMERAL | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | R |
| feedback/requests | REQUESTS_EDIT | 0x0302 | requests.edit | EPHEMERAL | requests_edit_t | 24 | feedback/requests/requests.h:141 | R |
| feedback/requests | REQUESTS_SET_STATUS | 0x0303 | requests.set_status | EPHEMERAL | requests_status_t | 72 | feedback/requests/requests.h:148 | R |
| feedback/requests | REQUESTS_COMMENT | 0x0304 | requests.comment | EPHEMERAL | requests_comment_t | 24 | feedback/requests/requests.h:156 | R |
| feedback/requests | REQUESTS_OPENED | 0x0340 | requests.opened | DURABLE | requests_open_t | 24 | feedback/requests/requests.h:134 | EF |
| feedback/requests | REQUESTS_TITLE_PART | 0x0341 | requests.title_part | DURABLE | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | EF |
| feedback/requests | REQUESTS_BODY_PART | 0x0342 | requests.body_part | DURABLE | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | EF |
| feedback/requests | REQUESTS_EDITED | 0x0343 | requests.edited | DURABLE | requests_edit_t | 24 | feedback/requests/requests.h:141 | EF |
| feedback/requests | REQUESTS_STATUS_SET | 0x0344 | requests.status_set | DURABLE | requests_status_t | 72 | feedback/requests/requests.h:148 | EF |
| feedback/requests | REQUESTS_COMMENTED | 0x0345 | requests.commented | DURABLE | requests_comment_t | 24 | feedback/requests/requests.h:156 | EF |
| feedback/requests | REQUESTS_COMMENT_PART | 0x0346 | requests.comment_part | DURABLE | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | EF |
| feedback/requests | REQUESTS_REJECTED | 0x0347 | requests.rejected | DURABLE | requests_rejected_t | 8 | feedback/requests/requests.h:162 | EF |
| icash/icashwire | ICASH_LISTED | 0x0800 | icash.listed | EPHEMERAL | icash_listed_t | 72 | icash/icashwire/icashwire.h:202 | R |
| icash/icashwire | ICASH_STARTED | 0x0880 | icash.started | EPHEMERAL | icash_started_t | 64 | icash/icashwire/icashwire.h:204 | EF |
| icash/icashwire | ICASH_ENDED | 0x0881 | icash.ended | EPHEMERAL | icash_ended_t | 72 | icash/icashwire/icashwire.h:206 | EF |
| icash/icashwire | ICASH_QUEUED | 0x0882 | icash.queued | EPHEMERAL | icash_queued_t | 72 | icash/icashwire/icashwire.h:213 | EF |
| icash/icashwire | ICASH_COUNTS | 0x0883 | icash.counts | EPHEMERAL | icash_counts_t | 8 | icash/icashwire/icashwire.h:215 | EF |
| icash/icashwire | ICASH_SYNC_REQUESTED | 0x0884 | icash.sync_requested | EPHEMERAL | icash_sync_requested_t | 8 | icash/icashwire/icashwire.h:216 | EF |
| icash/icashwire | ICASH_REJECTED | 0x0885 | icash.rejected | EPHEMERAL | icash_rejected_t | 8 | icash/icashwire/icashwire.h:217 | EF |
| invoices/invoices | INVOICES_ADD_FILE | 0x0E00 | invoices.add_file | EPHEMERAL | invoices_file_t | 72 | invoices/invoices/invoices.h:263 | R |
| invoices/invoices | INVOICES_PUT_READING | 0x0E01 | invoices.put_reading | EPHEMERAL | invoices_reading_t | 72 | invoices/invoices/invoices.h:272 | R |
| invoices/invoices | INVOICES_CORRECT | 0x0E02 | invoices.correct | EPHEMERAL | invoices_reading_t | 72 | invoices/invoices/invoices.h:272 | R |
| invoices/invoices | INVOICES_PUT_TEXT | 0x0E03 | invoices.put_text | EPHEMERAL | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | R |
| invoices/invoices | INVOICES_MARK | 0x0E04 | invoices.mark | EPHEMERAL | invoices_mark_t | 24 | invoices/invoices/invoices.h:294 | R |
| invoices/invoices | INVOICES_SET_PAYMENT | 0x0E05 | invoices.set_payment | EPHEMERAL | invoices_payment_t | 24 | invoices/invoices/invoices.h:300 | R |
| invoices/invoices | INVOICES_FILE_ADDED | 0x0E40 | invoices.file_added | DURABLE | invoices_file_t | 72 | invoices/invoices/invoices.h:263 | EF |
| invoices/invoices | INVOICES_READING_SET | 0x0E41 | invoices.reading_set | DURABLE | invoices_reading_t | 72 | invoices/invoices/invoices.h:272 | EF |
| invoices/invoices | INVOICES_CORRECTED | 0x0E42 | invoices.corrected | DURABLE | invoices_reading_t | 72 | invoices/invoices/invoices.h:272 | EF |
| invoices/invoices | INVOICES_TEXT_SET | 0x0E43 | invoices.text_set | DURABLE | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | EF |
| invoices/invoices | INVOICES_MARKED | 0x0E44 | invoices.marked | DURABLE | invoices_mark_t | 24 | invoices/invoices/invoices.h:294 | EF |
| invoices/invoices | INVOICES_PAYMENT_SET | 0x0E45 | invoices.payment_set | DURABLE | invoices_payment_t | 24 | invoices/invoices/invoices.h:300 | EF |
| invoices/invoices | INVOICES_REJECTED | 0x0E46 | invoices.rejected | DURABLE | invoices_rejected_t | 16 | books/booktool/src/booktool_submit.c:26 | EF |
| money/forecast | FORECAST_PUT | 0x0510 | forecast.put | EPHEMERAL | forecast_t | 56 | money/forecast/forecast.h:67 | R |
| money/forecast | FORECAST_DROP | 0x0511 | forecast.drop | EPHEMERAL | forecast_night_id_t | 8 | money/forecast/forecast.h:76 | R |
| money/forecast | FORECAST_SET | 0x0550 | forecast.set | DURABLE | forecast_t | 56 | money/forecast/forecast.h:67 | EF |
| money/forecast | FORECAST_CLEARED | 0x0551 | forecast.cleared | DURABLE | forecast_night_id_t | 8 | money/forecast/forecast.h:76 | EF |
| money/forecast | FORECAST_REJECTED | 0x0552 | forecast.rejected | DURABLE | forecast_rejected_t | 8 | money/forecast/forecast.h:77 | EF |
| money/ledger | LEDGER_ADD_ENTRY | 0x0520 | ledger.add_entry | EPHEMERAL | ledger_entry_t | 72 | money/ledger/ledger.h:174 | R |
| money/ledger | LEDGER_PUT_TEXT | 0x0521 | ledger.put_text | EPHEMERAL | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | R |
| money/ledger | LEDGER_VOID_ENTRY | 0x0522 | ledger.void_entry | EPHEMERAL | ledger_void_t | 72 | money/ledger/ledger.h:189 | R |
| money/ledger | LEDGER_RECORD_COUNT | 0x0523 | ledger.record_count | EPHEMERAL | ledger_count_t | 72 | money/ledger/ledger.h:196 | R |
| money/ledger | LEDGER_PUT_IMPORTED_ENTRY | 0x0524 | ledger.put_imported_entry | EPHEMERAL | ledger_entry_t | 72 | money/ledger/ledger.h:174 | R |
| money/ledger | LEDGER_PUT_IMPORTED_COUNT | 0x0525 | ledger.put_imported_count | EPHEMERAL | ledger_count_t | 72 | money/ledger/ledger.h:196 | R |
| money/ledger | LEDGER_ENTRY_ADDED | 0x0560 | ledger.entry_added | DURABLE | ledger_entry_t | 72 | money/ledger/ledger.h:174 | EF |
| money/ledger | LEDGER_TEXT_SET | 0x0561 | ledger.text_set | DURABLE | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | EF |
| money/ledger | LEDGER_ENTRY_VOIDED | 0x0562 | ledger.entry_voided | DURABLE | ledger_void_t | 72 | money/ledger/ledger.h:189 | EF |
| money/ledger | LEDGER_COUNT_RECORDED | 0x0563 | ledger.count_recorded | DURABLE | ledger_count_t | 72 | money/ledger/ledger.h:196 | EF |
| money/ledger | LEDGER_REJECTED | 0x0564 | ledger.rejected | DURABLE | ledger_rejected_t | 16 | money/ledger/ledger.h:210 | EF |
| money/sales | SALES_PUT_RECEIPT | 0x0500 | sales.put_receipt | EPHEMERAL | sales_receipt_t | 40 | money/sales/sales.h:87 | R |
| money/sales | SALES_PUT_NIGHT_TOTALS | 0x0501 | sales.put_night_totals | EPHEMERAL | sales_night_totals_t | 24 | money/sales/sales.h:98 | R |
| money/sales | SALES_PUT_TAKEN_UP_TO | 0x0502 | sales.put_taken_up_to | EPHEMERAL | sales_taken_up_to_t | 8 | money/sales/sales.h:101 | R |
| money/sales | SALES_RECEIPT_SET | 0x0540 | sales.receipt_set | DURABLE | sales_receipt_t | 40 | money/sales/sales.h:87 | EF |
| money/sales | SALES_NIGHT_TOTALS_SET | 0x0541 | sales.night_totals_set | DURABLE | sales_night_totals_t | 24 | money/sales/sales.h:98 | EF |
| money/sales | SALES_NIGHT_TOTALS_DROPPED | 0x0542 | sales.night_totals_dropped | DURABLE | sales_night_totals_t | 24 | money/sales/sales.h:98 | EF |
| money/sales | SALES_TAKEN_UP_TO | 0x0543 | sales.taken_up_to | DURABLE | sales_taken_up_to_t | 8 | money/sales/sales.h:101 | EF |
| money/sales | SALES_REJECTED | 0x0544 | sales.rejected | DURABLE | sales_rejected_t | 16 | money/sales/sales.h:102 | EF |
| notify/alerts | NOTIFY_MARK_DONE | 0x0B00 | notify.mark_done | EPHEMERAL | notify_done_t | 24 | notify/alerts/alerts.h:139 | R |
| notify/alerts | NOTIFY_PUT_NOTE | 0x0B01 | notify.put_note | EPHEMERAL | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | R |
| notify/alerts | NOTIFY_OPENED | 0x0B40 | notify.opened | DURABLE | notify_opened_t | 72 | notify/alerts/alerts.h:131 | EF |
| notify/alerts | NOTIFY_DONE | 0x0B41 | notify.done | DURABLE | notify_done_t | 24 | notify/alerts/alerts.h:139 | EF |
| notify/alerts | NOTIFY_NOTE_SET | 0x0B42 | notify.note_set | DURABLE | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | EF |
| notify/alerts | NOTIFY_REJECTED | 0x0B43 | notify.rejected | DURABLE | notify_rejected_t | 8 | notify/alerts/alerts.h:145 | EF |
| notify/alerts | NOTIFY_RAISE | 0x0B80 | notify.raise | EPHEMERAL | notify_raise_t | 72 | notify/alerts/alerts.h:122 | ER |
| people/people | PEOPLE_ADD | 0x0200 | people.add | EPHEMERAL | people_add_t | 72 | people/people/people.h:84 | R |
| people/people | PEOPLE_RENAME | 0x0201 | people.rename | EPHEMERAL | people_text_t | 72 | people/people/people.h:86 | R |
| people/people | PEOPLE_SET_EMAIL | 0x0202 | people.set_email | EPHEMERAL | people_text_t | 72 | people/people/people.h:86 | R |
| people/people | PEOPLE_REMOVE | 0x0203 | people.remove | EPHEMERAL | people_ref_t | 8 | people/people/people.h:89 | R |
| people/people | PEOPLE_ADDED | 0x0240 | people.added | DURABLE | people_text_t | 72 | people/people/people.h:86 | EF |
| people/people | PEOPLE_NAMED | 0x0241 | people.named | DURABLE | people_text_t | 72 | people/people/people.h:86 | EF |
| people/people | PEOPLE_EMAIL_SET | 0x0242 | people.email_set | DURABLE | people_text_t | 72 | people/people/people.h:86 | EF |
| people/people | PEOPLE_REMOVED | 0x0243 | people.removed | DURABLE | people_ref_t | 8 | people/people/people.h:89 | EF |
| people/people | PEOPLE_REJECTED | 0x0244 | people.rejected | DURABLE | people_rejected_t | 12 | people/people/people.h:90 | EF |
| pos/catalog | POS_PUT_ITEM | 0x0700 | pos.put_item | EPHEMERAL | pos_put_item_t | 64 | pos/catalog/catalog.h:238 | R |
| pos/catalog | POS_PUT_ITEM_NAME | 0x0701 | pos.put_item_name | EPHEMERAL | pos_put_name_t | 64 | pos/catalog/catalog.h:248 | R |
| pos/catalog | POS_PUT_GROUP | 0x0702 | pos.put_group | EPHEMERAL | pos_group_t | 64 | pos/catalog/catalog.h:252 | R |
| pos/catalog | POS_PULL_COMPLETE | 0x0703 | pos.pull_complete | EPHEMERAL | pos_pull_complete_t | 8 | pos/catalog/catalog.h:254 | R |
| pos/catalog | POS_CHANGE_DONE | 0x0704 | pos.change_done | EPHEMERAL | pos_change_done_t | 16 | pos/catalog/catalog.h:257 | R |
| pos/catalog | POS_CHANGE_REFUSED | 0x0705 | pos.change_refused | EPHEMERAL | pos_failure_t | 72 | pos/catalog/catalog.h:258 | R |
| pos/catalog | POS_REQUEST_ADD | 0x0706 | pos.request_add | EPHEMERAL | pos_request_add_t | 72 | pos/catalog/catalog.h:260 | R |
| pos/catalog | POS_REQUEST_CHANGE | 0x0707 | pos.request_change | EPHEMERAL | pos_request_change_t | 72 | pos/catalog/catalog.h:262 | R |
| pos/catalog | POS_ITEM_SET | 0x0740 | pos.item_set | DURABLE | pos_item_set_t | 64 | pos/catalog/catalog.h:243 | EF |
| pos/catalog | POS_ITEM_NAMED | 0x0741 | pos.item_named | DURABLE | pos_item_named_t | 64 | pos/catalog/catalog.h:250 | EF |
| pos/catalog | POS_ITEM_GONE | 0x0742 | pos.item_gone | DURABLE | pos_key_t | 8 | pos/catalog/catalog.h:255 | EF |
| pos/catalog | POS_ITEM_DROPPED | 0x0743 | pos.item_dropped | DURABLE | pos_key_t | 8 | pos/catalog/catalog.h:255 | EF |
| pos/catalog | POS_GROUP_SET | 0x0744 | pos.group_set | DURABLE | pos_group_t | 64 | pos/catalog/catalog.h:252 | EF |
| pos/catalog | POS_GROUP_DROPPED | 0x0745 | pos.group_dropped | DURABLE | pos_group_id_t | 8 | pos/catalog/catalog.h:256 | EF |
| pos/catalog | POS_CHANGE_SET | 0x0746 | pos.change_set | DURABLE | pos_change_set_t | 32 | pos/catalog/catalog.h:265 | EF |
| pos/catalog | POS_CHANGE_NAMED | 0x0747 | pos.change_named | DURABLE | pos_change_named_t | 64 | pos/catalog/catalog.h:267 | EF |
| pos/catalog | POS_CHANGE_APPLIED | 0x0748 | pos.change_applied | DURABLE | pos_change_applied_t | 24 | pos/catalog/catalog.h:269 | EF |
| pos/catalog | POS_CHANGE_FAILED | 0x0749 | pos.change_failed | DURABLE | pos_failure_t | 72 | pos/catalog/catalog.h:258 | EF |
| pos/catalog | POS_REJECTED | 0x074A | pos.rejected | DURABLE | pos_rejected_t | 24 | pos/catalog/catalog.h:271 | EF |
| pos/catalog | POS_PUT_CATEGORY | 0x0708 | pos.put_category | EPHEMERAL | pos_put_category_t | 72 | pos/catalog/catalog.h:389 | R |
| pos/catalog | POS_PUT_CATEGORY_NAME | 0x0709 | pos.put_category_name | EPHEMERAL | pos_group_t | 64 | pos/catalog/catalog.h:252 | R |
| pos/catalog | POS_CATEGORIES_COMPLETE | 0x070A | pos.categories_complete | EPHEMERAL | pos_categories_complete_t | 8 | pos/catalog/catalog.h:392 | R |
| pos/catalog | POS_CATEGORY_DONE | 0x070B | pos.category_done | EPHEMERAL | pos_category_done_t | 16 | pos/catalog/catalog.h:393 | R |
| pos/catalog | POS_CATEGORY_REFUSED | 0x070C | pos.category_refused | EPHEMERAL | pos_failure_t | 72 | pos/catalog/catalog.h:258 | R |
| pos/catalog | POS_REQUEST_CATEGORY_ADD | 0x070D | pos.request_category_add | EPHEMERAL | pos_request_category_add_t | 60 | pos/catalog/catalog.h:395 | R |
| pos/catalog | POS_REQUEST_CATEGORY_CHANGE | 0x070E | pos.request_category_change | EPHEMERAL | pos_request_category_change_t | 64 | pos/catalog/catalog.h:397 | R |
| pos/catalog | POS_REQUEST_CATEGORY_DISCARD | 0x070F | pos.request_category_discard | EPHEMERAL | pos_group_id_t | 8 | pos/catalog/catalog.h:256 | R |
| pos/catalog | POS_CATEGORY_SET | 0x074B | pos.category_set | DURABLE | pos_category_set_t | 68 | pos/catalog/catalog.h:402 | EF |
| pos/catalog | POS_CATEGORY_GONE | 0x074C | pos.category_gone | DURABLE | pos_group_id_t | 8 | pos/catalog/catalog.h:256 | EF |
| pos/catalog | POS_CATEGORY_CHANGE_SET | 0x074D | pos.category_change_set | DURABLE | pos_category_change_set_t | 72 | pos/catalog/catalog.h:405 | EF |
| pos/catalog | POS_CATEGORY_APPLIED | 0x074E | pos.category_applied | DURABLE | pos_category_applied_t | 24 | pos/catalog/catalog.h:408 | EF |
| pos/catalog | POS_CATEGORY_FAILED | 0x074F | pos.category_failed | DURABLE | pos_failure_t | 72 | pos/catalog/catalog.h:258 | EF |
| pos/catalog | POS_CATEGORY_DROPPED | 0x0750 | pos.category_dropped | DURABLE | pos_group_id_t | 8 | pos/catalog/catalog.h:256 | EF |
| reservations/resv | RESV_PUT | 0x0400 | resv.put | EPHEMERAL | resv_core_t | 72 | reservations/resv/resv.h:173 | R |
| reservations/resv | RESV_PUT_CANCELLED | 0x0401 | resv.put_cancelled | EPHEMERAL | resv_cancelled_t | 24 | reservations/resv/resv.h:184 | R |
| reservations/resv | RESV_PUT_TEXT | 0x0402 | resv.put_text | EPHEMERAL | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | R |
| reservations/resv | RESV_DROP | 0x0403 | resv.drop | EPHEMERAL | resv_id_t | 16 | reservations/resv/resv.h:186 | R |
| reservations/resv | RESV_REQUEST | 0x0404 | resv.request | EPHEMERAL | resv_request_t | 72 | reservations/resv/resv.h:190 | R |
| reservations/resv | RESV_REQUEST_TEXT | 0x0405 | resv.request_text | EPHEMERAL | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | R |
| reservations/resv | RESV_APPLY | 0x0406 | resv.apply | EPHEMERAL | resv_outcome_t | 72 | reservations/resv/resv.h:202 | R |
| reservations/resv | RESV_FAIL | 0x0407 | resv.fail | EPHEMERAL | resv_outcome_t | 72 | reservations/resv/resv.h:202 | R |
| reservations/resv | RESV_SET | 0x0440 | resv.set | DURABLE | resv_core_t | 72 | reservations/resv/resv.h:173 | EF |
| reservations/resv | RESV_CANCELLED_AT | 0x0441 | resv.cancelled_at | DURABLE | resv_cancelled_t | 24 | reservations/resv/resv.h:184 | EF |
| reservations/resv | RESV_TEXT_SET | 0x0442 | resv.text_set | DURABLE | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | EF |
| reservations/resv | RESV_REMOVED | 0x0443 | resv.removed | DURABLE | resv_id_t | 16 | reservations/resv/resv.h:186 | EF |
| reservations/resv | RESV_CHANGED_OUTSIDE | 0x0444 | resv.changed_outside | DURABLE | resv_outside_t | 32 | reservations/resv/resv.h:187 | EF |
| reservations/resv | RESV_REQUESTED | 0x0445 | resv.requested | DURABLE | resv_request_t | 72 | reservations/resv/resv.h:190 | EF |
| reservations/resv | RESV_REQUEST_TEXT_SET | 0x0446 | resv.request_text_set | DURABLE | textparts_part_t | 72 | lib/ds/textparts/textparts.h:21 | EF |
| reservations/resv | RESV_APPLIED | 0x0447 | resv.applied | DURABLE | resv_outcome_t | 72 | reservations/resv/resv.h:202 | EF |
| reservations/resv | RESV_FAILED | 0x0448 | resv.failed | DURABLE | resv_outcome_t | 72 | reservations/resv/resv.h:202 | EF |
| reservations/resv | RESV_CHANGE_FORGOTTEN | 0x0449 | resv.change_forgotten | DURABLE | resv_change_id_t | 8 | reservations/resv/resv.h:207 | EF |
| reservations/resv | RESV_REJECTED | 0x044A | resv.rejected | DURABLE | resv_rejected_t | 24 | reservations/resv/resv.h:208 | EF |
| staff/contracts | CONTRACTS_PUT | 0x0610 | contracts.put | EPHEMERAL | contracts_contract_t | 72 | staff/contracts/contracts.h:236 | R |
| staff/contracts | CONTRACTS_PUT_ROLE | 0x0611 | contracts.put_role | EPHEMERAL | contracts_role_t | 8 | staff/contracts/contracts.h:250 | R |
| staff/contracts | CONTRACTS_APPROVE | 0x0612 | contracts.approve | EPHEMERAL | contracts_approval_t | 40 | staff/contracts/contracts.h:252 | R |
| staff/contracts | CONTRACTS_PUT_PLANNED | 0x0613 | contracts.put_planned | EPHEMERAL | contracts_planned_t | 72 | staff/contracts/contracts.h:268 | R |
| staff/contracts | CONTRACTS_CONTRACT_SET | 0x0650 | contracts.contract_set | DURABLE | contracts_contract_t | 72 | staff/contracts/contracts.h:236 | EF |
| staff/contracts | CONTRACTS_ROLE_SET | 0x0651 | contracts.role_set | DURABLE | contracts_role_t | 8 | staff/contracts/contracts.h:250 | EF |
| staff/contracts | CONTRACTS_APPROVED | 0x0652 | contracts.approved | DURABLE | contracts_approval_t | 40 | staff/contracts/contracts.h:252 | EF |
| staff/contracts | CONTRACTS_REJECTED | 0x0653 | contracts.rejected | DURABLE | contracts_rejected_t | 16 | staff/contracts/contracts.h:273 | EF |
| staff/contracts | CONTRACTS_PLANNED_SET | 0x0654 | contracts.planned_set | DURABLE | contracts_planned_t | 72 | staff/contracts/contracts.h:268 | EF |
| staff/shifts | SHIFTS_PUT_POSITION | 0x0600 | shifts.put_position | EPHEMERAL | shifts_position_t | 32 | staff/shifts/shifts.h:177 | R |
| staff/shifts | SHIFTS_STAGE_DEFAULTS | 0x0601 | shifts.stage_defaults | EPHEMERAL | shifts_stage_t | 72 | staff/shifts/shifts.h:183 | R |
| staff/shifts | SHIFTS_COMMIT_DEFAULTS | 0x0602 | shifts.commit_defaults | EPHEMERAL | shifts_commit_t | 32 | staff/shifts/shifts.h:187 | R |
| staff/shifts | SHIFTS_ASSIGN | 0x0603 | shifts.assign | EPHEMERAL | shifts_put_t | 32 | staff/shifts/shifts.h:190 | R |
| staff/shifts | SHIFTS_UNASSIGN | 0x0604 | shifts.unassign | EPHEMERAL | shifts_key_t | 20 | staff/shifts/shifts.h:196 | R |
| staff/shifts | SHIFTS_ADD | 0x0605 | shifts.add | EPHEMERAL | shifts_put_t | 32 | staff/shifts/shifts.h:190 | R |
| staff/shifts | SHIFTS_REMOVE | 0x0606 | shifts.remove | EPHEMERAL | shifts_key_t | 20 | staff/shifts/shifts.h:196 | R |
| staff/shifts | SHIFTS_PUT_NOTE | 0x0607 | shifts.put_note | EPHEMERAL | shifts_note_t | 72 | staff/shifts/shifts.h:204 | R |
| staff/shifts | SHIFTS_POSITION_SET | 0x0640 | shifts.position_set | DURABLE | shifts_position_t | 32 | staff/shifts/shifts.h:177 | EF |
| staff/shifts | SHIFTS_DEFAULTS_STAGED | 0x0641 | shifts.defaults_staged | DURABLE | shifts_stage_t | 72 | staff/shifts/shifts.h:183 | EF |
| staff/shifts | SHIFTS_DEFAULTS_SET | 0x0642 | shifts.defaults_set | DURABLE | shifts_commit_t | 32 | staff/shifts/shifts.h:187 | EF |
| staff/shifts | SHIFTS_ROW_SET | 0x0643 | shifts.row_set | DURABLE | shifts_row_set_t | 32 | staff/shifts/shifts.h:202 | EF |
| staff/shifts | SHIFTS_ROW_DROPPED | 0x0644 | shifts.row_dropped | DURABLE | shifts_key_t | 20 | staff/shifts/shifts.h:196 | EF |
| staff/shifts | SHIFTS_NOTE_SET | 0x0645 | shifts.note_set | DURABLE | shifts_note_t | 72 | staff/shifts/shifts.h:204 | EF |
| staff/shifts | SHIFTS_EVENT_FROZEN | 0x0646 | shifts.event_frozen | DURABLE | shifts_frozen_t | 48 | staff/shifts/shifts.h:206 | EF |
| staff/shifts | SHIFTS_REJECTED | 0x0647 | shifts.rejected | DURABLE | shifts_rejected_t | 28 | staff/shifts/shifts.h:209 | EF |
| viva/vivawire | VIVA_STARTED | 0x0D80 | viva.started | EPHEMERAL | viva_started_t | 64 | viva/vivawire/vivawire.h:134 | EF |
| viva/vivawire | VIVA_ENDED | 0x0D81 | viva.ended | EPHEMERAL | viva_ended_t | 72 | viva/vivawire/vivawire.h:136 | EF |
| viva/vivawire | VIVA_SYNC_REQUESTED | 0x0D82 | viva.sync_requested | EPHEMERAL | viva_sync_requested_t | 8 | viva/vivawire/vivawire.h:143 | EF |

Totals per module and overall (`s03_events_md.py`):

| module | types | DURABLE | EPHEMERAL | SESSION | sum of payload bytes | largest payload |
|---|---|---|---|---|---|---|
| access/keysync | 4 | 0 | 4 | 0 | 64 | 24 |
| bank/cardpay | 5 | 3 | 2 | 0 | 136 | 48 |
| bank/payreq | 9 | 5 | 4 | 0 | 416 | 72 |
| bank/wallet | 9 | 5 | 4 | 0 | 552 | 72 |
| base/kit | 5 | 1 | 4 | 0 | 184 | 72 |
| books/bankbook | 11 | 6 | 5 | 0 | 624 | 72 |
| books/fiscal | 5 | 3 | 2 | 0 | 304 | 72 |
| books/monthend | 9 | 5 | 4 | 0 | 496 | 72 |
| books/recon | 7 | 4 | 3 | 0 | 352 | 72 |
| calendar/cal | 19 | 9 | 10 | 0 | 888 | 72 |
| d1/d1sync | 4 | 0 | 4 | 0 | 160 | 72 |
| feedback/requests | 13 | 8 | 5 | 0 | 584 | 72 |
| icash/icashwire | 7 | 0 | 7 | 0 | 304 | 72 |
| invoices/invoices | 13 | 7 | 6 | 0 | 688 | 72 |
| money/forecast | 5 | 3 | 2 | 0 | 136 | 56 |
| money/ledger | 11 | 5 | 6 | 0 | 736 | 72 |
| money/sales | 8 | 5 | 3 | 0 | 184 | 40 |
| notify/alerts | 7 | 4 | 3 | 0 | 344 | 72 |
| people/people | 9 | 5 | 4 | 0 | 460 | 72 |
| pos/catalog | 33 | 17 | 16 | 0 | 1480 | 72 |
| reservations/resv | 19 | 11 | 8 | 0 | 1008 | 72 |
| staff/contracts | 9 | 5 | 4 | 0 | 400 | 72 |
| staff/shifts | 16 | 8 | 8 | 0 | 648 | 72 |
| viva/vivawire | 3 | 0 | 3 | 0 | 144 | 72 |
| **all** | **240** | **119** | **121** | **0** | **11292** | **72** |

Overall: 240 event types: 119 DURABLE, 121 EPHEMERAL, 0 SESSION. Mean payload 47.05 bytes; 108 types use all 72 bytes of `EV_PAYLOAD_BYTES`.

Histogram of payload sizes (bytes = pinned `sizeof`):

| payload bytes | event types | DURABLE | EPHEMERAL |
|---|---|---|---|
| 8 | 30 | 14 | 16 |
| 12 | 1 | 1 | 0 |
| 16 | 23 | 14 | 9 |
| 20 | 3 | 1 | 2 |
| 24 | 31 | 19 | 12 |
| 28 | 1 | 1 | 0 |
| 32 | 11 | 6 | 5 |
| 40 | 10 | 4 | 6 |
| 48 | 5 | 3 | 2 |
| 56 | 2 | 1 | 1 |
| 60 | 1 | 0 | 1 |
| 64 | 13 | 5 | 8 |
| 68 | 1 | 1 | 0 |
| 72 | 108 | 49 | 59 |


The same in bands:

| band (bytes) | event types |
|---|---|
| 0-8 | 30 |
| 9-16 | 24 |
| 17-32 | 46 |
| 33-48 | 15 |
| 49-64 | 16 |
| 65-72 | 109 |


Count of event types by `flow` code and class:

| flow | DURABLE | EPHEMERAL | total |
|---|---|---|---|
| - | 1 | 0 | 1 |
| E | 0 | 1 | 1 |
| EF | 118 | 16 | 134 |
| ER | 0 | 1 | 1 |
| R | 0 | 103 | 103 |

## 3. Text sent as its own events

Produced by `s03_text.py` and the formatting code in `assemble2.py` (appendix A). Table 3a: modules whose event tables use `textparts_part_t` (`lib/ds/textparts`: 52 text bytes per part, at most 255 parts, one 72-byte payload per part). Max text = the constant named in the cell (resolved by `consts.py`); parts = ceil(max/52). Table 3b: reject reasons that the module emits only from the part handler or the text store.

| module | part event kinds (command, fact) | text fields: max bytes (parts) |
|---|---|---|
| bank/payreq | PAYREQ_PUT_REASON, PAYREQ_REASON_SET | reason: REASON_MAX=140 (3 parts) |
| books/bankbook | BANKBOOK_PUT_TEXT, BANKBOOK_TEXT_SET | name: NAME_MAX=140 (3 parts); reference: REFERENCE_MAX=140 (3 parts); party_account: PARTY_ACCOUNT_MAX=34 (1 part) |
| books/recon | RECON_PUT_TEXT, RECON_TEXT_SET | note (match member): NOTE_MAX=160 (4 parts); dissolve reason: NOTE_MAX=160 (4 parts) |
| feedback/requests | REQUESTS_PUT_TEXT, REQUESTS_TITLE_PART, REQUESTS_BODY_PART, REQUESTS_COMMENT_PART | title: TITLE_MAX=160 (4 parts); body: BODY_MAX=4096 (79 parts); comment: COMMENT_MAX=1024 (20 parts) |
| invoices/invoices | INVOICES_PUT_TEXT, INVOICES_TEXT_SET | supplier: SUPPLIER_MAX=120 (3 parts); eik: EIK_MAX=13 (1 part); vat_no: VAT_NO_MAX=14 (1 part); iban: IBAN_MAX=34 (1 part); bic: BIC_MAX=11 (1 part); number: NUMBER_MAX=32 (1 part); path: PATH_MAX=255 (5 parts); drive_id: DRIVE_ID_MAX=64 (2 parts); reader note: NOTE_MAX=160 (4 parts); person note: NOTE_MAX=160 (4 parts) |
| money/ledger | LEDGER_PUT_TEXT, LEDGER_TEXT_SET | entry note: NOTE_MAX=768 (15 parts); count note: NOTE_MAX=768 (15 parts); imported entry note: NOTE_MAX=768 (15 parts); imported count note: NOTE_MAX=768 (15 parts) |
| notify/alerts | NOTIFY_PUT_NOTE, NOTIFY_NOTE_SET | note: NOTE_MAX=160 (4 parts) |
| reservations/resv | RESV_PUT_TEXT, RESV_REQUEST_TEXT, RESV_TEXT_SET, RESV_REQUEST_TEXT_SET | name: NAME_MAX=128 (3 parts); phone: PHONE_MAX=32 (1 part); email: EMAIL_MAX=128 (3 parts); notes: NOTES_MAX=1024 (20 parts); cancel reason: CANCEL_REASON_MAX=128 (3 parts) |

Reject reasons (3b). `part-handler only` = the constant is used in no non-test source file except the text handler (`*_react_text.c`, `*_react_note.c`, `*_react_reason.c`); file names in brackets are the emitting sources. `store full` = reasons for a full text pool, emitted when the owning record or its text is declared. `shared` = also used outside the text handler.

| module | part-handler only | store full | shared |
|---|---|---|---|
| bank/payreq | TEXT_DONE [payreq_react_reason.c]; TEXT_ORDER [payreq_react_reason.c] | none | none |
| books/bankbook | TEXT_DONE [bankbook_react_text.c]; TEXT_ORDER [bankbook_react_text.c] | TEXTS_FULL [bankbook_react_line.c] | none |
| books/recon | TEXT_DONE [recon_react_text.c]; TEXT_ORDER [recon_react_text.c] | TEXTS_FULL [recon_react.c,recon_react_text.c] | none |
| feedback/requests | TEXT_NOT_EXPECTED [requests_react_text.c] | none | BAD_TEXT [requests_react_status.c,requests_react_text.c] |
| invoices/invoices | IBANS_FULL [invoices_react_text.c]; TEXT_DONE [invoices_react_text.c]; TEXT_ORDER [invoices_react_text.c] | TEXTS_FULL [invoices_react.c,invoices_react_payment.c,invoices_react_reading.c] | none |
| money/ledger | TEXT_DONE [ledger_react_text.c]; TEXT_ORDER [ledger_react_text.c] | TEXTS_FULL [ledger_react_count.c,ledger_react_entry.c] | none |
| notify/alerts | NOTE_DONE [notify_react_note.c]; NOTE_LENGTH [notify_react_note.c]; NOTE_ORDER [notify_react_note.c]; NOT_DONE [notify_react_note.c]; NO_NOTE [notify_react_note.c] | NOTES_FULL [notify_react.c] | none |
| reservations/resv | TEXTS_FULL [resv_react_text.c]; TEXT_ORDER [resv_react_text.c] | none | BAD_TEXT [resv_react_outcome.c,resv_react_text.c] |

Total: 8 event modules use `textparts` and 19 reject reasons are emitted only by their part handlers. Modules whose non-test sources mention `textparts` (16): the 8 above plus bank/banktool (tool), books/booktool (tool), d1/d1wire (wire), feedback/reqtool (tool), invoices/invtool (tool), money/ledgertool (tool), notify/alerttool (tool), reservations/resvtool (tool). Modules whose `c_library` lists `lib/ds/textparts` in `BUCK` (14): bank/banktool, bank/payreq, books/bankbook, books/closetool, books/monthcheck, books/recon, d1/d1wire, feedback/reqtool, feedback/requests, invoices/invoices, money/ledger, notify/alerts, reservations/resv, reservations/resvtool. `plan/wave5.md` and `docs/architecture.md` section 15.2 say 9 modules send long texts as several events; the measurement finds 8 event modules.

Table 3c: event kinds dedicated to a text (constant name contains NAME, NAMED, SLUG, NOTE, TEXT or EMAIL) whose payload is not `textparts_part_t`; each text fits one event; max = array size of the `char` field, resolved from the struct:

| module | event kind | payload struct | char field | bytes |
|---|---|---|---|---|
| bank/wallet | WALLET_PUT_BENEFICIARY_NAME | wallet_name_t | text | 52 |
| bank/wallet | WALLET_BENEFICIARY_NAMED | wallet_name_t | text | 52 |
| calendar/cal | CAL_PUT_NAME | cal_event_text_t | text | 56 |
| calendar/cal | CAL_PUT_SLUG | cal_event_text_t | text | 56 |
| calendar/cal | CAL_EVENT_NAMED | cal_event_text_t | text | 56 |
| calendar/cal | CAL_EVENT_SLUGGED | cal_event_text_t | text | 56 |
| people/people | PEOPLE_RENAME | people_text_t | text | 64 |
| people/people | PEOPLE_SET_EMAIL | people_text_t | text | 64 |
| people/people | PEOPLE_NAMED | people_text_t | text | 64 |
| people/people | PEOPLE_EMAIL_SET | people_text_t | text | 64 |
| pos/catalog | POS_PUT_ITEM_NAME | pos_put_name_t | name | 56 |
| pos/catalog | POS_ITEM_NAMED | pos_item_named_t | name | 56 |
| pos/catalog | POS_CHANGE_NAMED | pos_change_named_t | name | 56 |
| pos/catalog | POS_PUT_CATEGORY_NAME | pos_group_t | name | 56 |
| staff/shifts | SHIFTS_PUT_NOTE | shifts_note_t | text | 52 |
| staff/shifts | SHIFTS_NOTE_SET | shifts_note_t | text | 52 |

Other event kinds with an inline `char` array that is not a dedicated text event (per module; counted per event kind and char field): bank/payreq 2, bank/wallet 4, books/bankbook 4, books/fiscal 6, books/monthend 6, calendar/cal 6, feedback/requests 2, money/ledger 5, notify/alerts 2, people/people 2, pos/catalog 15, reservations/resv 12, staff/shifts 2.

## 4. Time and caller in payloads

Produced by `s04_fields_md.py` (appendix A) from the payload struct of every event row (nested struct fields are flattened with a dotted prefix). Time patterns: a field name ending in `_utc`, `_ms`, `_us`, `_ns`, `_s`, `_day`, `_days`, `_night`, `_min`, `_minutes`, `_months`, `_at`, `_time`, `_date`, `_until`, `_since`, or equal to `night`, `day`, `at`, `since`, `until`, `time`, `date`, `when`, `minutes`, `deadline`, `expires`, `month`. Caller patterns: a name equal to or ending in `_by`: `by`, `author`, `caller`, `person`, `actor`, `user`, `who` (so `recorded_by`, `voided_by` and the like are included). The name match alone does not prove a caller: `person` is also the subject of a change. Column `caller set at` lists assignments in non-test sources where the right side is the caller (`call->person`, `caller`, `reqtool_caller()`) and the left side resolves to this struct and field (the declared type of the left variable is looked up in the enclosing function); `none found` means no such assignment exists, so the field holds something else (for `people.person` the person being changed).

Table 4a: time fields. `type` is the C type; the struct does not record the unit, the name suffix is the only hint.

| module | payload struct | field | type | event kinds using the struct |
|---|---|---|---|---|
| access/keysync | keysync_wanted_t | now_utc | int64_t | KEYSYNC_WANTED |
| access/keysync | keysync_started_t | started_utc | int64_t | KEYSYNC_STARTED |
| access/keysync | keysync_ended_t | retry_after_s | uint16_t | KEYSYNC_ENDED |
| access/keysync | keysync_ended_t | ended_utc | int64_t | KEYSYNC_ENDED |
| bank/cardpay | cardpay_sale_t | ins_utc | int64_t | CARDPAY_PUT_SALE, CARDPAY_SALE_SET |
| bank/cardpay | cardpay_sale_t | night | int32_t | CARDPAY_PUT_SALE, CARDPAY_SALE_SET |
| bank/cardpay | cardpay_taken_up_to_t | up_to_utc | int64_t | CARDPAY_PUT_TAKEN_UP_TO, CARDPAY_TAKEN_UP_TO |
| bank/cardpay | cardpay_rejected_t | night | int32_t | CARDPAY_REJECTED |
| bank/payreq | payreq_request_t | requested_utc | int64_t | PAYREQ_REQUEST, PAYREQ_ADDED |
| bank/payreq | payreq_request_t | due_day | int32_t | PAYREQ_REQUEST, PAYREQ_ADDED |
| bank/payreq | payreq_paid_t | marked_utc | int64_t | PAYREQ_MARK_PAID, PAYREQ_PAYMENT_MARKED |
| bank/payreq | payreq_paid_t | paid_day | int32_t | PAYREQ_MARK_PAID, PAYREQ_PAYMENT_MARKED |
| bank/payreq | payreq_cancel_t | cancelled_utc | int64_t | PAYREQ_CANCEL, PAYREQ_CANCEL_RECORDED |
| bank/wallet | wallet_balance_t | changed_utc | int64_t | WALLET_PUT_BALANCE, WALLET_BALANCE_SET |
| bank/wallet | wallet_txn_t | created_utc | int64_t | WALLET_PUT_TXN, WALLET_TXN_SET |
| base/kit | club_tick_t | now_utc | int64_t | CLUB_TICK |
| base/kit | club_tick_t | mono_ms | uint64_t | CLUB_TICK |
| base/kit | club_net_done_t | retry_after_s | uint16_t | CLUB_NET_DONE |
| base/kit | club_net_done_t | now_utc | int64_t | CLUB_NET_DONE |
| base/kit | club_called_t | now_utc | int64_t | CLUB_CALLED |
| base/kit | club_net_wanted_t | deadline_ms | uint32_t | CLUB_NET_WANTED |
| books/bankbook | bankbook_account_t | opened_day | int32_t | BANKBOOK_PUT_ACCOUNT, BANKBOOK_ACCOUNT_SET |
| books/bankbook | bankbook_account_t | closed_day | int32_t | BANKBOOK_PUT_ACCOUNT, BANKBOOK_ACCOUNT_SET |
| books/bankbook | bankbook_statement_t | from_day | int32_t | BANKBOOK_PUT_STATEMENT, BANKBOOK_STATEMENT_SET |
| books/bankbook | bankbook_statement_t | to_day | int32_t | BANKBOOK_PUT_STATEMENT, BANKBOOK_STATEMENT_SET |
| books/bankbook | bankbook_line_t | booked_day | int32_t | BANKBOOK_PUT_LINE, BANKBOOK_LINE_SET |
| books/bankbook | bankbook_line_t | value_day | int32_t | BANKBOOK_PUT_LINE, BANKBOOK_LINE_SET |
| books/bankbook | bankbook_void_t | decided_utc | int64_t | BANKBOOK_VOID, BANKBOOK_VOIDED |
| books/bankbook | bankbook_rejected_t | day | int32_t | BANKBOOK_REJECTED |
| books/fiscal | fiscal_device_t | from_day | int32_t | FISCAL_PUT_DEVICE, FISCAL_DEVICE_SET |
| books/fiscal | fiscal_device_t | to_day | int32_t | FISCAL_PUT_DEVICE, FISCAL_DEVICE_SET |
| books/fiscal | fiscal_report_t | month_day | int32_t | FISCAL_PUT_REPORT, FISCAL_REPORT_SET |
| books/fiscal | fiscal_rejected_t | month_day | int32_t | FISCAL_REJECTED |
| books/monthend | monthend_mark_t | month_day | int32_t | MONTHEND_MARK, MONTHEND_MARKED |
| books/monthend | monthend_mark_t | decided_utc | int64_t | MONTHEND_MARK, MONTHEND_MARKED |
| books/monthend | monthend_close_t | month_day | int32_t | MONTHEND_CLOSE, MONTHEND_CLOSED |
| books/monthend | monthend_close_t | decided_utc | int64_t | MONTHEND_CLOSE, MONTHEND_CLOSED |
| books/monthend | monthend_reopen_t | month_day | int32_t | MONTHEND_REOPEN, MONTHEND_REOPENED |
| books/monthend | monthend_reopen_t | decided_utc | int64_t | MONTHEND_REOPEN, MONTHEND_REOPENED |
| books/monthend | monthend_rejected_t | month_day | int32_t | MONTHEND_REJECTED |
| books/recon | recon_member_t | night | int32_t | RECON_ADD_MEMBER, RECON_MEMBER_ADDED |
| books/recon | recon_member_t | decided_utc | int64_t | RECON_ADD_MEMBER, RECON_MEMBER_ADDED |
| books/recon | recon_dissolve_t | decided_utc | int64_t | RECON_DISSOLVE, RECON_DISSOLVED |
| calendar/cal | cal_event_core_t | start_utc | int64_t | CAL_PUT_EVENT, CAL_EVENT_SET |
| calendar/cal | cal_event_core_t | end_utc | int64_t | CAL_PUT_EVENT, CAL_EVENT_SET |
| d1/d1sync | d1_started_t | now_utc | int64_t | D1_STARTED |
| d1/d1sync | club_net_done_t | retry_after_s | uint16_t | D1_ENDED |
| d1/d1sync | club_net_done_t | now_utc | int64_t | D1_ENDED |
| feedback/requests | requests_open_t | at | int64_t | REQUESTS_OPEN, REQUESTS_OPENED |
| feedback/requests | requests_edit_t | at | int64_t | REQUESTS_EDIT, REQUESTS_EDITED |
| feedback/requests | requests_status_t | at | int64_t | REQUESTS_SET_STATUS, REQUESTS_STATUS_SET |
| feedback/requests | requests_comment_t | at | int64_t | REQUESTS_COMMENT, REQUESTS_COMMENTED |
| icash/icashwire | icash_started_t > icash_arg_t | arg.now_utc | int64_t | ICASH_STARTED |
| icash/icashwire | icash_started_t > icash_arg_t | arg.from_utc | int64_t | ICASH_STARTED |
| icash/icashwire | icash_started_t > icash_arg_t | arg.mark_utc | int64_t | ICASH_STARTED |
| icash/icashwire | icash_ended_t | retry_after_s | uint16_t | ICASH_ENDED |
| icash/icashwire | icash_ended_t | now_utc | int64_t | ICASH_ENDED |
| icash/icashwire | icash_ended_t > icash_done_t | done.newest_utc | int64_t | ICASH_ENDED |
| invoices/invoices | invoices_file_t | seen_utc | int64_t | INVOICES_ADD_FILE, INVOICES_FILE_ADDED |
| invoices/invoices | invoices_file_t | modified_utc | int64_t | INVOICES_ADD_FILE, INVOICES_FILE_ADDED |
| invoices/invoices | invoices_reading_t | issued_day | int32_t | INVOICES_PUT_READING, INVOICES_CORRECT, INVOICES_READING_SET, INVOICES_CORRECTED |
| invoices/invoices | invoices_reading_t | tax_day | int32_t | INVOICES_PUT_READING, INVOICES_CORRECT, INVOICES_READING_SET, INVOICES_CORRECTED |
| invoices/invoices | invoices_reading_t | due_day | int32_t | INVOICES_PUT_READING, INVOICES_CORRECT, INVOICES_READING_SET, INVOICES_CORRECTED |
| invoices/invoices | invoices_reading_t | decided_utc | int64_t | INVOICES_PUT_READING, INVOICES_CORRECT, INVOICES_READING_SET, INVOICES_CORRECTED |
| invoices/invoices | invoices_mark_t | decided_utc | int64_t | INVOICES_MARK, INVOICES_MARKED |
| invoices/invoices | invoices_payment_t | decided_utc | int64_t | INVOICES_SET_PAYMENT, INVOICES_PAYMENT_SET |
| money/forecast | forecast_t | night | int32_t | FORECAST_PUT, FORECAST_SET |
| money/forecast | forecast_t | made_utc | int64_t | FORECAST_PUT, FORECAST_SET |
| money/forecast | forecast_night_id_t | night | int32_t | FORECAST_DROP, FORECAST_CLEARED |
| money/forecast | forecast_rejected_t | night | int32_t | FORECAST_REJECTED |
| money/ledger | ledger_entry_t | night | int32_t | LEDGER_ADD_ENTRY, LEDGER_PUT_IMPORTED_ENTRY, LEDGER_ENTRY_ADDED |
| money/ledger | ledger_entry_t | recorded_utc | int64_t | LEDGER_ADD_ENTRY, LEDGER_PUT_IMPORTED_ENTRY, LEDGER_ENTRY_ADDED |
| money/ledger | ledger_void_t | voided_utc | int64_t | LEDGER_VOID_ENTRY, LEDGER_ENTRY_VOIDED |
| money/ledger | ledger_count_t | night | int32_t | LEDGER_RECORD_COUNT, LEDGER_PUT_IMPORTED_COUNT, LEDGER_COUNT_RECORDED |
| money/ledger | ledger_count_t | counted_utc | int64_t | LEDGER_RECORD_COUNT, LEDGER_PUT_IMPORTED_COUNT, LEDGER_COUNT_RECORDED |
| money/ledger | ledger_rejected_t | night | int32_t | LEDGER_REJECTED |
| money/sales | sales_receipt_t | night | int32_t | SALES_PUT_RECEIPT, SALES_RECEIPT_SET |
| money/sales | sales_receipt_t | complete_utc | int64_t | SALES_PUT_RECEIPT, SALES_RECEIPT_SET |
| money/sales | sales_night_totals_t | night | int32_t | SALES_PUT_NIGHT_TOTALS, SALES_NIGHT_TOTALS_SET, SALES_NIGHT_TOTALS_DROPPED |
| money/sales | sales_taken_up_to_t | up_to_utc | int64_t | SALES_PUT_TAKEN_UP_TO, SALES_TAKEN_UP_TO |
| money/sales | sales_rejected_t | night | int32_t | SALES_REJECTED |
| notify/alerts | notify_done_t | done_utc | int64_t | NOTIFY_MARK_DONE, NOTIFY_DONE |
| notify/alerts | notify_opened_t | raised_utc | int64_t | NOTIFY_OPENED |
| notify/alerts | notify_opened_t | night | int32_t | NOTIFY_OPENED |
| notify/alerts | notify_raise_t | night | int32_t | NOTIFY_RAISE |
| notify/alerts | notify_raise_t | raised_utc | uint32_t | NOTIFY_RAISE |
| reservations/resv | resv_core_t | created_utc | int64_t | RESV_PUT, RESV_SET |
| reservations/resv | resv_core_t | updated_utc | int64_t | RESV_PUT, RESV_SET |
| reservations/resv | resv_core_t | arrival_min | uint16_t | RESV_PUT, RESV_SET |
| reservations/resv | resv_cancelled_t | cancelled_utc | int64_t | RESV_PUT_CANCELLED, RESV_CANCELLED_AT |
| reservations/resv | resv_request_t | at_utc | int64_t | RESV_REQUEST, RESV_REQUESTED |
| reservations/resv | resv_request_t | arrival_min | uint16_t | RESV_REQUEST, RESV_REQUESTED |
| reservations/resv | resv_outside_t | updated_utc | int64_t | RESV_CHANGED_OUTSIDE |
| staff/contracts | contracts_contract_t | reference_months | uint8_t | CONTRACTS_PUT, CONTRACTS_CONTRACT_SET |
| staff/contracts | contracts_contract_t | start_day | int32_t | CONTRACTS_PUT, CONTRACTS_CONTRACT_SET |
| staff/contracts | contracts_contract_t | end_day | int32_t | CONTRACTS_PUT, CONTRACTS_CONTRACT_SET |
| staff/contracts | contracts_contract_t | daily_minutes | uint16_t | CONTRACTS_PUT, CONTRACTS_CONTRACT_SET |
| staff/contracts | contracts_contract_t | break_minutes | uint8_t | CONTRACTS_PUT, CONTRACTS_CONTRACT_SET |
| staff/contracts | contracts_contract_t | register_day | int32_t | CONTRACTS_PUT, CONTRACTS_CONTRACT_SET |
| staff/contracts | contracts_contract_t | medical_day | int32_t | CONTRACTS_PUT, CONTRACTS_CONTRACT_SET |
| staff/contracts | contracts_contract_t | period_start_day | int32_t | CONTRACTS_PUT, CONTRACTS_CONTRACT_SET |
| staff/contracts | contracts_approval_t | month_day | int32_t | CONTRACTS_APPROVE, CONTRACTS_APPROVED |
| staff/contracts | contracts_approval_t | decided_utc | int64_t | CONTRACTS_APPROVE, CONTRACTS_APPROVED |
| staff/contracts | contracts_approval_t | minutes | uint32_t | CONTRACTS_APPROVE, CONTRACTS_APPROVED |
| staff/contracts | contracts_planned_t | month_day | int32_t | CONTRACTS_PUT_PLANNED, CONTRACTS_PLANNED_SET |
| staff/contracts | contracts_planned_t > contracts_row_t | rows.start_utc | int64_t | CONTRACTS_PUT_PLANNED, CONTRACTS_PLANNED_SET |
| staff/contracts | contracts_planned_t > contracts_row_t | rows.end_utc | int64_t | CONTRACTS_PUT_PLANNED, CONTRACTS_PLANNED_SET |
| staff/shifts | shifts_commit_t | since_utc | int64_t | SHIFTS_COMMIT_DEFAULTS, SHIFTS_DEFAULTS_SET |
| staff/shifts | shifts_frozen_t | start_utc | int64_t | SHIFTS_EVENT_FROZEN |
| staff/shifts | shifts_frozen_t | end_utc | int64_t | SHIFTS_EVENT_FROZEN |
| viva/vivawire | viva_started_t > viva_arg_t | arg.now_utc | int64_t | VIVA_STARTED |
| viva/vivawire | viva_started_t > viva_arg_t | arg.from_utc | int64_t | VIVA_STARTED |
| viva/vivawire | viva_started_t > viva_arg_t | arg.to_utc | int64_t | VIVA_STARTED |
| viva/vivawire | viva_started_t > viva_arg_t | arg.mark_utc | int64_t | VIVA_STARTED |
| viva/vivawire | viva_started_t > viva_arg_t | arg.pass_to_utc | int64_t | VIVA_STARTED |
| viva/vivawire | viva_ended_t | retry_after_s | uint16_t | VIVA_ENDED |
| viva/vivawire | viva_ended_t | now_utc | int64_t | VIVA_ENDED |
| viva/vivawire | viva_ended_t > viva_done_t | done.newest_utc | int64_t | VIVA_ENDED |
| viva/vivawire | viva_ended_t > viva_done_t | done.from_utc | int64_t | VIVA_ENDED |
| viva/vivawire | viva_ended_t > viva_done_t | done.to_utc | int64_t | VIVA_ENDED |

Total: 120 time fields in 67 (module, payload) pairs; by leaf name: night 14, now_utc 10, decided_utc 10, month_day 8, retry_after_s 5, at 4, start_utc 3, end_utc 3, from_utc 3, up_to_utc 2, due_day 2, cancelled_utc 2, created_utc 2, from_day 2, to_day 2, mark_utc 2, newest_utc 2, raised_utc 2, updated_utc 2, arrival_min 2, to_utc 2, started_utc 1, ended_utc 1, ins_utc 1, requested_utc 1, marked_utc 1, paid_day 1, changed_utc 1, mono_ms 1, deadline_ms 1, opened_day 1, closed_day 1, booked_day 1, value_day 1, day 1, seen_utc 1, modified_utc 1, issued_day 1, tax_day 1, made_utc 1, recorded_utc 1, voided_utc 1, counted_utc 1, complete_utc 1, done_utc 1, at_utc 1, reference_months 1, start_day 1, end_day 1, daily_minutes 1, break_minutes 1, register_day 1, medical_day 1, period_start_day 1, minutes 1, since_utc 1, pass_to_utc 1.

Table 4b: caller-like fields.

| module | payload struct | field | type | event kinds using the struct | caller set at |
|---|---|---|---|---|---|
| bank/payreq | payreq_request_t | requested_by | uint32_t | PAYREQ_REQUEST, PAYREQ_ADDED | bank/banktool/src/banktool_request.c:83 |
| bank/payreq | payreq_paid_t | marked_by | uint32_t | PAYREQ_MARK_PAID, PAYREQ_PAYMENT_MARKED | bank/banktool/src/banktool_close.c:72, books/booktool/src/booktool_commit.c:158 |
| bank/payreq | payreq_paid_t | paid_by | uint8_t | PAYREQ_MARK_PAID, PAYREQ_PAYMENT_MARKED | none found |
| bank/payreq | payreq_cancel_t | cancelled_by | uint32_t | PAYREQ_CANCEL, PAYREQ_CANCEL_RECORDED | bank/banktool/src/banktool_close.c:96 |
| base/kit | club_called_t | person | uint32_t | CLUB_CALLED | root/app/src/write.c:73 |
| books/bankbook | bankbook_void_t | person | uint32_t | BANKBOOK_VOID, BANKBOOK_VOIDED | books/booktool/src/booktool_void.c:163 |
| books/monthend | monthend_mark_t | person | uint32_t | MONTHEND_MARK, MONTHEND_MARKED | books/closetool/src/closetool_confirm.c:141 |
| books/monthend | monthend_close_t | person | uint32_t | MONTHEND_CLOSE, MONTHEND_CLOSED | books/closetool/src/closetool_close.c:104 |
| books/monthend | monthend_reopen_t | person | uint32_t | MONTHEND_REOPEN, MONTHEND_REOPENED | books/closetool/src/closetool_close.c:144 |
| books/monthend | monthend_class_t | person | uint32_t | MONTHEND_PUT_CLASS, MONTHEND_CLASS_SET | books/closetool/src/closetool_class.c:119 |
| books/recon | recon_member_t | person | uint32_t | RECON_ADD_MEMBER, RECON_MEMBER_ADDED | books/booktool/src/booktool_commit.c:32 |
| books/recon | recon_dissolve_t | person | uint32_t | RECON_DISSOLVE, RECON_DISSOLVED | books/booktool/src/booktool_unmatch.c:141 |
| feedback/requests | requests_open_t | author | uint32_t | REQUESTS_OPEN, REQUESTS_OPENED | feedback/reqtool/src/reqtool_create.c:24 |
| feedback/requests | requests_edit_t | by | uint32_t | REQUESTS_EDIT, REQUESTS_EDITED | feedback/reqtool/src/reqtool_change.c:80 |
| feedback/requests | requests_status_t | by | uint32_t | REQUESTS_SET_STATUS, REQUESTS_STATUS_SET | feedback/reqtool/src/reqtool_status.c:24 |
| feedback/requests | requests_comment_t | author | uint32_t | REQUESTS_COMMENT, REQUESTS_COMMENTED | feedback/reqtool/src/reqtool_change.c:28 |
| invoices/invoices | invoices_reading_t | person | uint32_t | INVOICES_PUT_READING, INVOICES_CORRECT, INVOICES_READING_SET, INVOICES_CORRECTED | invoices/invtool/src/invtool_correct.c:31 |
| invoices/invoices | invoices_mark_t | person | uint32_t | INVOICES_MARK, INVOICES_MARKED | invoices/invtool/src/invtool_mark.c:61 |
| invoices/invoices | invoices_payment_t | person | uint32_t | INVOICES_SET_PAYMENT, INVOICES_PAYMENT_SET | bank/banktool/src/banktool_request.c:119, books/booktool/src/booktool_commit.c:119, books/booktool/src/booktool_unmatch.c:122, invoices/invtool/src/invtool_link.c:122, invoices/invtool/src/invtool_unlink.c:39 |
| invoices/invoices | invoices_payment_t | paid_by | uint8_t | INVOICES_SET_PAYMENT, INVOICES_PAYMENT_SET | none found |
| money/ledger | ledger_entry_t | recorded_by | uint32_t | LEDGER_ADD_ENTRY, LEDGER_PUT_IMPORTED_ENTRY, LEDGER_ENTRY_ADDED | money/ledgertool/src/ledgertool_entry_args.c:178, money/ledgertool/src/ledgertool_till.c:103 |
| money/ledger | ledger_void_t | voided_by | uint32_t | LEDGER_VOID_ENTRY, LEDGER_ENTRY_VOIDED | money/ledgertool/src/ledgertool_void.c:31 |
| money/ledger | ledger_count_t | recorded_by | uint32_t | LEDGER_RECORD_COUNT, LEDGER_PUT_IMPORTED_COUNT, LEDGER_COUNT_RECORDED | money/ledgertool/src/ledgertool_count.c:118 |
| notify/alerts | notify_done_t | person | uint32_t | NOTIFY_MARK_DONE, NOTIFY_DONE | notify/alerttool/src/alerttool_mark.c:82 |
| people/people | people_text_t | person | uint32_t | PEOPLE_RENAME, PEOPLE_SET_EMAIL, PEOPLE_ADDED +2 more | none found |
| people/people | people_ref_t | person | uint32_t | PEOPLE_REMOVE, PEOPLE_REMOVED | none found |
| people/people | people_rejected_t | person | uint32_t | PEOPLE_REJECTED | none found |
| reservations/resv | resv_request_t | person | uint32_t | RESV_REQUEST, RESV_REQUESTED | reservations/resvtool/src/resvtool_submit.c:74 |
| staff/contracts | contracts_contract_t | person | uint32_t | CONTRACTS_PUT, CONTRACTS_CONTRACT_SET | none found |
| staff/contracts | contracts_approval_t | person | uint32_t | CONTRACTS_APPROVE, CONTRACTS_APPROVED | staff/labourtool/src/labourtool_approve.c:151 |
| staff/contracts | contracts_planned_t > contracts_row_t | rows.person | uint32_t | CONTRACTS_PUT_PLANNED, CONTRACTS_PLANNED_SET | none found |
| staff/contracts | contracts_rejected_t | person | uint32_t | CONTRACTS_REJECTED | none found |
| staff/shifts | shifts_put_t | person | uint32_t | SHIFTS_ASSIGN, SHIFTS_ADD | none found |
| staff/shifts | shifts_row_set_t > shifts_row_t | row.person | uint32_t | SHIFTS_ROW_SET | none found |
| staff/shifts | shifts_rejected_t | person | uint32_t | SHIFTS_REJECTED | none found |

Total: 35 caller-like fields; 24 have an assignment from the caller, 11 have none.

## 5. State

Produced by `s06_wiring_md.py` (appendix A), which parses every `club_fold_t` table (31 folds in 24 modules; `monthcheck` has a reactor and no fold). A slice is one fold. `id` is the numeric slice id (`CLUB_SLICE_*` or a module constant). bytes = the pinned `sizeof` of the struct in the fold row. `consumes` = the fold's `in` list cut to `n_in`. `calendar/cal` is `unknown`: its header asserts only `sizeof(cal_slice_t) <= 256 KiB`; a test (`cal_series_layout_test.c:79`) checks 95312, which is not an assert in the product code and is not used in the total.

| module | slice constant | id | struct | bytes | fold function | consumes (event kinds) |
|---|---|---|---|---|---|---|
| calendar/cal | CLUB_SLICE_CALENDAR | 0 | cal_slice_t | unknown (asserted only as at most 262144; a test pins 95312) | cal_fold | 9: CAL_EVENT_SET CAL_EVENT_NAMED CAL_EVENT_SLUGGED CAL_BRAND_SET CAL_EVENT_REMOVED CAL_REJECTED CAL_EVENT_SERIES_SET CAL_SERIES_SET CAL_SERIES_REMOVED |
| people/people | CLUB_SLICE_PEOPLE | 4 | people_slice_t | 17416 | people_fold | 5: PEOPLE_ADDED PEOPLE_NAMED PEOPLE_EMAIL_SET PEOPLE_REMOVED PEOPLE_REJECTED |
| feedback/requests | REQUESTS_SLICE_LIST | 8 | requests_slice_t | 221192 | requests_fold_list | 6: REQUESTS_OPENED REQUESTS_TITLE_PART REQUESTS_EDITED REQUESTS_STATUS_SET REQUESTS_COMMENTED REQUESTS_REJECTED |
| feedback/requests | REQUESTS_SLICE_BODIES | 9 | requests_bodies_t | 4202496 | requests_fold_bodies | 3: REQUESTS_OPENED REQUESTS_BODY_PART REQUESTS_EDITED |
| feedback/requests | REQUESTS_SLICE_COMMENTS | 10 | requests_comments_t | 4292616 | requests_fold_comments | 2: REQUESTS_COMMENTED REQUESTS_COMMENT_PART |
| feedback/requests | REQUESTS_SLICE_HISTORY | 11 | requests_history_t | 294920 | requests_fold_history | 2: REQUESTS_EDITED REQUESTS_STATUS_SET |
| reservations/resv | RESV_SLICE_CORE | 12 | resv_slice_t | 229392 | resv_fold | 9: RESV_SET RESV_CANCELLED_AT RESV_REMOVED RESV_CHANGED_OUTSIDE RESV_REQUESTED RESV_APPLIED RESV_FAILED RESV_CHANGE_FORGOTTEN RESV_REJECTED |
| reservations/resv | RESV_SLICE_TEXTS | 13 | resv_texts_t | 230440 | resv_texts_fold | 6: RESV_SET RESV_TEXT_SET RESV_REQUEST_TEXT_SET RESV_REMOVED RESV_APPLIED RESV_CHANGE_FORGOTTEN |
| money/sales | SALES_SLICE | 16 | sales_slice_t | 819232 | sales_fold | 5: SALES_RECEIPT_SET SALES_NIGHT_TOTALS_SET SALES_NIGHT_TOTALS_DROPPED SALES_TAKEN_UP_TO SALES_REJECTED |
| money/forecast | FORECAST_SLICE | 17 | forecast_slice_t | 57352 | forecast_fold | 3: FORECAST_SET FORECAST_CLEARED FORECAST_REJECTED |
| money/ledger | LEDGER_SLICE | 18 | ledger_slice_t | 259088 | ledger_fold | 4: LEDGER_ENTRY_ADDED LEDGER_ENTRY_VOIDED LEDGER_COUNT_RECORDED LEDGER_REJECTED |
| money/ledger | LEDGER_TEXTS_SLICE | 19 | ledger_texts_t | 1132560 | ledger_texts_fold | 4: LEDGER_ENTRY_ADDED LEDGER_TEXT_SET LEDGER_ENTRY_VOIDED LEDGER_COUNT_RECORDED |
| staff/shifts | CLUB_SLICE_STAFF | 20 | shifts_slice_t | 253048 | shifts_fold | 8: SHIFTS_POSITION_SET SHIFTS_DEFAULTS_STAGED SHIFTS_DEFAULTS_SET SHIFTS_ROW_SET SHIFTS_ROW_DROPPED SHIFTS_NOTE_SET SHIFTS_EVENT_FROZEN SHIFTS_REJECTED |
| staff/contracts | CONTRACTS_SLICE | 21 | contracts_slice_t | 284848 | contracts_fold | 5: CONTRACTS_CONTRACT_SET CONTRACTS_ROLE_SET CONTRACTS_APPROVED CONTRACTS_REJECTED CONTRACTS_PLANNED_SET |
| pos/catalog | CLUB_SLICE_POS | 24 | pos_slice_t | 117296 | pos_fold | 17: POS_ITEM_SET POS_ITEM_NAMED POS_ITEM_GONE POS_ITEM_DROPPED POS_GROUP_SET POS_GROUP_DROPPED POS_CHANGE_SET POS_CHANGE_NAMED POS_CHANGE_APPLIED POS_CHANGE_FAILED POS_REJECTED POS_CATEGORY_SET POS_CATEGORY_GONE POS_CATEGORY_CHANGE_SET POS_CATEGORY_APPLIED POS_CATEGORY_FAILED POS_CATEGORY_DROPPED |
| icash/icashsync | ICASH_SLICE | 28 | icash_slice_t | 4368 | icash_fold | 6: ICASH_STARTED ICASH_ENDED ICASH_QUEUED ICASH_COUNTS ICASH_SYNC_REQUESTED ICASH_REJECTED |
| d1/d1sync | CLUB_SLICE_D1 | 32 | d1sync_slice_t | 512 | d1sync_fold | 4: D1_STARTED D1_ENDED D1_COUNTS D1_WAKE |
| access/keysync | CLUB_SLICE_ACCESS | 36 | keysync_slice_t | 56 | keysync_fold | 3: KEYSYNC_ASKED KEYSYNC_STARTED KEYSYNC_ENDED |
| notify/alerts | NOTIFY_SLICE | 40 | notify_slice_t | 188432 | notify_fold | 3: NOTIFY_OPENED NOTIFY_DONE NOTIFY_REJECTED |
| notify/alerts | NOTIFY_NOTES_SLICE | 41 | notify_notes_t | 155656 | notify_notes_fold | 2: NOTIFY_DONE NOTIFY_NOTE_SET |
| bank/cardpay | CARDPAY_SLICE | 44 | cardpay_slice_t | 524328 | cardpay_fold | 3: CARDPAY_SALE_SET CARDPAY_TAKEN_UP_TO CARDPAY_REJECTED |
| bank/wallet | WALLET_SLICE | 45 | wallet_slice_t | 316320 | wallet_fold | 5: WALLET_BALANCE_SET WALLET_BENEFICIARY_SET WALLET_BENEFICIARY_NAMED WALLET_TXN_SET WALLET_REJECTED |
| bank/payreq | PAYREQ_SLICE | 46 | payreq_slice_t | 196624 | payreq_fold | 4: PAYREQ_ADDED PAYREQ_PAYMENT_MARKED PAYREQ_CANCEL_RECORDED PAYREQ_REJECTED |
| bank/payreq | PAYREQ_TEXTS_SLICE | 47 | payreq_texts_t | 303112 | payreq_texts_fold | 2: PAYREQ_ADDED PAYREQ_REASON_SET |
| viva/vivasync | VIVA_SLICE | 48 | viva_slice_t | 216 | viva_fold | 3: VIVA_STARTED VIVA_ENDED VIVA_SYNC_REQUESTED |
| invoices/invoices | INVOICES_SLICE | 52 | invoices_slice_t | 1150992 | invoices_fold | 7: INVOICES_FILE_ADDED INVOICES_READING_SET INVOICES_CORRECTED INVOICES_TEXT_SET INVOICES_MARKED INVOICES_PAYMENT_SET INVOICES_REJECTED |
| invoices/invoices | INVOICES_TEXTS_SLICE | 53 | invoices_texts_t | 2031632 | invoices_texts_fold | 6: INVOICES_FILE_ADDED INVOICES_READING_SET INVOICES_CORRECTED INVOICES_TEXT_SET INVOICES_MARKED INVOICES_PAYMENT_SET |
| books/bankbook | BANKBOOK_SLICE | 56 | bankbook_slice_t | 3736736 | bankbook_fold | 6: BANKBOOK_ACCOUNT_SET BANKBOOK_STATEMENT_SET BANKBOOK_LINE_SET BANKBOOK_TEXT_SET BANKBOOK_REJECTED BANKBOOK_VOIDED |
| books/recon | RECON_SLICE | 57 | recon_slice_t | 3245984 | recon_fold | 4: RECON_MEMBER_ADDED RECON_DISSOLVED RECON_TEXT_SET RECON_REJECTED |
| books/fiscal | FISCAL_SLICE | 58 | fiscal_slice_t | 74320 | fiscal_fold | 3: FISCAL_DEVICE_SET FISCAL_REPORT_SET FISCAL_REJECTED |
| books/monthend | MONTHEND_SLICE | 59 | monthend_slice_t | 182800 | monthend_fold | 5: MONTHEND_MARKED MONTHEND_CLOSED MONTHEND_REOPENED MONTHEND_CLASS_SET MONTHEND_REJECTED |
| **total** | **31 slices** | | | **24523984** | | **154 (fold, event kind) pairs** |


Totals: 31 slices in 23 modules; 30 have a pinned size, sum 24523984 bytes (23.39 MiB); largest requests_comments_t 4292616 bytes; 154 (fold, event kind) pairs. Fold functions of `club_fold_t` have no `reads`: a fold sees only its slice and the event.


## 6. Reads across modules

### 6a. Slices each reactor declares in `reads`

From the same parse. `reads` = the reactor row's `reads` list cut to `n_reads`; each slice shows `constant=id[owner module]`, the owner being the module whose fold has that id. `foreign reads` counts slices owned by another module. Fold rows have no `reads` field (the table of section 5 is their full wiring). Note: the `resv.tick` reactor (`resv_tick_react`) points at the same three-slice array as `resv.react` but sets `n_reads = 2` (`resv_types.c:92`), so only the first two count.

| module | reactor function | rank | in | emits | max_emit | reads (slice, owner module) | foreign reads |
|---|---|---|---|---|---|---|---|
| access/keysync | keysync_react | CLUB_RANK_SYNC | 4 | 4 | 2 | CLUB_SLICE_ACCESS=36[access/keysync] | 0 |
| bank/cardpay | cardpay_react | CLUB_RANK_DOMAIN | 2 | 3 | 1 | CARDPAY_SLICE=44[bank/cardpay] | 0 |
| bank/payreq | payreq_react | CLUB_RANK_DOMAIN | 4 | 5 | 1 | PAYREQ_SLICE=46[bank/payreq], PAYREQ_TEXTS_SLICE=47[bank/payreq] | 0 |
| bank/payreq | payreq_watch | CLUB_RANK_DOMAIN | 1 | 1 | 1 | PAYREQ_SLICE=46[bank/payreq], CARDPAY_SLICE=44[bank/cardpay], SALES_SLICE=16[money/sales], NOTIFY_SLICE=40[notify/alerts] | 3 |
| bank/wallet | wallet_react | CLUB_RANK_DOMAIN | 4 | 5 | 8 | WALLET_SLICE=45[bank/wallet] | 0 |
| books/bankbook | bankbook_react | CLUB_RANK_DOMAIN | 5 | 6 | 1 | BANKBOOK_SLICE=56[books/bankbook], MONTHEND_SLICE=59[books/monthend] | 1 |
| books/fiscal | fiscal_react | CLUB_RANK_DOMAIN | 2 | 3 | 1 | FISCAL_SLICE=58[books/fiscal], MONTHEND_SLICE=59[books/monthend] | 1 |
| books/monthcheck | monthcheck_watch | CLUB_RANK_DOMAIN | 1 | 1 | 1 | MONTHEND_SLICE=59[books/monthend], BANKBOOK_SLICE=56[books/bankbook], RECON_SLICE=57[books/recon], FISCAL_SLICE=58[books/fiscal], LEDGER_SLICE=18[money/ledger], INVOICES_SLICE=52[invoices/invoices], INVOICES_TEXTS_SLICE=53[invoices/invoices], SALES_SLICE=16[money/sales], SHIFTS_SLICE=20[staff/shifts], CLUB_SLICE_CALENDAR=0[calendar/cal], NOTIFY_SLICE=40[notify/alerts] | 11 |
| books/monthend | monthend_react | CLUB_RANK_DOMAIN | 4 | 5 | 1 | MONTHEND_SLICE=59[books/monthend] | 0 |
| books/recon | recon_react | CLUB_RANK_DOMAIN | 3 | 4 | 1 | RECON_SLICE=57[books/recon], BANKBOOK_SLICE=56[books/bankbook], LEDGER_SLICE=18[money/ledger], INVOICES_SLICE=52[invoices/invoices], PAYREQ_SLICE=46[bank/payreq], MONTHEND_SLICE=59[books/monthend] | 5 |
| calendar/cal | cal_import_react | CLUB_RANK_DOMAIN | 10 | 9 | 8 | CLUB_SLICE_CALENDAR=0[calendar/cal] | 0 |
| d1/d1sync | d1sync_tick_react | CLUB_RANK_SYNC | 2 | 4 | 3 | CLUB_SLICE_D1=32[d1/d1sync], CLUB_SLICE_CALENDAR=0[calendar/cal], RESV_SLICE_CORE=12[reservations/resv], RESV_SLICE_TEXTS=13[reservations/resv] | 3 |
| d1/d1sync | d1sync_done_react | CLUB_RANK_SYNC | 1 | 3 | 3 | CLUB_SLICE_D1=32[d1/d1sync], CLUB_SLICE_CALENDAR=0[calendar/cal], RESV_SLICE_CORE=12[reservations/resv], RESV_SLICE_TEXTS=13[reservations/resv] | 3 |
| feedback/requests | requests_react | CLUB_RANK_DOMAIN | 5 | 8 | 1 | REQUESTS_SLICE_LIST=8[feedback/requests], REQUESTS_SLICE_BODIES=9[feedback/requests], REQUESTS_SLICE_COMMENTS=10[feedback/requests], REQUESTS_SLICE_HISTORY=11[feedback/requests] | 0 |
| icash/icashsync | icash_react | CLUB_RANK_SYNC | 4 | 7 | 3 | ICASH_SLICE=28[icash/icashsync], CLUB_SLICE_POS=24[pos/catalog], SALES_SLICE=16[money/sales], CLUB_SLICE_CALENDAR=0[calendar/cal] | 3 |
| invoices/invoices | invoices_react | CLUB_RANK_DOMAIN | 6 | 7 | 1 | INVOICES_SLICE=52[invoices/invoices], INVOICES_TEXTS_SLICE=53[invoices/invoices], LEDGER_SLICE=18[money/ledger], NOTIFY_SLICE=40[notify/alerts], PAYREQ_SLICE=46[bank/payreq] | 3 |
| invoices/invoices | invoices_tick | CLUB_RANK_DOMAIN | 1 | 1 | 1 | INVOICES_SLICE=52[invoices/invoices], INVOICES_TEXTS_SLICE=53[invoices/invoices], LEDGER_SLICE=18[money/ledger], NOTIFY_SLICE=40[notify/alerts], PAYREQ_SLICE=46[bank/payreq] | 3 |
| money/forecast | forecast_react | CLUB_RANK_DOMAIN | 2 | 3 | 1 | FORECAST_SLICE=17[money/forecast] | 0 |
| money/ledger | ledger_react | CLUB_RANK_DOMAIN | 6 | 5 | 2 | LEDGER_SLICE=18[money/ledger], LEDGER_TEXTS_SLICE=19[money/ledger] | 0 |
| money/sales | sales_react | CLUB_RANK_DOMAIN | 3 | 5 | 2 | SALES_SLICE=16[money/sales] | 0 |
| notify/alerts | notify_react | NOTIFY_RANK | 3 | 4 | 1 | NOTIFY_SLICE=40[notify/alerts], NOTIFY_NOTES_SLICE=41[notify/alerts] | 0 |
| people/people | people_react | CLUB_RANK_DOMAIN | 4 | 5 | 2 | CLUB_SLICE_PEOPLE=4[people/people] | 0 |
| pos/catalog | pos_react | CLUB_RANK_DOMAIN | 16 | 17 | 8 | CLUB_SLICE_POS=24[pos/catalog] | 0 |
| reservations/resv | resv_react | CLUB_RANK_DOMAIN | 8 | 11 | 2 | RESV_SLICE_CORE=12[reservations/resv], RESV_SLICE_TEXTS=13[reservations/resv], CLUB_SLICE_CALENDAR=0[calendar/cal] | 1 |
| reservations/resv | resv_tick_react | CLUB_RANK_DOMAIN | 1 | 1 | 2 | RESV_SLICE_CORE=12[reservations/resv], RESV_SLICE_TEXTS=13[reservations/resv] | 0 |
| staff/contracts | contracts_react | CLUB_RANK_DOMAIN | 4 | 5 | 1 | CONTRACTS_SLICE=21[staff/contracts], SHIFTS_SLICE=20[staff/shifts], CLUB_SLICE_PEOPLE=4[people/people] | 2 |
| staff/contracts | contracts_watch | CLUB_RANK_DOMAIN | 1 | 1 | 1 | CONTRACTS_SLICE=21[staff/contracts], SHIFTS_SLICE=20[staff/shifts], CLUB_SLICE_CALENDAR=0[calendar/cal], SALES_SLICE=16[money/sales], CLUB_SLICE_PEOPLE=4[people/people], NOTIFY_SLICE=40[notify/alerts] | 5 |
| staff/shifts | shifts_react | CLUB_RANK_DOMAIN | 8 | 7 | 2 | CLUB_SLICE_STAFF=20[staff/shifts], CLUB_SLICE_CALENDAR=0[calendar/cal], CLUB_SLICE_PEOPLE=4[people/people] | 2 |
| staff/shifts | shifts_freeze_react | CLUB_RANK_DOMAIN | 1 | 1 | 2 | CLUB_SLICE_STAFF=20[staff/shifts], CLUB_SLICE_CALENDAR=0[calendar/cal] | 1 |
| viva/vivasync | viva_react_tick | CLUB_RANK_SYNC | 2 | 4 | 2 | VIVA_SLICE=48[viva/vivasync], CARDPAY_SLICE=44[bank/cardpay], WALLET_SLICE=45[bank/wallet], CLUB_SLICE_CALENDAR=0[calendar/cal] | 3 |
| viva/vivasync | viva_react_done | CLUB_RANK_SYNC | 1 | 2 | 2 | VIVA_SLICE=48[viva/vivasync], CLUB_SLICE_NOTIFY=40[notify/alerts] | 1 |


Totals: 31 reactors declare 91 slice reads; 51 are slices of another module (17 reactors read at least one foreign slice).

Foreign slice reads per pair of systems (reader system to owner system; same system = inside):

| reader system | owner system | slice reads | inside or across |
|---|---|---|---|
| Money | Front | 4 | across |
| Money | Money | 21 | inside |
| Money | Venue | 2 | across |
| Outside | Front | 1 | across |
| Outside | Money | 4 | across |
| Outside | Venue | 8 | across |
| Venue | Front | 1 | across |
| Venue | Money | 1 | across |
| Venue | Venue | 9 | inside |

### 6b. Functions of another module that a module calls

Produced by `s13_calls.py` (appendix A). Public functions of module B = functions declared or defined in the `.h` files directly in B's directory (462 names, no name clashes between modules). A call site = an occurrence of `name(` in a non-test source of module A (including in a header) for a name declared by B; A != B. Blind spots: a call through a function pointer is not seen; a call in a comment or string is not counted (both are blanked); a local variable named like a public function would be miscounted (no case found by the name-clash check). Border: systems as in the task (Venue, Money, Outside, Front); `base` (hub, kit) belongs to none and is listed separately. Calls into `base` are summarised after the tables.

| caller module | defining module | border | call sites | functions | functions (call sites each) |
|---|---|---|---|---|---|
| access/tokencheck | access/keywire | inside Front | 3 | 3 | keywire_find (1), keywire_issuer_host (1), keywire_kid_ok (1) |
| bank/banktool | bank/cardpay | inside Money | 6 | 5 | cardpay_night (2), cardpay_match_night (1), cardpay_night_final (1), cardpay_nights_between (1), cardpay_taken_up_to (1) |
| bank/banktool | bank/payreq | inside Money | 12 | 6 | payreq_get (6), payreq_reason (2), payreq_full (1), payreq_list (1), payreq_reason_complete (1), payreq_status (1) |
| bank/banktool | bank/wallet | inside Money | 16 | 12 | wallet_payee_by_iban (2), wallet_payee_friendly (2), wallet_payee_iban (2), wallet_payee_name (2), wallet_balances (1), wallet_iban_ok (1), wallet_id_from_text (1), wallet_id_to_text (1), wallet_payee (1), wallet_payees (1), wallet_txn_count (1), wallet_txns_between (1) |
| bank/banktool | invoices/invoices | inside Money | 6 | 6 | invoices_exists (1), invoices_gross_cents (1), invoices_iban (1), invoices_of_request (1), invoices_pay_state (1), invoices_record (1) |
| bank/banktool | money/sales | inside Money | 4 | 4 | sales_night (1), sales_night_final (1), sales_nights_between (1), sales_taken_up_to (1) |
| bank/banktool | people/people | ACROSS Money->Venue | 1 | 1 | people_name (1) |
| bank/cardpay | money/sales | inside Money | 7 | 4 | sales_night (3), sales_night_final (2), sales_frozen_up_to (1), sales_night_receipts (1) |
| bank/payreq | bank/cardpay | inside Money | 1 | 1 | cardpay_gap (1) |
| bank/payreq | bank/wallet | inside Money | 1 | 1 | wallet_iban_ok (1) |
| bank/payreq | notify/alerts | ACROSS Money->Front | 2 | 2 | notify_raise_make (1), notify_raised (1) |
| books/bankbook | books/monthend | inside Money | 1 | 1 | monthend_month_closed (1) |
| books/bankbook | invoices/invoices | inside Money | 1 | 1 | invoices_to_euro (1) |
| books/booktool | bank/payreq | inside Money | 11 | 3 | payreq_get (5), payreq_status (5), payreq_count (1) |
| books/booktool | books/bankbook | inside Money | 71 | 14 | bankbook_line (22), bankbook_statement (15), bankbook_account (13), bankbook_text (7), bankbook_account_by_label (2), bankbook_active (2), bankbook_lines_between (2), bankbook_statement_done (2), bankbook_coverage (1), bankbook_kind_from_name (1), bankbook_kind_name (1), bankbook_line_euro (1), bankbook_ref_from_text (1), bankbook_space (1) |
| books/booktool | books/monthend | inside Money | 4 | 1 | monthend_month_closed (4) |
| books/booktool | books/recon | inside Money | 35 | 14 | recon_match (8), recon_reason_name (6), recon_members (4), recon_invoice_allocated (3), recon_cash_allocated (2), recon_line_allocated (2), recon_matches_of (2), recon_undocumented_name (2), recon_cash_matched (1), recon_line_matched (1), recon_month_open_money (1), recon_reason_from_name (1), recon_request_allocated (1), recon_undocumented_from_name (1) |
| books/booktool | invoices/invoices | inside Money | 29 | 13 | invoices_gross_cents (7), invoices_of_request (4), invoices_record (4), invoices_text (3), invoices_exists (2), invoices_state (2), invoices_currency_code (1), invoices_currency_from_code (1), invoices_date (1), invoices_iban (1), invoices_of_ledger_entry (1), invoices_pay_state (1), invoices_to_euro (1) |
| books/booktool | money/ledger | inside Money | 12 | 3 | ledger_entry (10), ledger_category_name (1), ledger_counterparty (1) |
| books/booktool | people/people | ACROSS Money->Venue | 3 | 3 | people_by_email (1), people_exists (1), people_name (1) |
| books/closetool | bank/cardpay | inside Money | 1 | 1 | cardpay_night (1) |
| books/closetool | bank/payreq | inside Money | 1 | 1 | payreq_status (1) |
| books/closetool | books/bankbook | inside Money | 25 | 10 | bankbook_account (6), bankbook_line (5), bankbook_line_euro (3), bankbook_text (3), bankbook_statement (2), bankbook_statements_of (2), bankbook_account_by_label (1), bankbook_active (1), bankbook_kind_name (1), bankbook_ref_to_text (1) |
| books/closetool | books/fiscal | inside Money | 44 | 7 | fiscal_device (22), fiscal_active (9), fiscal_report (8), fiscal_compare (2), fiscal_device_check (1), fiscal_expected (1), fiscal_register_month (1) |
| books/closetool | books/monthcheck | inside Money | 5 | 3 | monthcheck_figures (3), monthcheck_check (1), monthcheck_first_month (1) |
| books/closetool | books/monthend | inside Money | 26 | 8 | monthend_item_name (7), monthend_month (5), monthend_class_name (4), monthend_month_closed (4), monthend_mark (3), monthend_class (1), monthend_class_from_name (1), monthend_item_from_name (1) |
| books/closetool | books/recon | inside Money | 16 | 6 | recon_match (7), recon_matches_of (5), recon_line_matched (1), recon_reason_sum (1), recon_text (1), recon_transit (1) |
| books/closetool | invoices/invoices | inside Money | 36 | 9 | invoices_record (16), invoices_to_euro (5), invoices_currency_code (4), invoices_state (4), invoices_gross_cents (2), invoices_text (2), invoices_eik_valid (1), invoices_exists (1), invoices_kind_name (1) |
| books/closetool | money/ledger | inside Money | 5 | 5 | ledger_category_name (1), ledger_count (1), ledger_counterparty (1), ledger_entry (1), ledger_kind_name (1) |
| books/closetool | money/sales | inside Money | 1 | 1 | sales_night (1) |
| books/closetool | people/people | ACROSS Money->Venue | 1 | 1 | people_name (1) |
| books/fiscal | books/monthend | inside Money | 1 | 1 | monthend_month_closed (1) |
| books/fiscal | money/sales | inside Money | 1 | 1 | sales_month_register (1) |
| books/monthcheck | books/bankbook | inside Money | 8 | 5 | bankbook_account (4), bankbook_active (1), bankbook_coverage (1), bankbook_line (1), bankbook_line_euro (1) |
| books/monthcheck | books/fiscal | inside Money | 15 | 5 | fiscal_device (7), fiscal_active (4), fiscal_report (2), fiscal_compare (1), fiscal_device_check (1) |
| books/monthcheck | books/monthend | inside Money | 5 | 2 | monthend_month (4), monthend_mark (1) |
| books/monthcheck | books/recon | inside Money | 5 | 4 | recon_month_open_money (2), recon_match (1), recon_month_unbalanced (1), recon_reason_sum (1) |
| books/monthcheck | invoices/invoices | inside Money | 9 | 6 | invoices_record (3), invoices_state (2), invoices_check_fields (1), invoices_date (1), invoices_found_day (1), invoices_gross_cents (1) |
| books/monthcheck | money/ledger | inside Money | 2 | 2 | ledger_counts_between (1), ledger_entry (1) |
| books/monthcheck | money/sales | inside Money | 2 | 2 | sales_month_register (1), sales_night (1) |
| books/monthcheck | notify/alerts | ACROSS Money->Front | 3 | 2 | notify_raised (2), notify_raise_make (1) |
| books/monthcheck | staff/shifts | ACROSS Money->Venue | 2 | 2 | shifts_events_between (1), shifts_view (1) |
| books/monthend | invoices/invoices | inside Money | 1 | 1 | invoices_eik_valid (1) |
| books/recon | bank/payreq | inside Money | 3 | 2 | payreq_get (2), payreq_status (1) |
| books/recon | books/bankbook | inside Money | 7 | 2 | bankbook_line (4), bankbook_line_euro (3) |
| books/recon | books/monthend | inside Money | 2 | 1 | monthend_month_closed (2) |
| books/recon | invoices/invoices | inside Money | 5 | 5 | invoices_exists (1), invoices_gross_cents (1), invoices_of_request (1), invoices_record (1), invoices_state (1) |
| books/recon | money/ledger | inside Money | 5 | 1 | ledger_entry (5) |
| calendar/caltool | calendar/cal | inside Venue | 7 | 5 | cal_event_night (2), cal_series (2), cal_series_name (1), cal_series_upcoming (1), cal_upcoming (1) |
| d1/d1sync | calendar/cal | ACROSS Outside->Venue | 2 | 2 | cal_events_between (1), cal_series_list (1) |
| d1/d1sync | d1/d1wire | inside Outside | 1 | 1 | d1wire_change_arg (1) |
| d1/d1sync | reservations/resv | ACROSS Outside->Venue | 3 | 3 | resv_counts (1), resv_next_change (1), resv_record_ids (1) |
| d1/d1wire | reservations/resv | ACROSS Outside->Venue | 2 | 2 | resv_outbound (1), resv_record_ids (1) |
| feedback/reqtool | feedback/requests | inside Venue | 32 | 11 | requests_get (8), requests_row (4), requests_title_complete (4), requests_body_complete (3), requests_changes (2), requests_comment_complete (2), requests_comment_text (2), requests_comments_of (2), requests_list (2), requests_title (2), requests_body (1) |
| feedback/reqtool | people/people | inside Venue | 1 | 1 | people_name (1) |
| icash/icashsync | calendar/cal | ACROSS Outside->Venue | 1 | 1 | cal_events_between (1) |
| icash/icashsync | icash/icashwire | inside Outside | 8 | 1 | icash_type (8) |
| icash/icashsync | money/sales | ACROSS Outside->Money | 3 | 3 | sales_open_receipts (1), sales_receipt (1), sales_taken_up_to (1) |
| icash/icashsync | pos/catalog | ACROSS Outside->Money | 9 | 7 | pos_category_push (2), pos_change_get (2), pos_category_change_counts (1), pos_category_next_waiting (1), pos_change_counts (1), pos_group_is_local (1), pos_next_waiting (1) |
| icash/icashwire | pos/catalog | ACROSS Outside->Money | 4 | 4 | pos_category_push (1), pos_change_get (1), pos_group_is_local (1), pos_type (1) |
| invoices/invoices | bank/payreq | inside Money | 1 | 1 | payreq_status (1) |
| invoices/invoices | money/ledger | inside Money | 6 | 1 | ledger_entry (6) |
| invoices/invoices | notify/alerts | ACROSS Money->Front | 2 | 2 | notify_raise_make (1), notify_raised (1) |
| invoices/invtool | bank/payreq | inside Money | 1 | 1 | payreq_status (1) |
| invoices/invtool | invoices/invoices | inside Money | 103 | 32 | invoices_record (26), invoices_text (11), invoices_code (9), invoices_text_waiting (8), invoices_field_name (5), invoices_state (5), invoices_pay_state (4), invoices_by_checksum (3), invoices_to_euro (3), invoices_twin (3), invoices_gross_cents (2), invoices_method_name (2), invoices_mime_name (2), invoices_of_ledger_entry (2), invoices_cash_candidates (1), invoices_check_fields (1), invoices_currency_code (1), invoices_currency_from_code (1), invoices_date (1), invoices_due_day (1), invoices_exists (1), invoices_field_from_name (1), invoices_iban_valid (1), invoices_kind_from_name (1), invoices_kind_name (1), invoices_list (1), invoices_method_from_name (1), invoices_mime_from_type (1), invoices_problems (1), invoices_space (1), invoices_state_name (1), invoices_waiting (1) |
| invoices/invtool | money/ledger | inside Money | 7 | 2 | ledger_entry (5), ledger_counterparty (2) |
| invoices/invtool | people/people | ACROSS Money->Venue | 1 | 1 | people_name (1) |
| money/ledgertool | money/ledger | inside Money | 80 | 28 | ledger_entry (15), ledger_count (10), ledger_counts_between (5), ledger_balance_after (4), ledger_category_name (4), ledger_kind_name (4), ledger_lines (4), ledger_balance (3), ledger_count_view (3), ledger_void (3), ledger_counterparty (2), ledger_last_count (2), ledger_note (2), ledger_note_complete (2), ledger_space (2), ledger_till_entry (2), ledger_void_reason (2), ledger_category_from_name (1), ledger_combination_ok (1), ledger_corrected_count (1), ledger_count_note (1), ledger_count_note_complete (1), ledger_default_category (1), ledger_kind_from_name (1), ledger_last_night (1), ledger_replaced_entry (1), ledger_till_cash (1), ledger_totals (1) |
| money/ledgertool | money/sales | inside Money | 6 | 3 | sales_night (3), sales_night_final (2), sales_taken_up_to (1) |
| money/ledgertool | people/people | ACROSS Money->Venue | 1 | 1 | people_name (1) |
| money/moneytool | calendar/cal | ACROSS Money->Venue | 3 | 3 | cal_event (1), cal_event_night (1), cal_events_between (1) |
| money/moneytool | money/forecast | inside Money | 3 | 1 | forecast_night (3) |
| money/moneytool | money/sales | inside Money | 6 | 4 | sales_nights_full (2), sales_taken_up_to (2), sales_night (1), sales_night_final (1) |
| notify/alerttool | notify/alerts | inside Front | 15 | 10 | notify_get (4), notify_list (2), notify_note_room (2), notify_free (1), notify_kind_words (1), notify_note (1), notify_note_complete (1), notify_open_count (1), notify_subject_words (1), notify_title (1) |
| notify/alerttool | people/people | ACROSS Front->Venue | 1 | 1 | people_name (1) |
| people/peopletool | people/people | inside Venue | 18 | 12 | people_active (3), people_count (3), people_make_add (2), people_type (2), people_email (1), people_email_ok (1), people_exists (1), people_make_remove (1), people_make_rename (1), people_make_set_email (1), people_name (1), people_name_ok (1) |
| pos/postool | pos/catalog | inside Money | 39 | 17 | pos_type (7), pos_view (6), pos_category (5), pos_group_is_local (3), pos_category_change_counts (2), pos_change_get (2), pos_changes (2), pos_list (2), pos_menu_read (2), pos_category_of_key (1), pos_change_counts (1), pos_change_of (1), pos_group_by_name (1), pos_group_info (1), pos_group_list (1), pos_group_name (1), pos_key_of_pos_id (1) |
| reservations/resvtool | calendar/cal | inside Venue | 4 | 2 | cal_event (2), cal_events_between (2) |
| reservations/resvtool | people/people | inside Venue | 1 | 1 | people_name (1) |
| reservations/resvtool | reservations/resv | inside Venue | 12 | 4 | resv_list_event (4), resv_view (4), resv_view_text (3), resv_history (1) |
| reservations/resv | calendar/cal | inside Venue | 1 | 1 | cal_event (1) |
| root/app | access/keysync | inside Front | 2 | 1 | keysync_make_wanted (2) |
| root/app | access/keywire | inside Front | 2 | 2 | keywire_issuer_host (1), keywire_store (1) |
| root/app | access/tokencheck | inside Front | 4 | 4 | tokencheck_class (1), tokencheck_config_ok (1), tokencheck_run (1), tokencheck_word (1) |
| root/app | people/people | ACROSS Front->Venue | 5 | 4 | people_by_email (2), people_count (1), people_email_ok (1), people_make_add (1) |
| root/app | root/route | inside Front | 8 | 4 | route_bare (4), route_write (2), route_parse_error (1), route_request (1) |
| root/app | root/synctool | inside Front | 1 | 1 | synctool_use_adapters (1) |
| root/clubd | root/app | inside Front | 28 | 21 | app_import_result_name (3), app_net_pending (3), app_import_request_name (2), app_inbox (2), app_rc_text (2), app_access_problem (1), app_access_problem_text (1), app_hub_refusal (1), app_import_line (1), app_import_poll (1), app_load_credentials (1), app_net_turn (1), app_open (1), app_serve (1), app_take_fault (1), app_take_second_call (1), app_tick (1), app_use_clocks (1), app_use_https (1), app_use_log (1), app_wrote (1) |
| staff/contracts | books/fiscal | ACROSS Venue->Money | 2 | 2 | fiscal_active (1), fiscal_device (1) |
| staff/contracts | money/sales | ACROSS Venue->Money | 3 | 2 | sales_night (2), sales_night_final (1) |
| staff/contracts | notify/alerts | ACROSS Venue->Front | 4 | 2 | notify_raised (3), notify_raise_make (1) |
| staff/contracts | people/people | inside Venue | 2 | 1 | people_exists (2) |
| staff/contracts | staff/shifts | inside Venue | 3 | 2 | shifts_position (2), shifts_of_person (1) |
| staff/labourtool | books/fiscal | ACROSS Venue->Money | 2 | 2 | fiscal_active (1), fiscal_device (1) |
| staff/labourtool | people/people | inside Venue | 4 | 3 | people_name (2), people_by_email (1), people_exists (1) |
| staff/labourtool | staff/contracts | inside Venue | 32 | 12 | contracts_declared (5), contracts_of (5), contracts_get (4), contracts_period (3), contracts_shift_minutes (3), contracts_approval (2), contracts_findings (2), contracts_fingerprint (2), contracts_norm_minutes (2), contracts_role (2), contracts_approved_rows (1), contracts_coverage (1) |
| staff/labourtool | staff/shifts | inside Venue | 5 | 3 | shifts_position (3), shifts_of_person (1), shifts_position_by_name (1) |
| staff/shifts | calendar/cal | inside Venue | 7 | 4 | cal_event (3), cal_event_series (2), cal_events_between (1), cal_series (1) |
| staff/shifts | people/people | inside Venue | 1 | 1 | people_active (1) |
| staff/shifttool | calendar/cal | inside Venue | 3 | 3 | cal_event_series (1), cal_events_between (1), cal_series_name (1) |
| staff/shifttool | people/people | inside Venue | 2 | 2 | people_by_email (1), people_name (1) |
| staff/shifttool | staff/shifts | inside Venue | 30 | 10 | shifts_position (8), shifts_defaults (4), shifts_event (4), shifts_of_person (4), shifts_position_by_name (3), shifts_events_between (2), shifts_note (2), shifts_default_series (1), shifts_store_full (1), shifts_view (1) |
| viva/vivasync | bank/cardpay | ACROSS Outside->Money | 2 | 2 | cardpay_newest_utc (1), cardpay_taken_up_to (1) |
| viva/vivasync | bank/wallet | ACROSS Outside->Money | 2 | 2 | wallet_newest_txn_utc (1), wallet_primary (1) |
| viva/vivasync | calendar/cal | ACROSS Outside->Venue | 1 | 1 | cal_events_between (1) |
| viva/vivasync | notify/alerts | ACROSS Outside->Front | 2 | 2 | notify_raise_make (1), notify_raised (1) |
| viva/vivasync | viva/vivawire | inside Outside | 4 | 1 | viva_type (4) |
| viva/vivawire | bank/wallet | ACROSS Outside->Money | 2 | 2 | wallet_iban_ok (1), wallet_id_from_text (1) |

Counts per pair of systems (caller system to defining system), excluding `base`:

| caller system | defining system | inside or across | module pairs | distinct (pair, function) entries | call sites |
|---|---|---|---|---|---|
| Front | Front | inside | 8 | 46 | 63 |
| Front | Venue | across | 2 | 5 | 6 |
| Money | Front | across | 3 | 6 | 7 |
| Money | Money | inside | 51 | 270 | 700 |
| Money | Venue | across | 7 | 12 | 12 |
| Outside | Front | across | 1 | 2 | 2 |
| Outside | Money | across | 6 | 20 | 22 |
| Outside | Outside | inside | 3 | 3 | 13 |
| Outside | Venue | across | 5 | 9 | 9 |
| Venue | Front | across | 1 | 2 | 4 |
| Venue | Money | across | 3 | 6 | 7 |
| Venue | Venue | inside | 18 | 78 | 165 |

Totals excluding `base`: inside one system 80 module pairs, 941 call sites; across a border 28 module pairs, 69 call sites.

Calls into `base`: base/kit: 27 modules, 135 call sites, base/hub: 1 modules, 18 call sites.

Call sites across a border by the kind of the calling module: tool 13, event 43, wire 8, other 5.

### 6c. Supplementary: build dependencies between modules (BUCK `deps` and `exported_deps` of `c_library` targets)

Produced by `s05_deps.py`. A dependency A -> B means the `c_library` of A lists a target of B. This is the figure `docs/architecture.md` section 15.3 summarises as about 100 dependencies.

| from system | to system | dependencies |
|---|---|---|
| Base | Base | 1 |
| Front | Base | 10 |
| Front | Front | 11 |
| Front | Money | 20 |
| Front | Outside | 3 |
| Front | Venue | 13 |
| Money | Base | 25 |
| Money | Front | 7 |
| Money | Money | 58 |
| Money | Venue | 10 |
| Outside | Base | 13 |
| Outside | Front | 2 |
| Outside | Money | 8 |
| Outside | Outside | 6 |
| Outside | Venue | 6 |
| Venue | Base | 18 |
| Venue | Front | 2 |
| Venue | Money | 4 |
| Venue | Venue | 20 |

Total 237 dependencies: 96 inside one system, 75 across a border, 66 to or from `base`.

Cross-border dependencies (module -> module):

| from | to | systems |
|---|---|---|
| bank/banktool | notify/alerts | Money->Front |
| bank/banktool | people/people | Money->Venue |
| bank/payreq | notify/alerts | Money->Front |
| books/booktool | notify/alerts | Money->Front |
| books/booktool | people/people | Money->Venue |
| books/closetool | calendar/cal | Money->Venue |
| books/closetool | notify/alerts | Money->Front |
| books/closetool | people/people | Money->Venue |
| books/closetool | staff/shifts | Money->Venue |
| books/monthcheck | calendar/cal | Money->Venue |
| books/monthcheck | notify/alerts | Money->Front |
| books/monthcheck | staff/shifts | Money->Venue |
| d1/d1sync | calendar/cal | Outside->Venue |
| d1/d1sync | reservations/resv | Outside->Venue |
| d1/d1wire | calendar/cal | Outside->Venue |
| d1/d1wire | reservations/resv | Outside->Venue |
| icash/icashsync | calendar/cal | Outside->Venue |
| icash/icashsync | money/sales | Outside->Money |
| icash/icashsync | pos/catalog | Outside->Money |
| icash/icashwire | money/sales | Outside->Money |
| icash/icashwire | pos/catalog | Outside->Money |
| invoices/invoices | notify/alerts | Money->Front |
| invoices/invtool | notify/alerts | Money->Front |
| invoices/invtool | people/people | Money->Venue |
| money/ledgertool | people/people | Money->Venue |
| money/moneytool | calendar/cal | Money->Venue |
| notify/alerttool | people/people | Front->Venue |
| root/app | bank/banktool | Front->Money |
| root/app | bank/cardpay | Front->Money |
| root/app | bank/payreq | Front->Money |
| root/app | bank/wallet | Front->Money |
| root/app | books/bankbook | Front->Money |
| root/app | books/booktool | Front->Money |
| root/app | books/closetool | Front->Money |
| root/app | books/fiscal | Front->Money |
| root/app | books/monthcheck | Front->Money |
| root/app | books/monthend | Front->Money |
| root/app | books/recon | Front->Money |
| root/app | calendar/cal | Front->Venue |
| root/app | calendar/caltool | Front->Venue |
| root/app | d1/d1sync | Front->Outside |
| root/app | feedback/reqtool | Front->Venue |
| root/app | feedback/requests | Front->Venue |
| root/app | icash/icashsync | Front->Outside |
| root/app | invoices/invoices | Front->Money |
| root/app | invoices/invtool | Front->Money |
| root/app | money/forecast | Front->Money |
| root/app | money/ledger | Front->Money |
| root/app | money/ledgertool | Front->Money |
| root/app | money/moneytool | Front->Money |
| root/app | money/sales | Front->Money |
| root/app | people/people | Front->Venue |
| root/app | people/peopletool | Front->Venue |
| root/app | pos/catalog | Front->Money |
| root/app | pos/postool | Front->Money |
| root/app | reservations/resv | Front->Venue |
| root/app | reservations/resvtool | Front->Venue |
| root/app | staff/contracts | Front->Venue |
| root/app | staff/labourtool | Front->Venue |
| root/app | staff/shifts | Front->Venue |
| root/app | staff/shifttool | Front->Venue |
| root/app | viva/vivasync | Front->Outside |
| staff/contracts | books/fiscal | Venue->Money |
| staff/contracts | money/sales | Venue->Money |
| staff/contracts | notify/alerts | Venue->Front |
| staff/labourtool | books/fiscal | Venue->Money |
| staff/labourtool | money/sales | Venue->Money |
| staff/labourtool | notify/alerts | Venue->Front |
| viva/joint | notify/alerts | Outside->Front |
| viva/vivasync | bank/cardpay | Outside->Money |
| viva/vivasync | bank/wallet | Outside->Money |
| viva/vivasync | calendar/cal | Outside->Venue |
| viva/vivasync | notify/alerts | Outside->Front |
| viva/vivawire | bank/cardpay | Outside->Money |
| viva/vivawire | bank/wallet | Outside->Money |

## 7. Tools

Produced by `s07_tools.py` (appendix A). Families and actions: the `mcp_action_t` and `mcp_family_t` tables of `systems/club/root/app/src/registry.c` (15 families, 99 actions); each action names an MCP tool; the tool row (name, function, flags) is found in the table named by that module's `club_toolset_t`. `W` = the function reaches a call of `club_submit` (or a sink submit) through the call graph of its module; `R` = it does not; the result agrees with the absence or presence of the `MCP_TOOL_READ_ONLY` flag for all 99 actions. Commands: event constants that are inputs of a reactor (in some `in` list, in no `emits` list) and occur in the reachable functions and data tables of the tool module, plus those in the `*_make_*` functions of other modules that the tool calls. Slices: slice constants named in the reachable code plus those requested in the toolset's `bind` function (shown without the `CLUB_SLICE_` prefix and `_SLICE` suffix). Blind spots: the call graph follows names, so a tool that goes through a shared function or a dispatch table gets the union of what that code can do (e.g. every tool of `banktool`, `booktool` and `closetool` lists all slices their shared open function requests; `shifts` actions list `SHIFTS_REMOVE`); a command built by a function in another module that is not named `*_make_*` is missed; the tool modules do not read other state than the slices listed.

| family | action | MCP tool | tool module | function | W/R | commands submitted | slices read |
|---|---|---|---|---|---|---|---|
| calendar | upcoming | list_upcoming_events | calendar/caltool | bound_upcoming_events | R | - | CALENDAR |
| calendar | find | find_events | calendar/caltool | caltool_find_events | R | - | CALENDAR |
| calendar | series | list_series | calendar/caltool | caltool_list_series | R | - | CALENDAR |
| people | list | list_people | people/peopletool | peopletool_list_people | R | - | PEOPLE |
| people | add | add_person | people/peopletool | peopletool_add_person | W | PEOPLE_ADD, PEOPLE_RENAME | PEOPLE |
| people | update | update_person | people/peopletool | peopletool_update_person | W | PEOPLE_RENAME, PEOPLE_SET_EMAIL | PEOPLE |
| people | remove | remove_person | people/peopletool | peopletool_remove_person | W | PEOPLE_REMOVE | PEOPLE |
| sync | status | get_sync_status | root/synctool | synctool_get_sync_status | R | - | - |
| sync | run | sync_now | root/synctool | synctool_sync_now | W | CLUB_SYNC_NOW | - |
| feedback | request | request_feature | feedback/reqtool | reqtool_request_feature | W | REQUESTS_OPEN, REQUESTS_PUT_TEXT | PEOPLE, REQUESTS_SLICE_BODIES, REQUESTS_SLICE_COMMENTS, REQUESTS_SLICE_HISTORY, REQUESTS_SLICE_LIST |
| feedback | report | report_bug | feedback/reqtool | reqtool_report_bug | W | REQUESTS_OPEN, REQUESTS_PUT_TEXT | PEOPLE, REQUESTS_SLICE_BODIES, REQUESTS_SLICE_COMMENTS, REQUESTS_SLICE_HISTORY, REQUESTS_SLICE_LIST |
| feedback | list | list_requests | feedback/reqtool | reqtool_list_requests | R | - | PEOPLE, REQUESTS_SLICE_BODIES, REQUESTS_SLICE_COMMENTS, REQUESTS_SLICE_HISTORY, REQUESTS_SLICE_LIST |
| feedback | get | get_request | feedback/reqtool | reqtool_get_request | R | - | PEOPLE, REQUESTS_SLICE_BODIES, REQUESTS_SLICE_COMMENTS, REQUESTS_SLICE_HISTORY, REQUESTS_SLICE_LIST |
| feedback | comment | comment_on_request | feedback/reqtool | reqtool_comment_on_request | W | REQUESTS_COMMENT, REQUESTS_PUT_TEXT | PEOPLE, REQUESTS_SLICE_BODIES, REQUESTS_SLICE_COMMENTS, REQUESTS_SLICE_HISTORY, REQUESTS_SLICE_LIST |
| feedback | edit | edit_request | feedback/reqtool | reqtool_edit_request | W | REQUESTS_EDIT, REQUESTS_PUT_TEXT | PEOPLE, REQUESTS_SLICE_BODIES, REQUESTS_SLICE_COMMENTS, REQUESTS_SLICE_HISTORY, REQUESTS_SLICE_LIST |
| feedback | withdraw | withdraw_request | feedback/reqtool | reqtool_withdraw_request | W | REQUESTS_SET_STATUS | PEOPLE, REQUESTS_SLICE_BODIES, REQUESTS_SLICE_COMMENTS, REQUESTS_SLICE_HISTORY, REQUESTS_SLICE_LIST |
| feedback | set_status | set_request_status | feedback/reqtool | reqtool_set_request_status | W | REQUESTS_SET_STATUS | PEOPLE, REQUESTS_SLICE_BODIES, REQUESTS_SLICE_COMMENTS, REQUESTS_SLICE_HISTORY, REQUESTS_SLICE_LIST |
| money | get | get_night_income | money/moneytool | moneytool_get_night_income | R | - | CALENDAR, FORECAST, SALES |
| money | list | list_income | money/moneytool | moneytool_list_income | R | - | CALENDAR, FORECAST, SALES |
| money | set_forecast | set_night_forecast | money/moneytool | moneytool_set_night_forecast | W | FORECAST_PUT | CALENDAR, FORECAST, SALES |
| pos | list_products | list_products | pos/postool | postool_tool_list_products | R | - | POS |
| pos | list_categories | list_categories | pos/postool | postool_tool_list_categories | R | - | POS |
| pos | add_product | add_product | pos/postool | postool_tool_add_product | W | POS_REQUEST_ADD | POS |
| pos | update_product | update_product | pos/postool | postool_tool_update_product | W | POS_REQUEST_CHANGE | POS |
| pos | remove_product | remove_product | pos/postool | postool_tool_remove_product | W | POS_REQUEST_CHANGE | POS |
| pos | restore_product | restore_product | pos/postool | postool_tool_restore_product | W | POS_REQUEST_CHANGE | POS |
| pos | check_changes | get_product_change | pos/postool | postool_tool_get_product_change | R | - | POS |
| pos | add_category | add_category | pos/postool | postool_tool_add_category | W | POS_REQUEST_CATEGORY_ADD | POS |
| pos | update_category | update_category | pos/postool | postool_tool_update_category | W | POS_REQUEST_CATEGORY_CHANGE | POS |
| pos | remove_category | remove_category | pos/postool | postool_tool_remove_category | W | POS_REQUEST_CATEGORY_DISCARD | POS |
| reservations | list | list_reservations | reservations/resvtool | resvtool_list_reservations | R | - | CALENDAR, PEOPLE, RESV_SLICE_CORE, RESV_SLICE_TEXTS |
| reservations | get | get_reservation | reservations/resvtool | resvtool_get_reservation | R | - | CALENDAR, PEOPLE, RESV_SLICE_CORE, RESV_SLICE_TEXTS |
| reservations | update | update_reservation | reservations/resvtool | resvtool_update_reservation | W | RESV_REQUEST, RESV_REQUEST_TEXT | CALENDAR, PEOPLE, RESV_SLICE_CORE, RESV_SLICE_TEXTS |
| reservations | cancel | cancel_reservation | reservations/resvtool | resvtool_cancel_reservation | W | RESV_REQUEST, RESV_REQUEST_TEXT | CALENDAR, PEOPLE, RESV_SLICE_CORE, RESV_SLICE_TEXTS |
| reservations | reinstate | reinstate_reservation | reservations/resvtool | resvtool_reinstate_reservation | W | RESV_REQUEST, RESV_REQUEST_TEXT | CALENDAR, PEOPLE, RESV_SLICE_CORE, RESV_SLICE_TEXTS |
| reservations | book | book_reservation | reservations/resvtool | resvtool_book_reservation | W | RESV_REQUEST, RESV_REQUEST_TEXT | CALENDAR, PEOPLE, RESV_SLICE_CORE, RESV_SLICE_TEXTS |
| shifts | list | list_shifts | staff/shifttool | shifttool_list_shifts | R | - | CALENDAR, PEOPLE, SHIFTS |
| shifts | mine | my_shifts | staff/shifttool | shifttool_my_shifts | R | - | CALENDAR, PEOPLE, SHIFTS |
| shifts | assign | assign_shift | staff/shifttool | shifttool_assign_shift | W | SHIFTS_ASSIGN, SHIFTS_PUT_NOTE, SHIFTS_REMOVE | CALENDAR, PEOPLE, SHIFTS |
| shifts | unassign | unassign_shift | staff/shifttool | shifttool_unassign_shift | W | SHIFTS_REMOVE, SHIFTS_UNASSIGN | CALENDAR, PEOPLE, SHIFTS |
| shifts | add | add_shift | staff/shifttool | shifttool_add_shift | W | SHIFTS_ADD, SHIFTS_PUT_NOTE, SHIFTS_REMOVE | CALENDAR, PEOPLE, SHIFTS |
| shifts | remove | remove_shift | staff/shifttool | shifttool_remove_shift | W | SHIFTS_REMOVE | CALENDAR, PEOPLE, SHIFTS |
| shifts | list_defaults | list_default_shifts | staff/shifttool | shifttool_list_default_shifts | R | - | CALENDAR, PEOPLE, SHIFTS |
| shifts | set_defaults | set_default_shifts | staff/shifttool | shifttool_set_default_shifts | W | SHIFTS_COMMIT_DEFAULTS, SHIFTS_REMOVE, SHIFTS_STAGE_DEFAULTS | CALENDAR, PEOPLE, SHIFTS |
| shifts | list_positions | list_positions | staff/shifttool | shifttool_list_positions | R | - | CALENDAR, PEOPLE, SHIFTS |
| shifts | set_position | set_position | staff/shifttool | shifttool_set_position | W | SHIFTS_PUT_POSITION, SHIFTS_REMOVE | CALENDAR, PEOPLE, SHIFTS |
| cash | list | list_cash_ledger | money/ledgertool | ledgertool_list_cash_ledger | R | - | LEDGER, LEDGER_TEXTS, PEOPLE, SALES |
| cash | balance | get_cash_balance | money/ledgertool | ledgertool_get_cash_balance | R | - | LEDGER, LEDGER_TEXTS, PEOPLE, SALES |
| cash | summary | get_cash_summary | money/ledgertool | ledgertool_get_cash_summary | R | - | LEDGER, LEDGER_TEXTS, PEOPLE, SALES |
| cash | counts | list_cash_counts | money/ledgertool | ledgertool_list_cash_counts | R | - | LEDGER, LEDGER_TEXTS, PEOPLE, SALES |
| cash | add | add_cash_entry | money/ledgertool | ledgertool_add_cash_entry | W | LEDGER_ADD_ENTRY, LEDGER_PUT_TEXT | LEDGER, LEDGER_TEXTS, PEOPLE, SALES |
| cash | void | void_cash_entry | money/ledgertool | ledgertool_void_cash_entry | W | LEDGER_VOID_ENTRY | LEDGER, LEDGER_TEXTS, PEOPLE, SALES |
| cash | count | record_cash_count | money/ledgertool | ledgertool_record_cash_count | W | LEDGER_PUT_TEXT, LEDGER_RECORD_COUNT | LEDGER, LEDGER_TEXTS, PEOPLE, SALES |
| cash | book_till | book_till_cash | money/ledgertool | ledgertool_book_till_cash | W | LEDGER_ADD_ENTRY, LEDGER_PUT_TEXT | LEDGER, LEDGER_TEXTS, PEOPLE, SALES |
| notifications | list | list_notifications | notify/alerttool | alerttool_list_notifications | R | - | NOTIFY, NOTIFY_NOTES, PEOPLE |
| notifications | mark_done | mark_notification_done | notify/alerttool | alerttool_mark_notification_done | W | NOTIFY_MARK_DONE, NOTIFY_PUT_NOTE | NOTIFY, NOTIFY_NOTES, PEOPLE |
| bank | card_income | get_card_income | bank/banktool | banktool_get_card_income | R | - | CARDPAY, INVOICES, LEDGER, PAYREQ, PAYREQ_TEXTS, PEOPLE, SALES, WALLET |
| bank | wallet | get_wallet | bank/banktool | banktool_get_wallet | R | - | CARDPAY, INVOICES, LEDGER, PAYREQ, PAYREQ_TEXTS, PEOPLE, SALES, WALLET |
| bank | request_payment | request_payment | bank/banktool | banktool_request_payment_tool | W | INVOICES_SET_PAYMENT, PAYREQ_PUT_REASON, PAYREQ_REQUEST | CARDPAY, INVOICES, LEDGER, PAYREQ, PAYREQ_TEXTS, PEOPLE, SALES, WALLET |
| bank | list_requests | list_payment_requests | bank/banktool | banktool_list_payment_requests | R | - | CARDPAY, INVOICES, LEDGER, PAYREQ, PAYREQ_TEXTS, PEOPLE, SALES, WALLET |
| bank | mark_paid | mark_payment_paid | bank/banktool | banktool_mark_payment_paid | W | PAYREQ_MARK_PAID | CARDPAY, INVOICES, LEDGER, PAYREQ, PAYREQ_TEXTS, PEOPLE, SALES, WALLET |
| bank | cancel_request | cancel_payment_request | bank/banktool | banktool_cancel_payment_request | W | PAYREQ_CANCEL | CARDPAY, INVOICES, LEDGER, PAYREQ, PAYREQ_TEXTS, PEOPLE, SALES, WALLET |
| invoices | submit_file | submit_invoice_file | invoices/invtool | invtool_submit_invoice_file | W | INVOICES_ADD_FILE, INVOICES_PUT_TEXT | INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, PAYREQ, PEOPLE |
| invoices | list_files | list_invoice_files_to_read | invoices/invtool | invtool_list_invoice_files_to_read | R | - | INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, PAYREQ, PEOPLE |
| invoices | submit_reading | submit_invoice_reading | invoices/invtool | invtool_submit_invoice_reading | W | INVOICES_PUT_READING, INVOICES_PUT_TEXT | INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, PAYREQ, PEOPLE |
| invoices | list | list_invoices | invoices/invtool | invtool_list_invoices | R | - | INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, PAYREQ, PEOPLE |
| invoices | get | get_invoice | invoices/invtool | invtool_get_invoice | R | - | INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, PAYREQ, PEOPLE |
| invoices | correct | correct_invoice | invoices/invtool | invtool_correct_invoice | W | INVOICES_CORRECT, INVOICES_PUT_TEXT | INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, PAYREQ, PEOPLE |
| invoices | link_payment | link_invoice_payment | invoices/invtool | invtool_link_invoice_payment | W | INVOICES_PUT_TEXT, INVOICES_SET_PAYMENT | INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, PAYREQ, PEOPLE |
| invoices | unlink_payment | unlink_invoice_payment | invoices/invtool | invtool_unlink_invoice_payment | W | INVOICES_SET_PAYMENT | INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, PAYREQ, PEOPLE |
| invoices | mark_not_invoice | mark_not_an_invoice | invoices/invtool | invtool_mark_not_an_invoice | W | INVOICES_MARK, INVOICES_PUT_TEXT | INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, PAYREQ, PEOPLE |
| books | accounts | list_bank_accounts | books/booktool | booktool_accounts_tool | R | - | BANKBOOK, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON |
| books | set_account | set_bank_account | books/booktool | booktool_set_account_tool | W | BANKBOOK_PUT_ACCOUNT | BANKBOOK, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON |
| books | submit_statement | submit_bank_statement | books/booktool | booktool_submit_statement_tool | W | BANKBOOK_PUT_STATEMENT | BANKBOOK, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON |
| books | submit_lines | submit_bank_lines | books/booktool | booktool_submit_lines_tool | W | BANKBOOK_PUT_LINE, BANKBOOK_PUT_TEXT | BANKBOOK, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON |
| books | lines | list_bank_lines | books/booktool | booktool_lines_tool | R | - | BANKBOOK, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON |
| books | suggest | suggest_matches | books/booktool | booktool_suggest_tool | R | - | BANKBOOK, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON |
| books | apply_suggestions | apply_certain_matches | books/booktool | booktool_apply_tool | W | INVOICES_PUT_TEXT, INVOICES_SET_PAYMENT, PAYREQ_MARK_PAID, RECON_ADD_MEMBER, RECON_PUT_TEXT | BANKBOOK, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON |
| books | match | match_money | books/booktool | booktool_match_tool | W | INVOICES_PUT_TEXT, INVOICES_SET_PAYMENT, PAYREQ_MARK_PAID, RECON_ADD_MEMBER, RECON_PUT_TEXT | BANKBOOK, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON |
| books | unmatch | dissolve_match | books/booktool | booktool_unmatch_tool | W | INVOICES_SET_PAYMENT, RECON_DISSOLVE, RECON_PUT_TEXT | BANKBOOK, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON |
| books | void | void_bank_entry | books/booktool | booktool_void_tool | W | BANKBOOK_VOID | BANKBOOK, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON |
| monthend | status | get_month_status | books/closetool | closetool_status_tool | R | - | BANKBOOK, CALENDAR, CARDPAY, FISCAL, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON, SALES, SHIFTS |
| monthend | confirm | confirm_month_item | books/closetool | closetool_confirm_tool | W | MONTHEND_MARK | BANKBOOK, CALENDAR, CARDPAY, FISCAL, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON, SALES, SHIFTS |
| monthend | devices | list_fiscal_devices | books/closetool | closetool_devices_tool | R | - | BANKBOOK, CALENDAR, CARDPAY, FISCAL, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON, SALES, SHIFTS |
| monthend | set_device | set_fiscal_device | books/closetool | closetool_set_device_tool | W | FISCAL_PUT_DEVICE | BANKBOOK, CALENDAR, CARDPAY, FISCAL, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON, SALES, SHIFTS |
| monthend | submit_fiscal_report | submit_fiscal_report | books/closetool | closetool_submit_report_tool | W | FISCAL_PUT_REPORT | BANKBOOK, CALENDAR, CARDPAY, FISCAL, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON, SALES, SHIFTS |
| monthend | fiscal | get_fiscal_month | books/closetool | closetool_fiscal_tool | R | - | BANKBOOK, CALENDAR, CARDPAY, FISCAL, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON, SALES, SHIFTS |
| monthend | set_supplier_class | set_supplier_class | books/closetool | closetool_set_class_tool | W | MONTHEND_PUT_CLASS | BANKBOOK, CALENDAR, CARDPAY, FISCAL, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON, SALES, SHIFTS |
| monthend | pnl | get_month_pnl | books/closetool | closetool_pnl_tool | R | - | BANKBOOK, CALENDAR, CARDPAY, FISCAL, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON, SALES, SHIFTS |
| monthend | export | export_month | books/closetool | closetool_export_tool | R | - | BANKBOOK, CALENDAR, CARDPAY, FISCAL, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON, SALES, SHIFTS |
| monthend | close | close_month | books/closetool | closetool_close_tool | W | MONTHEND_CLOSE | BANKBOOK, CALENDAR, CARDPAY, FISCAL, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON, SALES, SHIFTS |
| monthend | reopen | reopen_month | books/closetool | closetool_reopen_tool | W | MONTHEND_REOPEN | BANKBOOK, CALENDAR, CARDPAY, FISCAL, INVOICES, INVOICES_TEXTS, LEDGER, LEDGER_TEXTS, MONTHEND, PAYREQ, PEOPLE, RECON, SALES, SHIFTS |
| labour | contracts | list_contracts | staff/labourtool | labourtool_contracts_tool | R | - | CALENDAR, CONTRACTS, FISCAL, PEOPLE, SALES, SHIFTS |
| labour | set_contract | set_contract | staff/labourtool | labourtool_set_contract_tool | W | CONTRACTS_PUT | CALENDAR, CONTRACTS, FISCAL, PEOPLE, SALES, SHIFTS |
| labour | set_role | set_role | staff/labourtool | labourtool_set_role_tool | W | CONTRACTS_PUT_ROLE | CALENDAR, CONTRACTS, FISCAL, PEOPLE, SALES, SHIFTS |
| labour | report | get_labour_report | staff/labourtool | labourtool_report_tool | R | - | CALENDAR, CONTRACTS, FISCAL, PEOPLE, SALES, SHIFTS |
| labour | coverage | get_staff_coverage | staff/labourtool | labourtool_coverage_tool | R | - | CALENDAR, CONTRACTS, FISCAL, PEOPLE, SALES, SHIFTS |
| labour | approve_schedule | approve_schedule | staff/labourtool | labourtool_approve_tool | W | CONTRACTS_APPROVE, CONTRACTS_PUT_PLANNED | CALENDAR, CONTRACTS, FISCAL, PEOPLE, SALES, SHIFTS |
| labour | export | export_schedule | staff/labourtool | labourtool_export_tool | R | - | CALENDAR, CONTRACTS, FISCAL, PEOPLE, SALES, SHIFTS |

Totals per family:

| family | actions | write | read only | tool module |
|---|---|---|---|---|
| calendar | 3 | 0 | 3 | calendar/caltool |
| people | 4 | 3 | 1 | people/peopletool |
| sync | 2 | 1 | 1 | root/synctool |
| feedback | 8 | 6 | 2 | feedback/reqtool |
| money | 3 | 1 | 2 | money/moneytool |
| pos | 10 | 7 | 3 | pos/postool |
| reservations | 6 | 4 | 2 | reservations/resvtool |
| shifts | 10 | 6 | 4 | staff/shifttool |
| cash | 8 | 4 | 4 | money/ledgertool |
| notifications | 2 | 1 | 1 | notify/alerttool |
| bank | 6 | 3 | 3 | bank/banktool |
| invoices | 9 | 6 | 3 | invoices/invtool |
| books | 10 | 7 | 3 | books/booktool |
| monthend | 11 | 6 | 5 | books/closetool |
| labour | 7 | 3 | 4 | staff/labourtool |

Total: 15 families, 99 actions, 58 write, 41 read only; 60 distinct commands are reachable from tools. Tool modules registered: 15. Note: the family `cash` is served by `money/ledgertool`, `notifications` by `notify/alerttool`, `sync` by `root/synctool`, and `bank`, `books`, `monthend`, `labour`, `invoices` by their tool modules; the tool `sync_now` submits `CLUB_SYNC_NOW`, an input of the sync reactors.

## 8. Connectors

Produced by `s08_adapters.py` (appendix A). Every non-extern `club_adapter_t` definition. Operations: the `*_OP_*` enum constants in the wire module header (these are the values of `op` in `club_net_wanted_t`). Session: the struct named in `session_bytes`, size from its `_Static_assert`. Commands of `parse`: the command inputs (as in section 7) reachable from the `parse` function in the wire module, plus `*_make_*` calls; the adapter hands them to the host through `club_commands_t`. `keywire_parse` produces none: it writes the keys it fetched into its session store.

| adapter | module | name | id | operations | session struct | bytes | commands from parse | build / parse / status |
|---|---|---|---|---|---|---|---|---|
| access_adapter | access/keysync (wire: access/keywire) | access | 3 | FETCH=1 | keywire_session_t | 2640 | none | keywire_build / keywire_parse / keysync_status |
| d1_adapter | d1/d1sync (wire: d1/d1wire) | website | 2 | RESV_CHANGED=1, RESV_ALL=2, RESV_MISSING=3, EVENTS=4, SERIES=5, CHECK=6, PUSH=7 | d1wire_session_t | 712 | CAL_DROP_EVENT_GAP, CAL_DROP_SERIES_GAP, CAL_PUT_BRAND, CAL_PUT_EVENT, CAL_PUT_EVENT_SERIES, CAL_PUT_NAME, CAL_PUT_SERIES, CAL_PUT_SLUG, RESV_APPLY, RESV_DROP, RESV_FAIL, RESV_PUT, RESV_PUT_CANCELLED, RESV_PUT_TEXT | d1wire_build / d1wire_parse / d1sync_status |
| icash_adapter | icash/icashsync (wire: icash/icashwire) | pos | 1 | ITEMS=1, COMPLETED=2, DELETED=3, OPEN=4, RECEIPT=5, ADD=6, UPDATE=7, GROUPS=8, GROUP_ADD=9, GROUP_UPDATE=10 | icash_session_t | 304 | ICASH_LISTED, POS_CATEGORIES_COMPLETE, POS_CATEGORY_DONE, POS_CATEGORY_REFUSED, POS_CHANGE_DONE, POS_CHANGE_REFUSED, POS_PULL_COMPLETE, POS_PUT_CATEGORY, POS_PUT_CATEGORY_NAME, POS_PUT_GROUP, POS_PUT_ITEM, POS_PUT_ITEM_NAME, SALES_PUT_RECEIPT, SALES_PUT_TAKEN_UP_TO | icash_build / icash_parse / icash_status |
| viva_adapter | viva/vivasync (wire: viva/vivawire) | viva | 4 | SALES=1, WALLETS=2, BENEFICIARIES=3, ACCOUNT_TXNS=4 | viva_session_t | 4192 | CARDPAY_PUT_SALE, CARDPAY_PUT_TAKEN_UP_TO, WALLET_PUT_BALANCE, WALLET_PUT_BENEFICIARY, WALLET_PUT_BENEFICIARY_NAME, WALLET_PUT_TXN | viva_build / viva_parse / viva_status |

Each adapter's sync state is one slice (`sync_slice`): access_adapter -> CLUB_SLICE_ACCESS, d1_adapter -> CLUB_SLICE_D1, icash_adapter -> ICASH_SLICE, viva_adapter -> VIVA_SLICE.

## 9. Libraries

Produced by `s09_libs.py` (appendix A) from `lib/<tier>/<module>` and the `BUCK` files. Code lines and test lines as in section 1. `club users` = `systems/club` modules whose non-test `c_library` lists the library (direct); `via libs` = modules that reach it only through another library; `tests only` = modules whose test targets list it and no library target does. `NONE` marks a library that no `systems/` module reaches directly or through other libraries by a library target. Dependencies are the `deps` and `exported_deps` lists; `lib/` has no dependency on `systems/`.

| library | tier | code lines | files | test lines | c_test | c_fuzz | club users (direct) | via libs | tests only | used by libs | unused in systems/ |
|---|---|---|---|---|---|---|---|---|---|---|---|
| base/core | base | 305 | 8 | 1918 | 5 | 0 | 44 modules (list below) | 5 modules | - | base/ports, ds/textparts, fmt/claims, fmt/eutime, fmt/httphdr, fmt/httpreq, fmt/httpresp, fmt/httpsrv, fmt/jdom, fmt/jkidx, fmt/jlex, fmt/jnum, fmt/jpull, fmt/jsonrpc, fmt/jstr, fmt/jw, fmt/mcp, fmt/pct, fmt/url, io/httpsx, io/posix_fs, io/posix_net, io/tls_stream, rt/dlog, sim/simfs, sim/simfs_tab, sim/simnet, sim/trace |  |
| base/ports | base | 161 | 1 | 310 | 1 | 0 | root/app, root/clubd |  | - | io/httpsx, io/osal, io/posix_clock, io/posix_fs, io/posix_net, io/posix_rand, io/tls_stream, rt/dlog, rt/mbox, sim/simclock, sim/simfs, sim/simfs_tab, sim/simhost, sim/simnet, sim/simrng |  |
| ds/dset | ds | 134 | 2 | 809 | 3 | 0 | - |  | - | sim/simhost | NONE |
| ds/ring | ds | 94 | 2 | 745 | 2 | 0 | - | base/hub, root/app | - | rt/elog, rt/mbox, rt/rx |  |
| ds/textparts | ds | 183 | 2 | 748 | 5 | 1 | 14 modules (list below) |  | - | - |  |
| fmt/claims | fmt | 407 | 5 | 881 | 5 | 1 | access/keywire, access/tokencheck, root/app |  | - | - |  |
| fmt/eutime | fmt | 252 | 2 | 874 | 7 | 0 | 31 modules (list below) |  | - | - |  |
| fmt/hmac | fmt | 100 | 2 | 477 | 4 | 0 | d1/d1wire, icash/icashwire |  | - | - |  |
| fmt/httpchunk | fmt | 46 | 2 | 289 | 1 | 0 | - | root/clubd | - | fmt/httpresp |  |
| fmt/httpdef | fmt | 56 | 1 | 0 | 0 | 0 | - | icash/icashwire, root/clubd, viva/vivawire | - | fmt/httpchunk, fmt/httphdr, fmt/httpreq, fmt/httpresp, fmt/url, io/httpsx |  |
| fmt/httphdr | fmt | 176 | 2 | 505 | 1 | 0 | - | root/clubd | - | fmt/httpresp |  |
| fmt/httpreq | fmt | 341 | 5 | 1989 | 10 | 0 | - |  | - | - | NONE |
| fmt/httpresp | fmt | 224 | 4 | 3913 | 13 | 0 | - | root/clubd | - | io/httpsx |  |
| fmt/httpsrv | fmt | 728 | 7 | 876 | 5 | 1 | root/app, root/route |  | - | - |  |
| fmt/jdom | fmt | 513 | 5 | 3761 | 13 | 0 | 17 modules (list below) | base/kit, root/route | d1/d1wire, root/route | fmt/jsonrpc, fmt/mcp |  |
| fmt/jkidx | fmt | 82 | 2 | 294 | 2 | 0 | - | 19 modules | - | fmt/jdom |  |
| fmt/jlex | fmt | 246 | 2 | 646 | 1 | 0 | - | 6 modules | - | fmt/jpull |  |
| fmt/jnum | fmt | 96 | 2 | 202 | 1 | 0 | d1/d1wire | 19 modules | - | fmt/jdom |  |
| fmt/jpnum | fmt | 47 | 2 | 158 | 1 | 0 | - | 6 modules | - | fmt/jlex, fmt/jpull |  |
| fmt/jpull | fmt | 379 | 2 | 5086 | 14 | 0 | access/keywire, d1/d1wire, icash/icashwire, viva/vivawire | access/tokencheck, root/app | - | fmt/claims |  |
| fmt/jsonrpc | fmt | 160 | 2 | 1076 | 5 | 1 | - | 18 modules | - | fmt/mcp |  |
| fmt/jstr | fmt | 188 | 2 | 408 | 2 | 0 | - | 19 modules | - | fmt/jdom |  |
| fmt/jtok | fmt | 61 | 2 | 108 | 1 | 0 | - | 19 modules | - | fmt/jdom |  |
| fmt/jutf8 | fmt | 46 | 2 | 342 | 1 | 0 | 9 modules (list below) | 19 modules | - | fmt/jlex, fmt/jstr, fmt/jw |  |
| fmt/jw | fmt | 223 | 2 | 574 | 1 | 0 | calendar/caltool, d1/d1wire, d1/joint, icash/joint, viva/joint | 17 modules | - | fmt/jdom, fmt/jsonrpc, fmt/mcp, sim/trace |  |
| fmt/mcp | fmt | 1569 | 16 | 2370 | 11 | 1 | 18 modules (list below) |  | - | - |  |
| fmt/pct | fmt | 71 | 2 | 410 | 1 | 0 | icash/icashwire, viva/vivawire |  | - | - |  |
| fmt/url | fmt | 259 | 3 | 726 | 4 | 0 | - | icash/icashwire, root/clubd, viva/vivawire | - | fmt/httpreq, fmt/pct, io/httpsx |  |
| io/cabundle | io | 0 | 0 | 26 | 1 | 0 | - | root/clubd | - | io/httpsx |  |
| io/httpsx | io | 696 | 8 | 1847 | 8 | 0 | root/clubd |  | - | - |  |
| io/osal | io | 529 | 3 | 1132 | 2 | 0 | root/clubd |  | - | - |  |
| io/posix_clock | io | 150 | 3 | 559 | 1 | 0 | root/clubd |  | - | - |  |
| io/posix_fs | io | 642 | 5 | 3847 | 13 | 0 | root/clubd |  | - | - |  |
| io/posix_listen | io | 293 | 3 | 1749 | 6 | 0 | root/clubd |  | - | - |  |
| io/posix_net | io | 431 | 3 | 1855 | 5 | 0 | root/clubd |  | - | io/httpsx, io/tls_stream |  |
| io/posix_rand | io | 102 | 3 | 387 | 1 | 0 | - |  | - | - | NONE |
| io/rs256 | io | 208 | 2 | 1563 | 7 | 0 | access/keywire, access/tokencheck |  | - | - |  |
| io/tls_stream | io | 651 | 6 | 3783 | 20 | 0 | - | root/clubd | - | io/httpsx |  |
| rt/dlog | rt | 337 | 2 | 1373 | 6 | 0 | root/app |  | - | - |  |
| rt/elog | rt | 114 | 2 | 1002 | 4 | 0 | - | base/hub, root/app | calendar/cal, feedback/requests, money/forecast, money/ledger, people/people, pos/catalog, reservations/resv | rt/rx |  |
| rt/ev | rt | 86 | 2 | 638 | 4 | 0 | 39 modules (list below) |  | - | rt/dlog, rt/elog, rt/mbox, rt/rx, rt/rxwire, sim/trace |  |
| rt/mbox | rt | 249 | 2 | 1728 | 5 | 0 | - |  | - | - | NONE |
| rt/rx | rt | 274 | 4 | 2275 | 8 | 0 | base/hub, root/app |  | calendar/cal, feedback/requests, money/forecast, money/ledger, notify/alerts, people/people, pos/catalog, reservations/resv | - |  |
| rt/rxindex | rt | 183 | 2 | 936 | 1 | 0 | - | base/hub, root/app | calendar/cal, feedback/requests, money/forecast, money/ledger, people/people, pos/catalog, reservations/resv | rt/rx |  |
| rt/rxwire | rt | 356 | 2 | 2943 | 8 | 0 | 25 modules (list below) | root/app | - | rt/rx, rt/rxindex |  |
| rt/sel | rt | 66 | 2 | 611 | 2 | 0 | - |  | - | - | NONE |
| sim/simclock | sim | 82 | 2 | 421 | 3 | 0 | root/app |  | - | sim/simhost, sim/simnet |  |
| sim/simfs | sim | 395 | 2 | 3304 | 13 | 0 | root/app |  | - | - |  |
| sim/simfs_tab | sim | 123 | 2 | 592 | 1 | 0 | - | root/app | - | sim/simfs |  |
| sim/simhost | sim | 723 | 7 | 2344 | 11 | 0 | - |  | - | - | NONE |
| sim/simnet | sim | 460 | 2 | 2313 | 7 | 0 | - |  | - | - | NONE |
| sim/simrng | sim | 97 | 2 | 724 | 5 | 0 | - |  | - | sim/simhost, sim/simnet | NONE |
| sim/trace | sim | 181 | 2 | 1154 | 5 | 0 | - |  | - | - | NONE |

- `base/core` direct users: access/keywire, access/tokencheck, bank/banktool, bank/cardpay, bank/payreq, bank/wallet, base/kit, books/bankbook, books/booktool, books/closetool, books/fiscal, books/monthend, books/recon, calendar/cal, calendar/caltool, d1/d1sync, d1/d1wire, d1/joint, feedback/reqtool, feedback/requests, icash/icashwire, icash/joint, invoices/invoices, invoices/invtool, money/ledger, money/ledgertool, money/moneytool, notify/alerts, notify/alerttool, people/people, people/peopletool, pos/catalog, pos/postool, reservations/resv, reservations/resvtool, root/app, root/clubd, root/route, root/synctool, staff/labourtool, staff/shifts, staff/shifttool, viva/joint, viva/vivawire
- `ds/textparts` direct users: bank/banktool, bank/payreq, books/bankbook, books/closetool, books/monthcheck, books/recon, d1/d1wire, feedback/reqtool, feedback/requests, invoices/invoices, money/ledger, notify/alerts, reservations/resv, reservations/resvtool
- `fmt/eutime` direct users: bank/banktool, bank/cardpay, bank/payreq, books/bankbook, books/booktool, books/closetool, books/fiscal, books/monthcheck, books/monthend, books/recon, calendar/cal, calendar/caltool, d1/d1wire, feedback/reqtool, icash/icashsync, icash/icashwire, invoices/invoices, invoices/invtool, money/ledger, money/ledgertool, money/moneytool, money/sales, notify/alerts, notify/alerttool, reservations/resvtool, root/synctool, staff/contracts, staff/labourtool, staff/shifttool, viva/vivasync, viva/vivawire
- `fmt/jdom` direct users: bank/banktool, books/booktool, books/closetool, calendar/caltool, d1/joint, feedback/reqtool, invoices/invtool, money/ledgertool, money/moneytool, notify/alerttool, people/peopletool, pos/postool, reservations/resvtool, root/app, root/synctool, staff/labourtool, staff/shifttool
- `fmt/jutf8` direct users: bank/banktool, books/booktool, books/closetool, books/monthend, calendar/caltool, invoices/invtool, notify/alerts, notify/alerttool, staff/labourtool
- `fmt/mcp` direct users: bank/banktool, base/kit, books/booktool, books/closetool, calendar/caltool, feedback/reqtool, invoices/invtool, money/ledgertool, money/moneytool, notify/alerttool, people/peopletool, pos/postool, reservations/resvtool, root/app, root/route, root/synctool, staff/labourtool, staff/shifttool
- `rt/ev` direct users: access/keysync, bank/banktool, bank/cardpay, bank/payreq, bank/wallet, base/hub, base/kit, books/bankbook, books/booktool, books/closetool, books/fiscal, books/monthcheck, books/monthend, books/recon, calendar/cal, d1/d1sync, feedback/reqtool, feedback/requests, icash/icashsync, icash/icashwire, invoices/invoices, invoices/invtool, money/forecast, money/ledger, money/ledgertool, money/sales, notify/alerts, notify/alerttool, people/people, pos/catalog, pos/postool, reservations/resvtool, root/app, root/synctool, staff/contracts, staff/labourtool, staff/shifts, viva/vivasync, viva/vivawire
- `rt/rxwire` direct users: access/keysync, bank/cardpay, bank/payreq, bank/wallet, base/hub, base/kit, books/bankbook, books/fiscal, books/monthcheck, books/monthend, books/recon, calendar/cal, d1/d1sync, feedback/requests, icash/icashsync, invoices/invoices, money/forecast, money/ledger, money/sales, notify/alerts, people/people, pos/catalog, staff/contracts, staff/shifts, viva/vivasync

Libraries nothing in `systems/` reaches (9): ds/dset, fmt/httpreq, io/posix_rand, rt/mbox, rt/sel, sim/simhost, sim/simnet, sim/simrng, sim/trace. Of these, also used by no other library: fmt/httpreq, io/posix_rand, rt/mbox, rt/sel, sim/simhost, sim/simnet, sim/trace. Libraries used in `systems/` only through other libraries (no direct user): ds/ring, fmt/httpchunk, fmt/httpdef, fmt/httphdr, fmt/httpresp, fmt/jkidx, fmt/jlex, fmt/jpnum, fmt/jsonrpc, fmt/jstr, fmt/jtok, fmt/url, io/cabundle, io/tls_stream, rt/elog, rt/rxindex, sim/simfs_tab.

| tier | modules | code lines | test lines |
|---|---|---|---|
| base | 2 | 466 | 2228 |
| ds | 3 | 411 | 2302 |
| fmt | 23 | 6270 | 25965 |
| io | 10 | 3702 | 16748 |
| rt | 8 | 1665 | 11506 |
| sim | 7 | 2061 | 10852 |

Total: 53 library modules, 14575 code lines, 69601 test lines.

## 10. Limits against the new rules

Produced by `s10_limits.py` with `cfun.py` (appendix A), over `.c` and `.h` files outside `tests/` of `systems/club`. Method: a function is a definition at file scope whose header ends in `)` and is followed by `{` (the file is first stripped of comments and string contents and of preprocessor lines). Body length = the physical lines strictly between the opening and the closing brace (blank lines included; a function with a one-line body has length 1; the signature is not counted). Parameters = top-level commas of the parameter list (`void` and empty = 0). File length = `wc -l` style physical lines. Blind spots: statement count (the rule also says 20 statements), nesting depth and cyclomatic complexity are not measured; functions that exist only through macros are not seen (there are no function-like macros in these sources: the script counts `#define NAME(` lines and finds none); a definition the parser mis-reads would be missed or merged (the spot checks in section 13 compare the parser with the source for sample files). Counting only non-blank body lines gives the same totals.

| subsystem | system | functions | body > 20 lines | > 4 parameters | files | files > 500 lines | longest function (lines) | longest file (lines) |
|---|---|---|---|---|---|---|---|---|
| access | Front | 103 | 0 | 11 | 17 | 0 | on_token (19) | keywire/src/doc.c (306) |
| bank | Money | 373 | 0 | 15 | 47 | 0 | banktool_put_request_line (20) | banktool/src/banktool.c (209) |
| base | Base | 99 | 0 | 6 | 11 | 0 | number_slices (15) | kit/kit.h (254) |
| books | Money | 1323 | 22 | 90 | 145 | 0 | put_statement_gap (30) | booktool/src/booktool_apply.c (373) |
| calendar | Venue | 147 | 1 | 5 | 26 | 0 | utf8_sequence_length (21) | caltool/src/caltool_find.c (196) |
| d1 | Outside | 262 | 0 | 13 | 26 | 0 | request_write (19) | d1wire/src/d1wire_rows.c (247) |
| feedback | Venue | 197 | 2 | 10 | 27 | 0 | put_request_reason (22) | reqtool/src/reqtool_table.c (360) |
| icash | Outside | 316 | 0 | 18 | 29 | 0 | fail (18) | icashwire/src/icashwire_items.c (289) |
| invoices | Money | 407 | 5 | 20 | 45 | 0 | put_unpaid (25) | invoices/invoices.h (493) |
| money | Money | 571 | 3 | 44 | 66 | 0 | put_counts (23) | ledger/ledger.h (426) |
| notify | Front | 132 | 0 | 7 | 21 | 0 | mark (19) | alerts/alerts.h (260) |
| people | Venue | 102 | 1 | 5 | 17 | 0 | utf8_sequence_length (21) | peopletool/src/peopletool_tools.c (153) |
| pos | Money | 395 | 7 | 5 | 39 | 1 | pos_fold (22) | catalog/catalog.h (626) |
| reservations | Venue | 249 | 1 | 11 | 27 | 0 | resvtool_put_refusal_line (21) | resv/resv.h (323) |
| root | Front | 258 | 2 | 10 | 33 | 0 | configure (28) | app/src/registry.c (350) |
| staff | Venue | 685 | 12 | 34 | 86 | 0 | put_hour (27) | contracts/contracts.h (336) |
| viva | Outside | 201 | 0 | 10 | 23 | 0 | viva_build (18) | vivawire/src/vivawire_text.c (204) |
| **all** | | **5820** | **56** | **314** | **685** | **1** | | |

Functions with a body over 30 lines: 0. Lines over 160 characters: 0.

Per module (only modules with at least one hit):

| module | functions | body > 20 | > 4 params | files > 500 | longest function (lines) |
|---|---|---|---|---|---|
| access/keysync | 29 | 0 | 2 | 0 | start (17) |
| access/keywire | 44 | 0 | 6 | 0 | on_token (19) |
| access/tokencheck | 30 | 0 | 3 | 0 | times_verdict (17) |
| bank/banktool | 166 | 0 | 7 | 0 | banktool_put_request_line (20) |
| bank/cardpay | 65 | 0 | 4 | 0 | set_totals (14) |
| bank/payreq | 66 | 0 | 3 | 0 | fold_marked (19) |
| bank/wallet | 76 | 0 | 1 | 0 | wallet_find_payee (19) |
| base/hub | 91 | 0 | 5 | 0 | number_slices (15) |
| base/kit | 8 | 0 | 1 | 0 | club_id_from_uuid_text (12) |
| books/bankbook | 116 | 0 | 6 | 0 | bankbook_react_text (17) |
| books/booktool | 487 | 3 | 39 | 0 | match_each (22) |
| books/closetool | 354 | 18 | 26 | 0 | put_statement_gap (30) |
| books/fiscal | 91 | 1 | 8 | 0 | fiscal_register_month (21) |
| books/monthcheck | 87 | 0 | 2 | 0 | monthcheck_check (20) |
| books/monthend | 65 | 0 | 3 | 0 | fold_closed (18) |
| books/recon | 123 | 0 | 6 | 0 | append_member (18) |
| calendar/cal | 69 | 1 | 4 | 0 | utf8_sequence_length (21) |
| calendar/caltool | 78 | 0 | 1 | 0 | caltool_put_plain (17) |
| d1/d1sync | 72 | 0 | 1 | 0 | d1_step_end (17) |
| d1/d1wire | 190 | 0 | 12 | 0 | request_write (19) |
| feedback/reqtool | 127 | 1 | 5 | 0 | put_request_reason (22) |
| feedback/requests | 70 | 1 | 5 | 0 | utf8_sequence_length (21) |
| icash/icashsync | 105 | 0 | 6 | 0 | fail (18) |
| icash/icashwire | 211 | 0 | 12 | 0 | icash_parse_items (18) |
| invoices/invoices | 202 | 0 | 9 | 0 | fold_corrected (18) |
| invoices/invtool | 205 | 5 | 11 | 0 | put_unpaid (25) |
| money/forecast | 30 | 0 | 1 | 0 | react_put (13) |
| money/ledger | 152 | 0 | 4 | 0 | fold_void (20) |
| money/ledgertool | 210 | 3 | 32 | 0 | put_counts (23) |
| money/moneytool | 100 | 0 | 3 | 0 | put_state (20) |
| money/sales | 79 | 0 | 4 | 0 | react_receipt (14) |
| notify/alerts | 56 | 0 | 5 | 0 | fold_note_reserved (18) |
| notify/alerttool | 76 | 0 | 2 | 0 | mark (19) |
| people/people | 57 | 1 | 3 | 0 | utf8_sequence_length (21) |
| people/peopletool | 45 | 0 | 2 | 0 | put_list_head (15) |
| pos/catalog | 230 | 7 | 1 | 1 | pos_fold (22) |
| pos/postool | 165 | 0 | 4 | 0 | put_update (19) |
| reservations/resv | 152 | 0 | 7 | 0 | resv_react_request (18) |
| reservations/resvtool | 97 | 1 | 4 | 0 | resvtool_put_refusal_line (21) |
| root/app | 157 | 2 | 8 | 0 | configure (28) |
| root/clubd | 57 | 0 | 2 | 0 | take_option (19) |
| staff/contracts | 170 | 0 | 11 | 0 | contracts_fold_approved (19) |
| staff/labourtool | 211 | 8 | 11 | 0 | put_hour (27) |
| staff/shifts | 150 | 1 | 6 | 0 | utf8_sequence_length (21) |
| staff/shifttool | 154 | 3 | 6 | 0 | put_reason (24) |
| viva/vivasync | 60 | 0 | 4 | 0 | apply_end (14) |
| viva/vivawire | 141 | 0 | 6 | 0 | viva_build (18) |

Every function with a body over 20 lines (name, file:line, body lines):

| module | function | file:line | body lines |
|---|---|---|---|
| books/booktool | match_each | books/booktool/src/booktool_match.c:196 | 22 |
| books/booktool | booktool_cash_rules | books/booktool/src/booktool_rules_docs.c:209 | 22 |
| books/booktool | put_note | books/booktool/src/booktool_match.c:11 | 21 |
| books/closetool | put_statement_gap | books/closetool/src/closetool_gap.c:20 | 30 |
| books/closetool | put_changed_figures | books/closetool/src/closetool_status.c:117 | 25 |
| books/closetool | closetool_put_device_line | books/closetool/src/closetool_device_text.c:58 | 24 |
| books/closetool | put_shift_gap | books/closetool/src/closetool_gap.c:129 | 23 |
| books/closetool | open_run | books/closetool/src/closetool_serve.c:20 | 23 |
| books/closetool | put_line | books/closetool/src/closetool_export_bank.c:49 | 22 |
| books/closetool | put_closed | books/closetool/src/closetool_export_manifest.c:13 | 22 |
| books/closetool | put_statements | books/closetool/src/closetool_export_manifest.c:80 | 22 |
| books/closetool | closetool_fiscal_month | books/closetool/src/closetool_fiscal.c:175 | 22 |
| books/closetool | answer | books/closetool/src/closetool_set_device.c:122 | 22 |
| books/closetool | closetool_put_item_line | books/closetool/src/closetool_status.c:74 | 22 |
| books/closetool | put_month_words | books/closetool/src/closetool_words.c:24 | 22 |
| books/closetool | closetool_set_class | books/closetool/src/closetool_class.c:135 | 21 |
| books/closetool | put_purchase | books/closetool/src/closetool_export_docs.c:147 | 21 |
| books/closetool | put_head | books/closetool/src/closetool_export_fiscal.c:7 | 21 |
| books/closetool | put_parts | books/closetool/src/closetool_export_manifest.c:38 | 21 |
| books/closetool | put_printed_verdict | books/closetool/src/closetool_fiscal.c:57 | 21 |
| books/closetool | put_comparison | books/closetool/src/closetool_register.c:151 | 21 |
| books/fiscal | fiscal_register_month | books/fiscal/src/fiscal_compare.c:205 | 21 |
| calendar/cal | utf8_sequence_length | calendar/cal/src/cal_check.c:7 | 21 |
| feedback/reqtool | put_request_reason | feedback/reqtool/src/reqtool_refuse.c:74 | 22 |
| feedback/requests | utf8_sequence_length | feedback/requests/src/requests_check.c:7 | 21 |
| invoices/invtool | put_unpaid | invoices/invtool/src/invtool_totals.c:89 | 25 |
| invoices/invtool | invtool_put_cash_candidates | invoices/invtool/src/invtool_cash.c:30 | 22 |
| invoices/invtool | put_header | invoices/invtool/src/invtool_list.c:81 | 21 |
| invoices/invtool | count_unpaid | invoices/invtool/src/invtool_totals.c:27 | 21 |
| invoices/invtool | unlink_payment | invoices/invtool/src/invtool_unlink.c:33 | 21 |
| money/ledgertool | put_counts | money/ledgertool/src/ledgertool_summary.c:107 | 23 |
| money/ledgertool | put_night | money/ledgertool/src/ledgertool_pos.c:48 | 21 |
| money/ledgertool | bookable | money/ledgertool/src/ledgertool_till.c:55 | 21 |
| people/people | utf8_sequence_length | people/people/src/people_value.c:7 | 21 |
| pos/catalog | pos_fold | pos/catalog/src/catalog_fold.c:249 | 22 |
| pos/catalog | pos_react_put_name | pos/catalog/src/catalog_pull.c:174 | 22 |
| pos/catalog | emit_merge | pos/catalog/src/catalog_edit.c:103 | 21 |
| pos/catalog | pos_react_request_change | pos/catalog/src/catalog_edit.c:133 | 21 |
| pos/catalog | fold_item_set | pos/catalog/src/catalog_fold.c:47 | 21 |
| pos/catalog | pos_react_request_add | pos/catalog/src/catalog_request.c:73 | 21 |
| pos/catalog | utf8_length | pos/catalog/src/catalog_text.c:9 | 21 |
| reservations/resvtool | resvtool_put_refusal_line | reservations/resvtool/src/resvtool_answer.c:49 | 21 |
| root/app | configure | root/app/src/access.c:85 | 28 |
| root/app | app_import_poll | root/app/src/importpoll.c:126 | 23 |
| staff/labourtool | put_hour | staff/labourtool/src/labourtool_cover_text.c:113 | 27 |
| staff/labourtool | put_approved_row | staff/labourtool/src/labourtool_export.c:67 | 26 |
| staff/labourtool | put_shift_line | staff/labourtool/src/labourtool_report_person.c:54 | 26 |
| staff/labourtool | put_period_row | staff/labourtool/src/labourtool_export_hours.c:73 | 23 |
| staff/labourtool | put_head | staff/labourtool/src/labourtool_report.c:46 | 23 |
| staff/labourtool | put_period | staff/labourtool/src/labourtool_report_person.c:123 | 22 |
| staff/labourtool | decide | staff/labourtool/src/labourtool_approve.c:145 | 21 |
| staff/labourtool | count_undeclared | staff/labourtool/src/labourtool_findings.c:94 | 21 |
| staff/shifts | utf8_sequence_length | staff/shifts/src/shifts_text.c:5 | 21 |
| staff/shifttool | put_reason | staff/shifttool/src/shifttool_submit.c:71 | 24 |
| staff/shifttool | shifttool_unassign_shift | staff/shifttool/src/shifttool_assign.c:161 | 22 |
| staff/shifttool | shifttool_set_default_shifts | staff/shifttool/src/shifttool_defaults.c:109 | 21 |

The file over 500 lines: pos/catalog/catalog.h (626 lines).

For comparison, the same counts for `lib/` per tier (same script logic):

| tier | functions | body > 20 lines | > 4 parameters | files | files > 500 lines |
|---|---|---|---|---|---|
| base | 27 | 0 | 0 | 9 | 0 |
| ds | 38 | 0 | 1 | 6 | 0 |
| fmt | 527 | 17 | 24 | 76 | 0 |
| io | 310 | 23 | 27 | 36 | 0 |
| rt | 133 | 2 | 5 | 18 | 0 |
| sim | 166 | 13 | 9 | 19 | 0 |

## 11. Mutable file-scope data (outside tests)

Produced by `s11_mutable.py` (appendix A): every file-scope definition in non-test `.c`/`.h` files whose declared object is not const (a pointer to const that can be reassigned counts as mutable), and every `static` object inside a function body that is not const. Cross-check with a line-based `grep -rnE` over the same files, which found the same three lines. `extern` declarations are not definitions and are not listed.

| area | file:line | object | kind | declaration |
|---|---|---|---|---|
| systems/club | systems/club/root/clubd/src/main.c:41 | g_clubd | file-scope | static clubd_t g_clubd |
| lib | lib/io/rs256/src/rs256.c:18 | current_arena | file-scope | static arena_t *current_arena |
| lib | lib/io/tls_stream/src/heap.c:20 | g_active | file-scope | static tls_obj_t *g_active |

Total: 3 (1 in `systems/club`, 2 in `lib`); function-local mutable statics: 0.

## 12. Tests

From the `BUCK` files (`s01_modules.py`, `s09_libs.py`): number of `c_test(` and `c_fuzz(` calls. Test lines: code lines under `tests/`.

| subsystem | system | modules | c_test | c_fuzz | test lines |
|---|---|---|---|---|---|
| access | Front | 3 | 21 | 2 | 5671 |
| bank | Money | 4 | 37 | 1 | 6669 |
| base | Base | 2 | 12 | 1 | 2245 |
| books | Money | 7 | 73 | 2 | 13965 |
| calendar | Venue | 2 | 25 | 2 | 4507 |
| d1 | Outside | 3 | 30 | 2 | 8117 |
| feedback | Venue | 2 | 17 | 1 | 4169 |
| icash | Outside | 3 | 34 | 2 | 10998 |
| invoices | Money | 2 | 26 | 1 | 5215 |
| money | Money | 5 | 55 | 2 | 11976 |
| notify | Front | 2 | 21 | 1 | 3469 |
| people | Venue | 2 | 16 | 2 | 2659 |
| pos | Money | 2 | 29 | 1 | 7430 |
| reservations | Venue | 2 | 19 | 2 | 4746 |
| root | Front | 4 | 30 | 1 | 7755 |
| staff | Venue | 4 | 44 | 2 | 8287 |
| viva | Outside | 3 | 21 | 2 | 6303 |
| **systems/club** | | **52** | **510** | **27** | **114181** |

| library tier | modules | c_test | c_fuzz | test lines |
|---|---|---|---|---|
| base | 2 | 6 | 0 | 2228 |
| ds | 3 | 10 | 1 | 2302 |
| fmt | 23 | 104 | 4 | 25965 |
| io | 10 | 64 | 0 | 16748 |
| rt | 8 | 38 | 0 | 11506 |
| sim | 7 | 45 | 0 | 10852 |
| **lib** | **53** | **267** | **5** | **69601** |

Grand total: 777 `c_test` and 32 `c_fuzz` targets. Fuzz targets exist in 24 of 52 `systems/club` modules; the modules with a parser or `validate` and no fuzz target are not separated here.

## 13. Spot checks

Three rows per table were checked by reading the source (or by an independent command), apart from the script that produced the row. All rows checked were correct.

| table | rows checked | how |
|---|---|---|
| 1 modules | `people/people`, `root/route`, `staff/contracts` | `grep -cv` of blank lines over the concatenated files (found with `find`) for code and test lines (555/1480, 125/313, 2138/1998), `find | wc -l` for files (10, 2, 22), `grep -c c_test` in `BUCK` (9, 1, 11); `people` has one `c_fuzz`. These three files contain no comments, so the independent count matches the comment-stripping count. |
| 2 events | `PEOPLE_ADD`, `PEOPLE_REJECTED`, `CARDPAY_PUT_TAKEN_UP_TO` (and `CLUB_CALLED`) | read the enum, the row and the assert: `people.h:84` (72, EPHEMERAL, id 0x0200), `people.h:90` (12, DURABLE, id 0x0200 + 0x40 + 4 = 0x0244), `cardpay.h:99` (8), `kit.h:131` (16, DURABLE). |
| 3 text | `requests` (title 160, body 4096), `payreq` (reason 140), `notify` reasons | `requests.h:18-19`, `payreq.h:19`; `NOTIFY_REJECT_NOT_DONE` and `NO_NOTE` are returned only in `notify_react_note.c:26-27`; ledger note 768 is `ledger.h:21`. |
| 4 fields | `requests_open_t.at`, `ledger_entry_t.recorded_by`, `payreq_paid_t.paid_by` | `requests.h:87` is `int64_t at`; `ledgertool_entry_args.c:178` is `entry->recorded_by = ctx->env.call->person`; `paid_by` is a `uint8_t` (`payreq.h:79`) with no assignment from the caller. |
| 5 slices | `keysync` (id 36, 56 bytes), `payreq` (46, 196624), `requests_bodies` (4202496) | `keysync_module.c:24` and `keysync.h:98`; `payreq.h:161`; `requests.h:246`. |
| 6a reads | `payreq_watch`, `contracts_watch`, `resv_tick_react` | `payreq_types.c:35` (4 slices, 3 foreign), `contracts_module.c:45` (6 slices), `resv_types.c:44,92` (array of 3, `n_reads = 2`). |
| 6b calls | `bank/payreq -> notify/alerts`, `bank/banktool -> people/people`, `d1/d1sync -> reservations/resv` | `payreq_watch.c:51,59` (`notify_raise_make`, `notify_raised`), `banktool_text.c:123` (`people_name`), `d1sync_next.c:23,34` and `d1sync_react.c:76` (`resv_next_change`, `resv_record_ids`, `resv_counts`). |
| 7 tools | `people/remove`, `pos/remove_product`, `cash/void` | `peopletool_tools.c` (`people_make_remove` -> `PEOPLE_REMOVE`), `postool_write.c:45` (`POS_REQUEST_CHANGE` for change, remove and restore), `ledgertool_void.c:116` (`LEDGER_VOID_ENTRY`). |
| 8 connectors | `d1_adapter`, `icash_adapter`, `access_adapter` | `d1wire.h:171` (712), `icashwire.h:46-56` (10 operations) and `:220` (304), `keywire.h:79` (2640); `keywire` source has no `out->command` use. |
| 9 libraries | `fmt/mcp`, `ds/dset`, `rt/mbox` | `grep -rl` of the `BUCK` files: 18 `systems` BUCK files list `lib/fmt/mcp:mcp`; only `lib/sim/simhost/BUCK` lists `lib/ds/dset` and no `BUCK` lists `lib/rt/mbox`. |
| 10 limits | `utf8_sequence_length` in `people_value.c`, `peopletool_open`, `people_emit` | lines 7-29 read: 21 body lines; `peopletool_open` has 6 parameters (`peopletool_args.c:37`); `people_emit` has 5. |
| 11 mutable | the three listed objects | `grep -rnE` for column-0 non-const declarations and for function-local `static` over `systems` and `lib` finds the same three lines and no other. |
| 12 tests | sums | `grep -c '^c_test('` over all `BUCK` files = 777 = 510 (`systems/club`) + 267 (`lib`); `c_fuzz` 32 = 27 + 5. |

## 14. Where the measurements differ from the design papers

Facts only; nothing here is a recommendation.

- `docs/architecture.md` 15.2 and `plan/wave5.md`: "9 modules send a long text as several events through `lib/ds/textparts`". Measured: 8 event modules use it (section 3); 16 modules mention it in non-test sources (8 event modules, 7 tool modules and the `d1wire` wire module) and 14 list it in `BUCK`.
- `docs/architecture.md` 15.3: "about 100 dependencies between modules, 70 inside one of the four systems, 30 across; 7 from tool modules". Measured on build dependencies (section 6c): 237 `c_library` dependency edges, of which 96 inside one system, 75 across a border and 66 to or from `base`; measured on function calls (section 6b): 80 module pairs inside one system and 28 pairs across a border, 69 call sites across against 941 inside.
- `docs/architecture.md` 15.3: "tool modules are 43% of the first system's source lines". Measured: 43.5% of code lines (section 1).
- `docs/architecture.md` 15.2: "in the first system half of the event types are of that class (EPHEMERAL)". Measured: 121 of 240.
- `plan/wave5.md` section 2 limits, measured against today's code: 56 functions longer than 20 body lines, 314 with more than 4 parameters, 1 file over 500 lines (section 10). Statement count, nesting and complexity were not measured.
- `AGENTS.md` rule 1 ("the only mutable static data lives in a system's composition root"): measured one mutable object in `systems/club`, `g_clubd` in `root/clubd/src/main.c`, and two in `lib/io` (section 11).
- Reactor `resv.tick` declares an array of three slices but `n_reads = 2`; the third (calendar) is not declared (section 6a).
- `cal_slice_t` has no equality assert (upper bound 256 KiB only), so its size is `unknown` in section 5.
- `utf8_sequence_length` (21 body lines) exists as a separate static copy in `people`, `calendar/cal`, `feedback/requests` and `staff/shifts` (section 10 list; found by name).
- The shared payload struct `textparts_part_t` is used by 20 event kinds in 8 modules; the 72-byte payload area is full for 108 of 240 types (section 2).

## Appendix A. Scripts

All scripts are Python 3 (standard library only), run from one scratch directory in the order of `run_all.sh`; `ROOT` in `inv.py` is the path of the worktree (shown here as `<worktree>`), outputs are JSON and Markdown fragments in a sibling directory. `assemble*.py` and `final.py` format the fragments into this file. They are reproduced in full.

### run_all.sh

```sh
set -e
cd "$(dirname "$0")"
python3 s01_modules.py > ../out/s01.txt
python3 s05_deps.py > ../out/s05.txt
python3 s09_libs.py > ../out/s09.txt
python3 s02_events.py > ../out/s02.txt
python3 s03_events_md.py > ../out/s03.txt
python3 s03_text.py > ../out/s03t.txt
python3 s04_fields_md.py > ../out/s04.txt
python3 s06_wiring_md.py > ../out/s06.txt
python3 s07_tools.py > ../out/s07.txt
python3 s08_adapters.py > ../out/s08.txt
python3 s10_limits.py > ../out/s10.txt
python3 s11_mutable.py > ../out/s11.txt
python3 s13_calls.py > ../out/s13.txt
python3 assemble.py; python3 assemble2.py; python3 assemble3.py; python3 assemble4.py
```

### inv.py

```python
import os, re, sys
ROOT = '<worktree>'
CLUB = ROOT + '/systems/club'
SYSTEM_OF = {}
for s, subs in {'Venue': ['calendar','people','reservations','staff','feedback'],
                'Money': ['money','bank','invoices','books','pos'],
                'Outside': ['icash','d1','viva'],
                'Front': ['access','notify','root'],
                'Base': ['base']}.items():
    for x in subs: SYSTEM_OF[x] = s

def read(p):
    with open(p, encoding='utf-8', errors='replace') as f: return f.read()

def blank(text):
    """Replace comments and the contents of string/char literals by spaces; keep newlines and length."""
    out = []; i = 0; n = len(text)
    while i < n:
        c = text[i]
        if c == '/' and i+1 < n and text[i+1] == '/':
            j = text.find('\n', i); j = n if j < 0 else j
            out.append(' '*(j-i)); i = j
        elif c == '/' and i+1 < n and text[i+1] == '*':
            j = text.find('*/', i+2); j = n if j < 0 else j+2
            out.append(re.sub(r'[^\n]', ' ', text[i:j])); i = j
        elif c == '"' or c == "'":
            q = c; j = i+1
            while j < n and text[j] != q:
                if text[j] == '\\': j += 1
                if j < n and text[j] == '\n': break
                j += 1
            j = min(j+1, n)
            out.append(q + ' '*(max(j-i-2,0)) + (q if j-i >= 2 else '')); i = j
        else:
            out.append(c); i += 1
    return ''.join(out)

def modules():
    res = []
    for sub in sorted(os.listdir(CLUB)):
        d = os.path.join(CLUB, sub)
        if not os.path.isdir(d): continue
        for m in sorted(os.listdir(d)):
            if os.path.isdir(os.path.join(d, m)): res.append((sub, m))
    return res

def files_of(dir_, tests):
    """.c/.h files under dir_, tests=True -> only under tests/, False -> not under tests/"""
    out = []
    for r, ds, fs in os.walk(dir_):
        rel = os.path.relpath(r, dir_)
        in_tests = rel == 'tests' or rel.startswith('tests/')
        if in_tests != tests: continue
        for f in sorted(fs):
            if f.endswith('.c') or f.endswith('.h'): out.append(os.path.join(r, f))
    return sorted(out)

def code_lines(path):
    t = blank(read(path))
    return sum(1 for l in t.split('\n') if l.strip())

def total_lines(path):
    return len(read(path).split('\n')) - (1 if read(path).endswith('\n') else 0)

def buck_targets(path):
    """Parse a BUCK file: list of dicts {rule, name, text}. Balanced-paren scan of top-level calls."""
    t = read(path); res = []
    for m in re.finditer(r'^([a-z_]+)\(', t, re.M):
        i = m.end(); depth = 1
        while i < len(t) and depth:
            if t[i] == '(': depth += 1
            elif t[i] == ')': depth -= 1
            i += 1
        body = t[m.end():i-1]
        nm = re.search(r'name\s*=\s*"([^"]+)"', body)
        res.append({'rule': m.group(1), 'name': nm.group(1) if nm else None, 'body': body})
    return res

def buck_list(body, key):
    m = re.search(r'\b' + key + r'\s*=\s*\[(.*?)\]', body, re.S)
    if not m: return []
    return re.findall(r'"([^"]+)"', m.group(1))
```

### consts.py

```python
from inv import *
import json

def all_c_files(tests=False):
    out = []
    for base in (ROOT + '/systems', ROOT + '/lib'):
        for r, ds, fs in os.walk(base):
            rel = os.path.relpath(r, base)
            in_tests = '/tests' in ('/' + rel + '/') or rel.endswith('tests')
            if in_tests != tests: continue
            for f in fs:
                if f.endswith(('.c', '.h')): out.append(os.path.join(r, f))
    return sorted(out)

def split_top(s, sep=','):
    parts = []; depth = 0; cur = []
    for ch in s:
        if ch in '({[': depth += 1
        elif ch in ')}]': depth -= 1
        if ch == sep and depth == 0:
            parts.append(''.join(cur)); cur = []
        else: cur.append(ch)
    if ''.join(cur).strip(): parts.append(''.join(cur))
    return parts

def match_brace(t, i):
    """t[i] == '{' -> index after matching '}'"""
    depth = 0
    while i < len(t):
        if t[i] == '{': depth += 1
        elif t[i] == '}':
            depth -= 1
            if depth == 0: return i + 1
        i += 1
    return len(t)

class Consts:
    def __init__(self):
        self.val = {}      # identifier -> int
        self.size = {}     # type name -> bytes (asserted)
        self.size_src = {} # type name -> file:line
        self.pending_enum = []  # (name, expr)
        self.pending_size = []  # (type, expr, file, line)
        self.enum_group = {}
        self.enum_where = {}
        self.fval = {}
        self.conflicts = []
        for f in all_c_files():
            raw = read(f); t = blank(raw)
            rel = os.path.relpath(f, ROOT)
            for m in re.finditer(r'\benum\b\s*(\w*)\s*\{', t):
                end = match_brace(t, m.end() - 1)
                body = t[m.end(): end - 1]
                prev = None
                for ent in split_top(body):
                    ent = ent.strip()
                    if not ent: continue
                    mm = re.match(r'(\w+)\s*(?:=\s*(.*))?$', ent, re.S)
                    if not mm: continue
                    nm, ex = mm.group(1), mm.group(2)
                    if ex is None: ex = f'({prev}) + 1' if prev else '0'
                    ex = ' '.join(ex.split())
                    self.pending_enum.append((nm, ex, rel, t.count('\n', 0, m.start()) + 1))
                    prev = nm
            for m in re.finditer(r'^[ \t]*#[ \t]*define[ \t]+(\w+)[ \t]+(.+)$', t, re.M):
                self.pending_enum.append((m.group(1), m.group(2).strip(), rel, t.count('\n', 0, m.start()) + 1))
            for m in re.finditer(r'_Static_assert\s*\(\s*sizeof\s*\(\s*([\w ]+?)\s*\)\s*==\s*([^,]+),', t):
                self.pending_size.append((m.group(1).strip(), ' '.join(m.group(2).split()), rel, t.count('\n', 0, m.start()) + 1))
        self.resolve()

    def ev(self, ex, rel=None):
        ex = re.sub(r'\(\s*(?:u?int\d+_t|size_t|unsigned|int|long)\s*\)', '', ex)
        ex = re.sub(r'\bU?INT\d+_C\(([^)]*)\)', r'\1', ex)
        ex = re.sub(r'\bUINT8_MAX\b', '255', ex); ex = re.sub(r'\bUINT16_MAX\b', '65535', ex); ex = re.sub(r'\bUINT32_MAX\b', '4294967295', ex)
        ex = re.sub(r'(\b\d+|0x[0-9a-fA-F]+)[uUlL]+\b', r'\1', ex)
        ex = re.sub(r'\bsizeof\s*\(\s*([\w ]+?)\s*\)', lambda m: str(self.size[m.group(1).strip()]) if m.group(1).strip() in self.size else 'UNRES', ex)
        ex = ex.replace('/', '//')
        bad = []
        def rep(m):
            w = m.group(0)
            if rel and (rel, w) in self.fval: return str(self.fval[(rel, w)])
            if w in self.val: return str(self.val[w])
            if w == 'UNRES': return w
            bad.append(w); return 'UNRES'
        ex2 = re.sub(r'\b[A-Za-z_]\w*\b', rep, ex)
        if bad or 'UNRES' in ex2: return None
        if not re.fullmatch(r'[\d\s+\-*/()<>&|^~x%a-fA-F]+', ex2): return None
        try: return int(eval(ex2, {}, {}))
        except Exception: return None

    def resolve(self):
        for _ in range(12):
            prog = False
            rest = []
            for nm, ex, rel, ln in self.pending_enum:
                if (rel, nm) in self.fval: continue
                v = self.ev(ex, rel)
                if v is None: rest.append((nm, ex, rel, ln))
                else:
                    self.fval[(rel, nm)] = v
                    if nm in self.val and self.val[nm] != v: self.conflicts.append((nm, self.val[nm], self.enum_where[nm], v, f'{rel}:{ln}'))
                    if nm not in self.val and rel.endswith('.h'):
                        self.val[nm] = v; self.enum_where[nm] = f'{rel}:{ln}'
                    prog = True
            self.pending_enum = rest
            rest = []
            for ty, ex, rel, ln in self.pending_size:
                if ty in self.size: continue
                v = self.ev(ex, rel)
                if v is None: rest.append((ty, ex, rel, ln))
                else:
                    self.size[ty] = v; self.size_src[ty] = f'{rel}:{ln}'; prog = True
            self.pending_size = rest
            if not prog: break

if __name__ == '__main__':
    c = Consts()
    print(len(c.val), len(c.size), 'unresolved enum', len(c.pending_enum), 'unresolved size', len(c.pending_size))
    for x in c.pending_size[:20]: print(x)
    for x in c.pending_enum[:20]: print(x)
    print('conflicts', len(c.conflicts), c.conflicts[:10])
    print(c.val.get('PEOPLE_ADDED'), hex(c.val.get('PEOPLE_ADDED')), c.size.get('people_slice_t'))
```

### structs.py

```python
from consts import *
def parse_structs():
    """returns dict typename -> dict(fields=[(ctype, name, arr)], file, line)"""
    res = {}
    for f in all_c_files():
        rel = os.path.relpath(f, ROOT)
        raw = read(f); t = blank(raw)
        for m in re.finditer(r'\btypedef\s+struct\s*\w*\s*\{', t):
            end = match_brace(t, m.end() - 1)
            mm = re.match(r'\s*(\w+)\s*;', t[end:])
            if not mm: continue
            body = t[m.end(): end - 1]
            fields = []
            for decl in split_top(body, ';'):
                d = ' '.join(decl.split())
                if not d: continue
                if '{' in d: fields.append(('<nested>', d[:40], None)); continue
                fm = re.match(r'(.*?)(\w+)((?:\s*\[[^\]]*\])*)$', d)
                if not fm: continue
                ctype = fm.group(1).strip()
                # multiple declarators: "uint8_t a, b" -> handle
                if ',' in d:
                    first, *others = split_top(d)
                    fm1 = re.match(r'(.*?)(\w+)((?:\s*\[[^\]]*\])*)$', first.strip())
                    if fm1:
                        ctype1 = fm1.group(1).strip()
                        fields.append((ctype1, fm1.group(2), fm1.group(3).strip() or None))
                        for o in others:
                            om = re.match(r'\s*(\**)\s*(\w+)((?:\s*\[[^\]]*\])*)$', o)
                            if om: fields.append((ctype1, om.group(2), om.group(3).strip() or None))
                    continue
                fields.append((ctype, fm.group(2), fm.group(3).strip() or None))
            res[mm.group(1)] = dict(fields=fields, file=rel, line=t.count('\n', 0, m.start()) + 1)
    return res
if __name__ == '__main__':
    import json, collections
    S = parse_structs()
    ev = json.load(open('../out/events.json'))
    pay = sorted(set(r['payload'] for r in ev))
    print(len(S), len(pay), [p for p in pay if p not in S])
    cnt = collections.Counter()
    for p in pay:
        if p in S:
            for c, n, a in S[p]['fields']: cnt[n] += 1
    print(sorted(cnt.items(), key=lambda x: -x[1]))
```

### cfun.py

```python
from inv import *

def prep(text):
    t = blank(text)
    # blank preprocessor lines (with continuations)
    lines = t.split('\n'); out = []; cont = False
    for l in lines:
        if cont or l.lstrip().startswith('#'):
            cont = l.rstrip().endswith('\\'); out.append(' ' * len(l))
        else: out.append(l)
    return '\n'.join(out)

def functions(path):
    """Function definitions at file scope. Returns list of dict(name, line, body_start, body_end, nparams, static, body)."""
    raw = read(path); t = prep(raw); n = len(t); res = []
    depth = 0; i = 0; stmt_start = 0
    line_of = lambda pos: t.count('\n', 0, pos) + 1
    while i < n:
        c = t[i]
        if c == '{' and depth == 0:
            sig = t[stmt_start:i]
            j = i; d = 0
            while j < n:
                if t[j] == '{': d += 1
                elif t[j] == '}':
                    d -= 1
                    if d == 0: break
                j += 1
            end = j
            s = ' '.join(sig.split())
            m = re.match(r'^(?:(?!typedef\b|struct\s*\w*\s*$|enum\b|union\b).)*?\b(\w+)\s*\(', s)
            is_fn = bool(m) and '=' not in s.split('(')[0] and s.rstrip().endswith(')') and not s.startswith('typedef')
            if is_fn:
                name = m.group(1)
                par = s[s.index('(', m.start(1)) + 1: s.rfind(')')]
                par = par.strip()
                if par in ('', 'void'): npar = 0
                else: npar = len(split_top(par))
                sig_first = stmt_start + (len(sig) - len(sig.lstrip()))
                res.append(dict(name=name, file=path, line=line_of(sig_first), open=line_of(i), close=line_of(end), nparams=npar,
                                static=bool(re.match(r'(?:\w+\s+)*static\b', s)), body=t[i+1:end], sig=s))
            i = end + 1
            # after a function body, statement restarts; after an initializer/struct, stmt continues to ';'
            if is_fn: stmt_start = i
            continue
        if c == '{': depth += 1
        elif c == '}': depth -= 1
        elif c == ';' and depth == 0: stmt_start = i + 1
        i += 1
    return res

def match_brace(t, i):
    depth = 0
    while i < len(t):
        if t[i] == '{': depth += 1
        elif t[i] == '}':
            depth -= 1
            if depth == 0: return i + 1
        i += 1
    return len(t)
def split_top(s, sep=','):
    parts = []; depth = 0; cur = []
    for ch in s:
        if ch in '({[': depth += 1
        elif ch in ')}]': depth -= 1
        if ch == sep and depth == 0: parts.append(''.join(cur)); cur = []
        else: cur.append(ch)
    if ''.join(cur).strip(): parts.append(''.join(cur))
    return parts

if __name__ == '__main__':
    import sys
    for f in functions(sys.argv[1]): print(f['name'], f['line'], f['open'], f['close'], f['nparams'], f['static'])
```

### wiring.py

```python
from structs import *
import json

def parse_rows(t, raw, start):
    """t[start] == '{' of an array initializer; returns list of (line_offset_index, fields[str]) for each top-level brace row"""
    end = match_brace(t, start)
    tb = t[start+1:end-1]; rb = raw[start+1:end-1]
    rows = []; i = 0
    while i < len(tb):
        if tb[i] == '{':
            j = match_brace(tb, i)
            rowc = tb[i+1:j-1]; rowr = rb[i+1:j-1]
            fields = split_top(rowc); pos = 0; out = []
            for fc in fields:
                out.append(' '.join(rowr[pos:pos+len(fc)].split())); pos += len(fc) + 1
            rows.append((start + 1 + i, out))
            i = j
        else: i += 1
    return rows

def named(fields, order):
    d = {}
    for k, f in enumerate(fields):
        m = re.match(r'\.(\w+)\s*=\s*(.*)$', f, re.S)
        if m: d[m.group(1)] = m.group(2).strip()
        elif k < len(order): d[order[k]] = f
    return d

FOLD_ORDER = ['slice', 'bytes', 'fn', 'in', 'n_in', 'name']
REACT_ORDER = ['fn', 'in', 'n_in', 'reads', 'n_reads', 'emits', 'n_emits', 'max_emit', 'rank', 'name']

def parse_wiring():
    C = Consts()
    arrays = {}  # (moddir, name) -> list[str]
    folds = []; reacts = []; mods = []
    for f in all_c_files():
        rel = os.path.relpath(f, ROOT)
        if not rel.startswith('systems/club/'): continue
        parts = rel.split('/'); moddir = '/'.join(parts[2:4])
        raw = read(f); t = blank(raw)
        for m in re.finditer(r'\bconst\s+(?:uint16_t|uint8_t)\s+(\w+)\s*\[\s*\w*\s*\]\s*=\s*\{', t):
            end = match_brace(t, m.end() - 1)
            items = [' '.join(x.split()) for x in split_top(t[m.end(): end - 1])]
            arrays[(moddir, m.group(1))] = [x for x in items if x]
        for m in re.finditer(r'\bclub_fold_t\s+(\w+)\s*\[\s*\w*\s*\]\s*=\s*\{', t):
            for off, fl in parse_rows(t, raw, m.end() - 1):
                d = named(fl, FOLD_ORDER); d.update(file=rel, line=t.count('\n', 0, off) + 1, moddir=moddir, table=m.group(1)); folds.append(d)
        for m in re.finditer(r'\bclub_reactor_t\s+(\w+)\s*\[\s*\w*\s*\]\s*=\s*\{', t):
            for off, fl in parse_rows(t, raw, m.end() - 1):
                d = named(fl, REACT_ORDER); d.update(file=rel, line=t.count('\n', 0, off) + 1, moddir=moddir, table=m.group(1)); reacts.append(d)
        for m in re.finditer(r'\bconst\s+club_module_t\s+(\w+)\s*=\s*\{', t):
            end = match_brace(t, m.end() - 1)
            mods.append(dict(file=rel, moddir=moddir, sym=m.group(1), body=' '.join(raw[m.end(): end - 1].split())))
    def arr(moddir, name):
        name = name.strip()
        if (moddir, name) in arrays: return arrays[(moddir, name)]
        c = [v for (md, n), v in arrays.items() if n == name]
        return c[0] if len(c) == 1 else None
    for r in folds + reacts:
        for k in ('in', 'reads', 'emits'):
            if k in r:
                a = arr(r['moddir'], r[k]); r[k + '_list'] = a
    return C, folds, reacts, mods, arrays

if __name__ == '__main__':
    C, folds, reacts, mods, arrays = parse_wiring()
    print(len(folds), len(reacts), len(mods))
    bad = [r for r in folds if r.get('in_list') is None] + [r for r in reacts if any(r.get(k) is not None and r.get(k + '_list') is None for k in ('in', 'reads', 'emits'))]
    print('unresolved', len(bad)); [print(b) for b in bad[:10]]
    for r in reacts[:3]: print(r)
    for r in folds[:3]: print(r)
```

### closure.py

```python
from wiring import *
import cfun
from cfun import prep
class ModuleIndex:
    def __init__(self, moddir):
        d = f'{CLUB}/{moddir}'
        self.srcs = files_of(d, False)
        self.funcs = {}; self.glob = {}; self.data = {}; self.dglob = {}
        for f in self.srcs:
            raw = read(f); b = prep(raw)
            for fn in cfun.functions(f):
                self.funcs[(f, fn['name'])] = fn
                if not fn['static']: self.glob[fn['name']] = (f, fn['name'])
            for mm in re.finditer(r'\b(static\s+)?const\s+[\w\s\*]+?\b(\w+)\s*(?:\[[^\]]*\])?\s*=\s*\{', b):
                end = match_brace(b, mm.end() - 1)
                self.data[(f, mm.group(2))] = b[mm.end():end]
                if not mm.group(1): self.dglob[mm.group(2)] = (f, mm.group(2))
    def resolve(self, f, i):
        for k in ((f, i),):
            if k in self.funcs or k in self.data: return k
        return self.glob.get(i) or self.dglob.get(i)
    def closure(self, name, file=None):
        start = self.glob.get(name) if file is None else self.resolve(file, name)
        if start is None:
            c = [k for k in self.funcs if k[1] == name]
            start = c[0] if c else None
        seen = set(); stack = [start]; bodies = []
        while stack:
            n = stack.pop()
            if n is None or n in seen: continue
            seen.add(n)
            txt = self.funcs[n]['body'] if n in self.funcs else self.data[n]
            bodies.append(txt)
            for i in set(re.findall(r'\b[A-Za-z_]\w*\b', txt)): stack.append(self.resolve(n[0], i))
        return seen, '\n'.join(bodies)
```

### s01_modules.py

```python
from inv import *
import json
rows = []
for sub, m in modules():
    d = f'{CLUB}/{sub}/{m}'
    src = files_of(d, False); tst = files_of(d, True)
    code = sum(code_lines(f) for f in src)
    tl = sum(code_lines(f) for f in tst)
    kinds = []
    alltext = ''.join(blank(read(f)) for f in src)
    if re.search(r'\bconst\s+club_module_t\s+\w+\s*=', alltext): kinds.append('event')
    if re.search(r'\bconst\s+club_toolset_t\s+\w+\s*=', alltext): kinds.append('tool')
    if re.search(r'\bconst\s+club_adapter_t\s+\w+\s*=', alltext): kinds.append('connector')
    if not kinds:
        if m.endswith('wire'): kinds.append('wire')
        elif not src: kinds.append('other:tests-only')
        else: kinds.append('other')
    tg = buck_targets(f'{d}/BUCK')
    nt = sum(1 for x in tg if x['rule'] == 'c_test'); nf = sum(1 for x in tg if x['rule'] == 'c_fuzz')
    rows.append(dict(sub=sub, mod=m, code=code, files=len(src), tests=tl, test_files=len(tst), c_test=nt, c_fuzz=nf, kinds=kinds,
                     rules=sorted(set(x['rule'] for x in tg))))
json.dump(rows, open('../out/modules.json', 'w'), indent=1)
for r in rows: print(r['sub'], r['mod'], r['code'], r['files'], r['tests'], r['c_test'], r['c_fuzz'], '+'.join(r['kinds']), r['rules'])
print(len(rows), sum(r['code'] for r in rows), sum(r['tests'] for r in rows))
```

### s02_events.py

```python
from consts import *
import json
C = Consts()
def owner_module(rel):
    p = rel.split('/')
    return p[2] + '/' + p[3]
rows = []
tables = []
for f in all_c_files():
    raw = read(f); t = blank(raw); rel = os.path.relpath(f, ROOT)
    if not rel.startswith('systems/club'): continue
    for m in re.finditer(r'\bev_type_t\s+(\w+)\s*\[\s*\w*\s*\]\s*=\s*\{', t):
        end = match_brace(t, m.end() - 1)
        body = raw[m.end(): end - 1]; tb = t[m.end(): end - 1]
        base_off = m.end()
        tables.append((rel, m.group(1)))
        # rows: top-level braces in body
        i = 0
        while i < len(tb):
            if tb[i] == '{':
                j = match_brace(tb, i)
                rowc = tb[i+1:j-1]; rowr = body[i+1:j-1]
                # split raw by commas outside parens/braces/strings
                fields = split_top(rowc)
                # recover string using positions
                pos = 0; flds_raw = []
                for fcl in fields:
                    flds_raw.append(rowr[pos:pos+len(fcl)]); pos += len(fcl) + 1
                flds = [' '.join(x.split()) for x in flds_raw]
                ln = t.count('\n', 0, m.end() + i) + 1
                rows.append(dict(file=rel, line=ln, table=m.group(1), const=flds[0], ver=flds[1], cls=flds[2], rank=flds[3], size_expr=flds[4], name=flds[5].strip('"'), nfields=len(flds)))
                i = j
            else: i += 1
bad = 0
for r in rows:
    r['id'] = C.val.get(r['const'])
    r['module'] = owner_module(r['file'])
    ms = re.fullmatch(r'sizeof\s*\(\s*([\w ]+?)\s*\)', r['size_expr'])
    if ms:
        r['payload'] = ms.group(1)
        r['bytes'] = C.size.get(r['payload']); r['assert'] = C.size_src.get(r['payload'])
    else:
        r['payload'] = r['size_expr']; r['bytes'] = C.ev(r['size_expr'], r['file']); r['assert'] = 'literal in row' if r['bytes'] is not None else None
    if r['id'] is None or r['nfields'] != 6: bad += 1
json.dump(rows, open('../out/events.json', 'w'), indent=1)
print(len(tables), 'tables', len(rows), 'rows', bad, 'bad', sum(1 for r in rows if r['bytes'] is None), 'unknown size')
import collections
print(collections.Counter(r['cls'] for r in rows))
for r in rows:
    if r['bytes'] is None or r['id'] is None: print(r['module'], r['const'], r['payload'], r['id'])
print(sorted(set((r['file'], r['table']) for r in rows)).__len__())
for t in tables: print(t)
```

### s03_events_md.py

```python
import json, collections
ev = json.load(open('../out/events.json'))
def short(p): return p.replace('systems/club/', '') if p else 'unknown'
out = []
out.append('| module | constant | id | name string | class | payload struct | bytes | pinned by |')
out.append('|---|---|---|---|---|---|---|---|')
for r in ev:
    cls = r['cls'].replace('EV_', '')
    out.append(f"| {r['module']} | {r['const']} | 0x{r['id']:04X} | {r['name']} | {cls} | {r['payload']} | {r['bytes'] if r['bytes'] is not None else 'unknown'} | {short(r['assert'])} |")
open('../out/events_rows.md', 'w').write('\n'.join(out) + '\n')
# totals
tot = collections.OrderedDict()
for r in ev:
    d = tot.setdefault(r['module'], collections.Counter()); d['n'] += 1; d[r['cls']] += 1; d['bytes'] += r['bytes'] or 0
    d['max'] = max(d['max'], r['bytes'] or 0)
o = ['| module | types | DURABLE | EPHEMERAL | SESSION | sum of payload bytes | largest payload |', '|---|---|---|---|---|---|---|']
for m, d in tot.items():
    o.append(f"| {m} | {d['n']} | {d['EV_DURABLE']} | {d['EV_EPHEMERAL']} | {d['EV_SESSION']} | {d['bytes']} | {d['max']} |")
T = collections.Counter(r['cls'] for r in ev)
o.append(f"| **all** | **{len(ev)}** | **{T['EV_DURABLE']}** | **{T['EV_EPHEMERAL']}** | **{T['EV_SESSION']}** | **{sum(r['bytes'] for r in ev)}** | **{max(r['bytes'] for r in ev)}** |")
open('../out/events_totals.md', 'w').write('\n'.join(o) + '\n')
h = collections.Counter(); hc = collections.defaultdict(collections.Counter)
for r in ev: h[r['bytes']] += 1; hc[r['bytes']][r['cls']] += 1
o = ['| payload bytes | event types | DURABLE | EPHEMERAL |', '|---|---|---|---|']
for b in sorted(h): o.append(f"| {b} | {h[b]} | {hc[b]['EV_DURABLE']} | {hc[b]['EV_EPHEMERAL']} |")
open('../out/events_hist.md', 'w').write('\n'.join(o) + '\n')
# bands
bands = [(0,8),(9,16),(17,32),(33,48),(49,64),(65,72)]
b = ['| band (bytes) | event types |','|---|---|']
for lo,hi in bands: b.append(f"| {lo}-{hi} | {sum(v for k,v in h.items() if lo<=k<=hi)} |")
open('../out/events_bands.md','w').write('\n'.join(b)+'\n')
print(T, sum(r['bytes'] for r in ev) / len(ev), collections.Counter(r['bytes'] for r in ev).most_common(8))
print(len(set(r['id'] for r in ev)))
print(open('../out/events_hist.md').read()); print(open('../out/events_bands.md').read())
```

### s03_text.py

```python
from consts import *
import json, math, collections
C = Consts(); ev = json.load(open('../out/events.json'))
SPEC = {
 'bank/payreq': ('PAYREQ', [('reason', 'PAYREQ_REASON_MAX')]),
 'books/bankbook': ('BANKBOOK', [('name', 'BANKBOOK_NAME_MAX'), ('reference', 'BANKBOOK_REFERENCE_MAX'), ('party_account', 'BANKBOOK_PARTY_ACCOUNT_MAX')]),
 'books/recon': ('RECON', [('note (match member)', 'RECON_NOTE_MAX'), ('dissolve reason', 'RECON_NOTE_MAX')]),
 'feedback/requests': ('REQUESTS', [('title', 'REQUESTS_TITLE_MAX'), ('body', 'REQUESTS_BODY_MAX'), ('comment', 'REQUESTS_COMMENT_MAX')]),
 'invoices/invoices': ('INVOICES', [('supplier', 'INVOICES_SUPPLIER_MAX'), ('eik', 'INVOICES_EIK_MAX'), ('vat_no', 'INVOICES_VAT_NO_MAX'), ('iban', 'INVOICES_IBAN_MAX'), ('bic', 'INVOICES_BIC_MAX'), ('number', 'INVOICES_NUMBER_MAX'), ('path', 'INVOICES_PATH_MAX'), ('drive_id', 'INVOICES_DRIVE_ID_MAX'), ('reader note', 'INVOICES_NOTE_MAX'), ('person note', 'INVOICES_NOTE_MAX')]),
 'money/ledger': ('LEDGER', [('entry note', 'LEDGER_NOTE_MAX'), ('count note', 'LEDGER_NOTE_MAX'), ('imported entry note', 'LEDGER_NOTE_MAX'), ('imported count note', 'LEDGER_NOTE_MAX')]),
 'notify/alerts': ('NOTIFY', [('note', 'NOTIFY_NOTE_MAX')]),
 'reservations/resv': ('RESV', [('name', 'RESV_NAME_MAX'), ('phone', 'RESV_PHONE_MAX'), ('email', 'RESV_EMAIL_MAX'), ('notes', 'RESV_NOTES_MAX'), ('cancel reason', 'RESV_CANCEL_REASON_MAX')]),
}
out = {}
for mod, (pfx, fields) in SPEC.items():
    d = f'{CLUB}/{mod}'
    kinds = [r['const'] for r in ev if r['module'] == mod and r['payload'] == 'textparts_part_t']
    consts = sorted(k for k in C.val if k.startswith(pfx + '_REJECT_'))
    sites = {}
    for k in consts:
        fs = set()
        for f in files_of(d, False):
            if f.endswith('.h'): continue
            if re.search(r'\b' + k + r'\b', blank(read(f))): fs.add(os.path.basename(f))
        sites[k] = sorted(fs)
    # classify
    split_only = [k for k, fs in sites.items() if fs and all(re.search(r'(react_text|react_note|react_reason|_text\.c|_texts)', x) for x in fs)]
    pool = [k for k in consts if re.search(r'(TEXTS_FULL|NOTES_FULL)$', k)]
    textish = [k for k in consts if re.search(r'(TEXT|NOTE)', k) and k not in split_only and k not in pool]
    fl = []
    for lab, c in fields:
        mx = C.val[c]; fl.append((lab, c, mx, math.ceil(mx / 52)))
    out[mod] = dict(kinds=kinds, fields=fl, sites={k: sites[k] for k in consts}, split_only=split_only, pool=pool, textish=textish)
    print(mod, kinds, [(a, b, c, e) for a, b, c, e in fl])
    print('   split-only:', split_only, '| pool:', pool, '| other text-ish:', textish)
    print('   sites', out[mod]['sites'])
json.dump(out, open('../out/text.json', 'w'), indent=1)
```

### s04_fields_md.py

```python
from structs import *
import cfun, json, collections
S = parse_structs(); ev = json.load(open('../out/events.json')); C = Consts()
TIME_SUFFIX = re.compile(r'(_utc|_ms|_us|_ns|_s|_day|_days|_night|_min|_minutes|_months|_at|_time|_date|_until|_since)$')
TIME_EXACT = {'night', 'day', 'at', 'since', 'until', 'time', 'date', 'when', 'minutes', 'deadline', 'expires', 'month'}
ID_RE = re.compile(r'(^|_)(by|author|caller|person|actor|user|who)$')
def flatten(tname, prefix='', seen=()):
    out = []
    if tname not in S or tname in seen: return out
    for ct, n, a in S[tname]['fields']:
        if ct in S: out += flatten(ct, prefix + n + '.', seen + (tname,))
        else: out.append((prefix + n, ct, a, tname))
    return out
groups = collections.OrderedDict()
for r in ev: groups.setdefault((r['module'], r['payload']), []).append(r['const'])
CALLER_RHS = re.compile(r'call->person|\bcaller\b|_caller\s*\(|call_\.person')
sites = []
for f in all_c_files():
    rel = os.path.relpath(f, ROOT)
    if not rel.startswith('systems/club'): continue
    fns = cfun.functions(f); raw = read(f); t = blank(raw)
    for m in re.finditer(r'([A-Za-z_][\w\.\->\[\]]*?)\s*=\s*([^;=]*);', t):
        lhs, rhs = m.group(1), m.group(2)
        if not CALLER_RHS.search(rhs): continue
        if '->' not in lhs and '.' not in lhs: continue
        line = t.count('\n', 0, m.start()) + 1
        parts = re.split(r'->|\.', lhs); leaf = parts[-1]
        T = None
        fn = next((x for x in fns if x['open'] <= line <= x['close']), None)
        if fn is not None:
            base = re.match(r'(\w+)', parts[0]).group(1)
            mt = re.search(r'\b(\w+_t)\s*\**\s*(?:const\s+)?\*?\s*\b' + base + r'\b', fn['sig'] + '\n' + fn['body'])
            cur = mt.group(1) if mt else None
            for p in parts[1:-1]:
                if cur is None or cur not in S: cur = None; break
                nx = [ct for ct, n, a in S[cur]['fields'] if n == re.sub(r'\[.*', '', p)]
                cur = nx[0] if nx else None
            T = cur
        sites.append(dict(file=rel, line=line, lhs=lhs, field=leaf, rhs=' '.join(rhs.split()), struct=T))
    for m in re.finditer(r'club_called_t\s+\w+\s*=\s*\{\s*([^,}]*person[^,}]*)', t):
        sites.append(dict(file=rel, line=t.count('\n', 0, m.start()) + 1, lhs='called.person', field='person', rhs=' '.join(m.group(1).split()) + ' (initializer)', struct='club_called_t'))
rows = []
for (mod, p), consts in groups.items():
    for name, ct, arr, cont in flatten(p):
        leaf = name.split('.')[-1]
        k = []
        if TIME_SUFFIX.search(leaf) or leaf in TIME_EXACT: k.append('time')
        if ID_RE.search(leaf): k.append('identity')
        for kind in k:
            e = dict(kind=kind, module=mod, payload=p, field=name, ctype=ct, container=cont, events=consts, leaf=leaf)
            if kind == 'identity':
                e['sites'] = [f"{s['file'].replace('systems/club/','')}:{s['line']}" for s in sites if s['field'] == leaf and s['struct'] == cont]
            rows.append(e)
json.dump(dict(rows=rows, sites=sites), open('../out/fields.json', 'w'), indent=1)
print(len(rows), collections.Counter(r['kind'] for r in rows), len(sites), 'unresolved sites', [ (s['file'], s['line'], s['lhs']) for s in sites if s['struct'] is None])
for r in rows:
    if r['kind'] == 'identity': print(r['module'], r['container'], r['field'], r['sites'])
```

### s05_deps.py

```python
from inv import *
import json, collections
mods = {}  # 'sub/mod' -> {'club': set, 'lib': set, 'club_test': set, 'lib_test': set}
def lab(t):
    m = re.match(r'//(systems/club/(\w+)/(\w+)|lib/(\w+)/(\w+)):', t)
    if not m: return None
    if m.group(2): return ('club', f'{m.group(2)}/{m.group(3)}')
    return ('lib', f'{m.group(4)}/{m.group(5)}')
for sub, m in modules():
    key = f'{sub}/{m}'; d = dict(club=set(), lib=set(), club_test=set(), lib_test=set(), rules=[], unknown=[])
    for t in buck_targets(f'{CLUB}/{sub}/{m}/BUCK'):
        lst = buck_list(t['body'], 'deps') + buck_list(t['body'], 'exported_deps')
        test = t['rule'] in ('c_test', 'c_fuzz')
        for x in lst:
            if x.startswith(':'): continue
            l = lab(x)
            if l is None: d['unknown'].append(x); continue
            kind, name = l
            if name == key and kind == 'club': continue
            d[kind + ('_test' if test else '')].add(name)
    mods[key] = d
json.dump({k: {kk: sorted(vv) if isinstance(vv, set) else vv for kk, vv in v.items()} for k, v in mods.items()}, open('../out/deps.json', 'w'), indent=1)
unk = collections.Counter(x for d in mods.values() for x in d['unknown'])
print(unk)
print(sum(len(d['club']) for d in mods.values()), 'club->club library deps')
# libs used
libs = collections.defaultdict(set)
for k, d in mods.items():
    for l in d['lib']: libs[l].add(k)
print(len(libs))
```

### s06_wiring_md.py

```python
from wiring import *
import json, collections
C, folds, reacts, mods, arrays = parse_wiring()
def short(p): return p.replace('systems/club/', '')
def count(r, nk, lk):
    lst = r.get(lk) or []
    ex = r.get(nk)
    if ex is None: return lst, None
    v = C.ev(ex, r['file'])
    if v is None:
        m = re.match(r'sizeof\s+(\w+)\s*/\s*sizeof\s+\1\s*\[\s*0\s*\]$', ex.strip()) or re.match(r'sizeof\s*\(\s*(\w+)\s*\)\s*/\s*sizeof\s*\(\s*\1\s*\[\s*0\s*\]\s*\)$', ex.strip())
        if m: return lst, len(lst)
        return lst, None
    return lst[:v], v
# slice owners
slice_owner = {}
rows_s = []
bad_n = []
for f in folds:
    ins, n = count(f, 'n_in', 'in_list')
    if n is not None and n != len(f['in_list']): bad_n.append(('fold', f['name'], n, len(f['in_list'])))
    sid = C.ev(f['slice'], f['file'])
    tn = re.match(r'sizeof\s*\(\s*(\w+)\s*\)', f['bytes'])
    ty = tn.group(1) if tn else f['bytes']
    size = C.size.get(ty) if tn else C.ev(f['bytes'], f['file'])
    f.update(sid=sid, ty=ty, size=size, ins=ins)
    slice_owner[sid] = f
    rows_s.append(f)
for r in reacts:
    for nk, lk, k in (('n_in', 'in_list', 'ins'), ('n_reads', 'reads_list', 'rds'), ('n_emits', 'emits_list', 'ems')):
        l, n = count(r, nk, lk); r[k] = l
        if n is not None and n != len(r[lk]): bad_n.append(('react', r['name'], nk, n, len(r[lk])))
print('count mismatches', bad_n)
out = ['| module | slice constant | id | struct | bytes | fold function | consumes (event kinds) |', '|---|---|---|---|---|---|---|']
for f in sorted(rows_s, key=lambda x: (x['sid'] if x['sid'] is not None else 999)):
    out.append(f"| {f['moddir']} | {f['slice']} | {f['sid']} | {f['ty']} | {f['size'] if f['size'] is not None else 'unknown (asserted only as at most 262144; a test pins 95312)'} | {f['fn']} | {len(f['ins'])}: {' '.join(f['ins'])} |")
tot = sum(f['size'] or 0 for f in rows_s)
out.append(f"| **total** | **{len(rows_s)} slices** | | | **{tot}** | | **{sum(len(f['ins']) for f in rows_s)} (fold, event kind) pairs** |")
open('../out/slices.md', 'w').write('\n'.join(out) + '\n')
print(len(rows_s), tot, [(f['slice'], f['size']) for f in rows_s if f['size'] is None])
# reactors / reads
ro = ['| module | reactor function | rank | in | emits | max_emit | reads (slice, owner module) | foreign reads |', '|---|---|---|---|---|---|---|---|']
cross = []
for r in reacts:
    rd = []; foreign = []
    for s in r['rds']:
        sidv = C.ev(s, r['file'])
        own = slice_owner.get(sidv)
        ow = own['moddir'] if own else 'unknown'
        rd.append(f'{s}={sidv}[{ow}]')
        if ow != r['moddir']: foreign.append(f'{s}[{ow}]'); cross.append((r['moddir'], ow, s, r['fn']))
    r['foreign'] = foreign
    me = C.ev(r['max_emit'], r['file'])
    ro.append(f"| {r['moddir']} | {r['fn']} | {r['rank']} | {len(r['ins'])} | {len(r['ems'])} | {me} | {', '.join(rd)} | {len(foreign)} |")
open('../out/reactors.md', 'w').write('\n'.join(ro) + '\n')
json.dump(dict(folds=[{k: v for k, v in f.items() if k not in ('in',)} for f in folds], reacts=[{k: v for k, v in r.items()} for r in reacts], cross=cross), open('../out/wiring.json', 'w'), indent=1, default=str)
print(len(reacts), 'reactors;', len(cross), 'foreign slice reads;', sum(len(r['rds']) for r in reacts), 'reads total')
# pair counts of foreign reads by owner system
import inv
def sysof(md): return inv.SYSTEM_OF.get(md.split('/')[0], '?')
pc = collections.Counter((sysof(a), sysof(b)) for a, b, s, f in cross)
print(pc)
# reads edges by module pair
mp = collections.Counter((a, b) for a, b, s, f in cross)
for (a, b), n in sorted(mp.items()): print(a, '->', b, n)
```

### s07_tools.py

```python
from wiring import *
import cfun, json, collections
from cfun import prep
C = Consts(); ev = json.load(open('../out/events.json')); wj = json.load(open('../out/wiring.json'))
EVC = {r['const']: r for r in ev}
ins = set(); ems = set()
for r in wj['reacts']:
    ins |= set(r['ins']); ems |= set(r['ems'])
COMMANDS = {c for c in EVC if c in ins and c not in ems}
SLICECONST = {f['slice'] for f in wj['folds']} | {'SHIFTS_SLICE'}
# --- registry
reg_path = f'{CLUB}/root/app/src/registry.c'
raw = read(reg_path); t = blank(raw)
actions = {}
for m in re.finditer(r'\bmcp_action_t\s+(\w+)\s*\[\s*\]\s*=\s*\{', t):
    rows = parse_rows(t, raw, m.end() - 1)
    lst = []
    for off, fl in rows:
        strs = [re.findall(r'"((?:[^"\\]|\\.)*)"', x) for x in fl]
        lst.append(dict(action=strs[0][0], summary=''.join(strs[1]), tool=strs[2][0], line=t.count('\n', 0, off) + 1))
    actions[m.group(1)] = lst
families = []
m = re.search(r'\bmcp_family_t\s+k_families\s*\[\s*\]\s*=\s*\{', t)
for off, fl in parse_rows(t, raw, m.end() - 1):
    name = re.findall(r'"([^"]*)"', fl[0])[0]
    families.append(dict(family=name, array=fl[3].strip(), line=t.count('\n', 0, off) + 1))
# --- tool modules
tm = {}   # tool name -> dict
toolsets = {}
for sub, mod in modules():
    d = f'{CLUB}/{sub}/{mod}'
    srcs = files_of(d, False)
    texts = {f: (read(f), prep(read(f))) for f in srcs}
    if not any(re.search(r'\bconst\s+club_toolset_t\s+\w+\s*=', b) for r, b in texts.values()): continue
    key = f'{sub}/{mod}'
    # string constants
    strs = {}
    for f, (r_, b_) in texts.items():
        for mm in re.finditer(r'\bchar\s+(\w+)\s*\[\s*\]\s*=\s*((?:"(?:[^"\\]|\\.)*"\s*)+);', r_):
            strs[mm.group(1)] = ''.join(re.findall(r'"((?:[^"\\]|\\.)*)"', mm.group(2)))
    # functions and data initializers; statics are visible in their own file only
    funcs = {}      # (file, name) -> fn dict
    glob = {}       # name -> (file, name) for non-static functions
    for f in srcs:
        for fn in cfun.functions(f):
            funcs[(f, fn['name'])] = fn
            if not fn['static']: glob[fn['name']] = (f, fn['name'])
    datarefs = {}
    dglob = {}
    for f, (r_, b_) in texts.items():
        for mm in re.finditer(r'\b(static\s+)?const\s+[\w\s\*]+?\b(\w+)\s*(?:\[[^\]]*\])?\s*=\s*\{', b_):
            end = match_brace(b_, mm.end() - 1)
            datarefs[(f, mm.group(2))] = set(re.findall(r'\b[A-Za-z_]\w*\b', b_[mm.end():end]))
            if not mm.group(1): dglob[mm.group(2)] = (f, mm.group(2))
    def resolve(f, i):
        if (f, i) in funcs or (f, i) in datarefs: return (f, i)
        if i in glob: return glob[i]
        if i in dglob: return dglob[i]
        return None
    rows = []
    tsname = None
    for f, (r_, b_) in texts.items():
        mm = re.search(r'\bconst\s+club_toolset_t\s+\w+\s*=\s*\{', b_)
        if mm:
            end = match_brace(b_, mm.end() - 1); flds = split_top(b_[mm.end(): end - 1])
            nm_ = [x.strip() for x in flds]
            tsname = re.sub(r'^\.tools\s*=\s*', '', nm_[1]) if len(nm_) > 1 else None
            bindfn = re.sub(r'^\.bind\s*=\s*', '', nm_[4]) if len(nm_) > 4 else None
            bindfile = f
    for f, (r_, b_) in texts.items():
        for mm in re.finditer(r'\bmcp_tool_t\s+(\w+)\s*\[\s*\w*\s*\]\s*=\s*\{', b_):
            if mm.group(1) != tsname: continue
            for off, fl in parse_rows(b_, r_, mm.end() - 1):
                d_ = named(fl, ['name', 'title', 'description', 'input_schema', 'call', 'flags'])
                nm = d_['name']; lit = re.match(r'\{\s*"((?:[^"\\]|\\.)*)"', nm)
                if lit: tname = lit.group(1)
                else:
                    v = re.match(r'\{\s*(\w+)', nm); tname = strs.get(v.group(1), '?' + v.group(1)) if v else '?'
                rows.append(dict(tool=tname, fn=d_['call'].strip(), flags=d_['flags'].strip(), file=os.path.relpath(f, ROOT), line=b_.count('\n', 0, off) + 1, module=key, _file=f))
    def closure(f0, start):
        seen = set(); stack = [resolve(f0, start)]; bodies = []
        while stack:
            n = stack.pop()
            if n is None or n in seen: continue
            seen.add(n)
            if n in funcs:
                fn = funcs[n]; bodies.append(fn['body'])
                for i in set(re.findall(r'\b[A-Za-z_]\w*\b', fn['body'])): stack.append(resolve(n[0], i))
            else:
                bodies.append(' '.join(datarefs[n]))
                for i in datarefs[n]: stack.append(resolve(n[0], i))
        return seen, bodies
    toolsets[key] = dict(file=None, rows=rows)
    bseen, bbodies = closure(bindfile, bindfn)
    bidents = set(re.findall(r'\b[A-Za-z_]\w*\b', '\n'.join(bbodies)))
    bind_slices = sorted(i for i in bidents if i in SLICECONST)
    for r in rows:
        seen, bodies = closure(r['_file'], r['fn'])
        body = '\n'.join(bodies)
        idents = set(re.findall(r'\b[A-Za-z_]\w*\b', body))
        r['funcs_reached'] = len([x for x in seen if x in funcs])
        r['submit'] = bool(re.search(r'\bclub_submit\s*\(|\bsink\.submit\b|->submit\s*\(', body))
        r['own_cmds'] = sorted(i for i in idents if i in COMMANDS)
        r['make_calls'] = sorted(set(re.findall(r'\b(\w+_make_\w+)\s*\(', body)))
        r['slices'] = sorted(i for i in idents if i in SLICECONST)
        r['_idents'] = idents; del r['_file']; r['bind_slices'] = bind_slices
    tm[key] = rows
# make function -> commands (across modules)
makecmd = {}
for sub, mod in modules():
    for f in files_of(f'{CLUB}/{sub}/{mod}', False):
        for fn in cfun.functions(f):
            if '_make_' in fn['name']:
                ids = set(re.findall(r'\b[A-Za-z_]\w*\b', fn['body']))
                makecmd.setdefault(fn['name'], set()).update(i for i in ids if i in COMMANDS)
for key, rows in tm.items():
    for r in rows:
        cm = set(r['own_cmds'])
        for mk in r['make_calls']: cm |= makecmd.get(mk, set())
        r['commands'] = sorted(cm)
        del r['_idents']
# join actions to tools
by_tool = {}
for key, rows in tm.items():
    for r in rows: by_tool.setdefault(r['tool'], []).append(r)
out = []
fam_tot = collections.OrderedDict()
tool_to_actions = collections.defaultdict(list)
for fam in families:
    for a in actions[fam['array']]:
        trs = by_tool.get(a['tool'], [])
        tool_to_actions[a['tool']].append((fam['family'], a['action']))
        tr = trs[0] if trs else None
        out.append(dict(family=fam['family'], action=a['action'], tool=a['tool'], reg_line=a['line'], module=tr['module'] if tr else None, fn=tr['fn'] if tr else None,
                        flags=tr['flags'] if tr else None, writes=(tr['submit'] or bool(tr['commands'])) if tr else None, submit=tr['submit'] if tr else None,
                        commands=tr['commands'] if tr else [], slices=tr['slices'] if tr else [], bind_slices=tr['bind_slices'] if tr else [], file=tr['file'] if tr else None, line=tr['line'] if tr else None, n_found=len(trs)))
json.dump(dict(actions=out, families=families, toolsets={k: v['rows'] if isinstance(v, dict) else v for k, v in toolsets.items()}, makecmd={k: sorted(v) for k, v in makecmd.items()}), open('../out/tools.json', 'w'), indent=1)
print(len(families), 'families', len(out), 'actions', sum(len(v) for v in tm.values()), 'tool rows in', len(tm), 'toolsets')
print('actions without tool', [o for o in out if o['module'] is None])
print('tools not reached by an action', [r['tool'] for rows in tm.values() for r in rows if r['tool'] not in tool_to_actions])
print('dups', [(k, len(v)) for k, v in by_tool.items() if len(v) > 1])
for o in out[:12]: print(o['family'], o['action'], o['tool'], o['fn'], o['flags'], o['writes'], o['submit'], o['commands'], o['slices'])
```

### s08_adapters.py

```python
from closure import *
import json
C = Consts(); ev = json.load(open('../out/events.json')); wj = json.load(open('../out/wiring.json')); tj = json.load(open('../out/tools.json'))
EVC = {r['const']: r for r in ev}
ins = set(); ems = set()
for r in wj['reacts']: ins |= set(r['ins']); ems |= set(r['ems'])
COMMANDS = {c for c in EVC if c in ins and c not in ems}
makecmd = {k: set(v) for k, v in tj['makecmd'].items()}
res = []
for sub, mod in modules():
    d = f'{CLUB}/{sub}/{mod}'
    for f in files_of(d, False):
        raw = read(f); t = blank(raw)
        for m in re.finditer(r'\bconst\s+club_adapter_t\s+(\w+)\s*=\s*\{', t):
            end = match_brace(t, m.end() - 1); fl = split_top(t[m.end(): end - 1]); rawf = raw[m.end(): end - 1]
            pos = 0; flds = []
            for fc in fl: flds.append(' '.join(rawf[pos:pos+len(fc)].split())); pos += len(fc) + 1
            dd = named(flds, ['name', 'id', 'sync_slice', 'session_bytes', 'build', 'parse', 'status'])
            ss = re.match(r'sizeof\s*\(\s*(\w+)\s*\)', dd['session_bytes']).group(1)
            res.append(dict(sym=m.group(1), module=f'{sub}/{mod}', file=os.path.relpath(f, ROOT), name=dd['name'].strip('"'), id=dd['id'], idv=C.ev(dd['id'], f), sync_slice=dd['sync_slice'],
                            session=ss, session_bytes=C.size.get(ss), build=dd['build'], parse=dd['parse'], status=dd['status']))
# wire module of each adapter: module owning parse function definition
alldefs = {}
for sub, mod in modules():
    mi = ModuleIndex(f'{sub}/{mod}')
    for (f, n), fn in mi.funcs.items():
        if not fn['static']: alldefs.setdefault(n, []).append(f'{sub}/{mod}')
for a in res:
    wm = alldefs[a['parse']][0]; a['wire_module'] = wm
    mi = ModuleIndex(wm)
    seen, body = mi.closure(a['parse'])
    idents = set(re.findall(r'\b[A-Za-z_]\w*\b', body))
    cm = {i for i in idents if i in COMMANDS}
    for mk in set(re.findall(r'\b(\w+_make_\w+)\s*\(', body)): cm |= makecmd.get(mk, set())
    a['parse_commands'] = sorted(cm)
    seen_b, body_b = mi.closure(a['build'])
    a['build_idents'] = sorted(i for i in set(re.findall(r'\b[A-Za-z_]\w*\b', body_b)) if re.match(r'[A-Z0-9]+_OP_', i))
    # ops: enum constants named *_OP_* in wire module header, excluding NONE
    pre = re.match(r'([A-Z0-9]+)_', a['build_idents'][0]).group(1) if a['build_idents'] else None
    hdr = [k for k in C.val if re.match(r'(ICASH|D1|VIVA|KEYWIRE)_OP_', k) and C.enum_where[k].startswith(f'systems/club/{wm}/')]
    a['ops'] = sorted(((k, C.val[k]) for k in hdr if not k.endswith(('_NONE', '_FIRST', '_LAST'))), key=lambda x: x[1])
    # which events the wire module itself defines
    a['events_defined'] = sorted({r['const'] for r in ev if r['module'] in (wm, a['module'])})
json.dump(res, open('../out/adapters.json', 'w'), indent=1)
for a in res: print(a['sym'], a['module'], a['wire_module'], a['session'], a['session_bytes'], a['ops'], a['parse_commands'], a['build_idents'])
```

### s09_libs.py

```python
from inv import *
import json, collections
deps = json.load(open('../out/deps.json'))
libs = {}
for tier in sorted(os.listdir(ROOT + '/lib')):
    for m in sorted(os.listdir(f'{ROOT}/lib/{tier}')):
        d = f'{ROOT}/lib/{tier}/{m}'
        if not os.path.isdir(d): continue
        key = f'{tier}/{m}'
        src = files_of(d, False); tst = files_of(d, True)
        tg = buck_targets(f'{d}/BUCK') if os.path.exists(f'{d}/BUCK') else []
        ld = set(); ldt = set(); sysd = set()
        for t in tg:
            for x in buck_list(t['body'], 'deps') + buck_list(t['body'], 'exported_deps'):
                mm = re.match(r'//lib/(\w+)/(\w+):', x)
                if mm and f'{mm.group(1)}/{mm.group(2)}' != key: (ldt if t['rule'] in ('c_test', 'c_fuzz') else ld).add(f'{mm.group(1)}/{mm.group(2)}')
                if x.startswith('//systems'): sysd.add(x)
        libs[key] = dict(tier=tier, code=sum(code_lines(f) for f in src), files=len(src), tests=sum(code_lines(f) for f in tst),
                         c_test=sum(1 for t in tg if t['rule'] == 'c_test'), c_fuzz=sum(1 for t in tg if t['rule'] == 'c_fuzz'),
                         lib_deps=sorted(ld), lib_deps_test=sorted(ldt), sys_deps=sorted(sysd), rules=sorted(set(t['rule'] for t in tg)))
users = collections.defaultdict(set); users_t = collections.defaultdict(set)
for k, d in deps.items():
    for l in d['lib']: users[l].add(k)
    for l in d['lib_test']: users_t[l].add(k)
# transitive closure over lib->lib deps
def closure(l, seen=None):
    seen = set() if seen is None else seen
    for x in libs[l]['lib_deps']:
        if x not in seen: seen.add(x); closure(x, seen)
    return seen
trans = collections.defaultdict(set)
for k, d in deps.items():
    for l in d['lib']:
        trans[l].add(k)
        for x in closure(l): trans[x].add(k)
used_by_lib = collections.defaultdict(set)
for l, v in libs.items():
    for x in v['lib_deps']: used_by_lib[x].add(l)
for l, v in libs.items():
    v['direct_users'] = sorted(users[l]); v['test_only_users'] = sorted(users_t[l] - users[l]); v['trans_users'] = sorted(trans[l] - users[l]); v['used_by_libs'] = sorted(used_by_lib[l])
json.dump(libs, open('../out/libs.json', 'w'), indent=1)
print(len(libs))
for l, v in libs.items():
    flag = '' if v['direct_users'] else ('TRANS' if v['trans_users'] else 'NONE')
    print(l, v['code'], v['tests'], len(v['direct_users']), len(v['trans_users']), flag, v['sys_deps'])
```

### s10_limits.py

```python
from inv import *
import cfun, json, collections
def nonblank_body(fn):
    return sum(1 for l in fn['body'].split('\n')[1:-0 or None] if l.strip()) if fn['body'] else 0
rows = []
for sub, m in modules():
    d = f'{CLUB}/{sub}/{m}'
    st = dict(sub=sub, mod=m, funcs=0, over20=0, over20_nb=0, over30=0, params5=0, files=0, files500=0, maxfn=('', 0), long_lines=0, defines_fnlike=0, maxlines_file=('', 0))
    longlist = []; parlist = []
    for f in files_of(d, False):
        st['files'] += 1
        n = total_lines(f)
        if n > 500: st['files500'] += 1
        if n > st['maxlines_file'][1]: st['maxlines_file'] = (os.path.relpath(f, d), n)
        raw = read(f)
        st['long_lines'] += sum(1 for l in raw.split('\n') if len(l) > 160)
        st['defines_fnlike'] += len(re.findall(r'^\s*#\s*define\s+\w+\(', raw, re.M))
        for fn in cfun.functions(f):
            st['funcs'] += 1
            L = max(fn['close'] - fn['open'] - 1, 0)
            body_lines = fn['body'].split('\n')
            nb = sum(1 for l in body_lines if l.strip())
            if L > 20: st['over20'] += 1; longlist.append((fn['name'], os.path.relpath(f, ROOT), fn['line'], L))
            if nb > 20: st['over20_nb'] += 1
            if L > 30: st['over30'] += 1
            if fn['nparams'] > 4: st['params5'] += 1; parlist.append((fn['name'], os.path.relpath(f, ROOT), fn['line'], fn['nparams']))
            if L > st['maxfn'][1]: st['maxfn'] = (fn['name'], L)
    st['long'] = longlist; st['par'] = parlist
    rows.append(st)
json.dump(rows, open('../out/limits.json', 'w'), indent=1)
tot = collections.defaultdict(lambda: collections.Counter())
for r in rows:
    for k in ('funcs', 'over20', 'over20_nb', 'over30', 'params5', 'files', 'files500', 'long_lines', 'defines_fnlike'): tot[r['sub']][k] += r[k]
for s, c in tot.items(): print(s, dict(c))
print({k: sum(c[k] for c in tot.values()) for k in ('funcs', 'over20', 'over20_nb', 'over30', 'params5', 'files', 'files500', 'long_lines', 'defines_fnlike')})
```

### s11_mutable.py

```python
from inv import *
import cfun, json, collections
from cfun import prep, match_brace, split_top
def analyze(path):
    raw = read(path); t = prep(raw); n = len(t); i = 0; buf = []; start = 0
    res = []
    line_of = lambda p: t.count('\n', 0, p) + 1
    def flush(end_pos):
        nonlocal buf
        st = ''.join(buf)
        s = ' '.join(st.split())
        if s: judge(s, start_pos[0], line_of(start_pos[0]))
        buf = []
    start_pos = [0]
    def judge(s, pos, line):
        if s.startswith(('typedef', '_Static_assert', 'extern')) and '=' not in s.split('{')[0]:
            if s.startswith('extern') and '=' in s: pass
            else: return
        head = s.split('=')[0] if '=' in s else s
        head = head.split('{')[0] if '{' in head else head
        if re.match(r'^(?:static\s+)?(?:const\s+)?(?:struct|union|enum)\s*\w*\s*\{?\s*\}?\s*$', s.replace('{ }', '').strip()) or re.match(r'^(?:struct|union|enum)\s*\w*\s*\{\s*\}$', s): return
        fp = re.search(r'\(\s*\*\s*(const\s+)?(\w+)\s*\)\s*\(', head)
        if fp and '(' in head[:fp.start()]: fp = None
        if '(' in head and not fp: return   # function prototype / declaration
        if fp:
            name = fp.group(2); const = bool(fp.group(1))
        else:
            h = re.sub(r'\[[^\]]*\]', '', head).strip()
            m = re.search(r'(\w+)\s*$', h)
            if not m: return
            name = m.group(1)
            ty = h[:m.start()]
            if '*' in ty: const = 'const' in ty.rsplit('*', 1)[1]
            else: const = bool(re.search(r'\bconst\b', ty))
        if const: return
        if re.search(r'\bconst\b', head) and '*' not in head: return
        res.append(dict(file=os.path.relpath(path, ROOT), line=line, name=name, decl=s[:110], static=bool(re.match(r'(?:\w+\s+)*static\b', s)), kind='file-scope'))
    depth = 0
    while i < n:
        c = t[i]
        if not c.isspace() and not ''.join(buf).strip(): start_pos[0] = i
        if c == '{':
            sig = ' '.join(''.join(buf).split())
            end = match_brace(t, i)
            is_fn = sig.endswith(')') and '=' not in sig and not sig.startswith('typedef') and re.search(r'\w\s*\(', sig)
            if is_fn:
                body = t[i+1:end-1]
                for mm in re.finditer(r'\bstatic\b(?!\s*_assert)([^;{]*?)(?:=|;)', body):
                    decl = ' '.join(mm.group(0).split())
                    h = decl.rstrip(';').split('=')[0]
                    hh = re.sub(r'\[[^\]]*\]', '', h).strip()
                    m2 = re.search(r'(\w+)\s*$', hh)
                    if not m2: continue
                    ty = hh[:m2.start()]
                    const = ('const' in ty.rsplit('*', 1)[1]) if '*' in ty else bool(re.search(r'\bconst\b', ty))
                    if const: continue
                    ln = line_of(i) + body.count('\n', 0, mm.start())
                    fnm = re.search(r'(\w+)\s*\(', sig); 
                    res.append(dict(file=os.path.relpath(path, ROOT), line=ln, name=m2.group(1), decl=decl[:110], static=True, kind='function-local static in ' + (fnm.group(1) if fnm else '?')))
                buf = []; i = end; continue
            buf.append('{}'); i = end; continue
        if c == ';':
            flush(i); i += 1; continue
        buf.append(c); i += 1
    return res
rows = []
for base, label in ((CLUB, 'systems/club'), (ROOT + '/lib', 'lib')):
    for r, ds, fs in os.walk(base):
        rel = os.path.relpath(r, base)
        if rel == 'tests' or '/tests' in '/' + rel + '/' or rel.startswith('tests'): continue
        for f in sorted(fs):
            if f.endswith(('.c', '.h')):
                for x in analyze(os.path.join(r, f)): x['area'] = label; rows.append(x)
json.dump(rows, open('../out/mutable.json', 'w'), indent=1)
print(len(rows), collections.Counter((x['area'], x['kind'].split(' in')[0]) for x in rows))
for x in rows[:40]: print(x['file'], x['line'], x['kind'], x['decl'])
```

### s13_calls.py

```python
from cfun import *
import json, collections
KW = {'if','while','for','switch','return','sizeof','_Static_assert','offsetof','defined','typeof','alignof','_Alignof'}
def header_funcs(path):
    t = prep(read(path))
    # drop brace bodies (struct/enum/inline function bodies) by replacing with ';'-less blank
    out = []; i = 0; n = len(t); depth = 0; cur = []
    res = {}
    inline_defs = {f['name'] for f in functions(path)}
    for name in inline_defs: res[name] = 'defined'
    # statements at depth 0 not inside braces
    buf = []; d = 0
    for ch in t:
        if ch == '{': d += 1
        elif ch == '}':
            d -= 1
            if d == 0: buf = []  # discard what preceded a body block
            continue
        if d == 0:
            if ch == ';':
                st = ' '.join(''.join(buf).split()); buf = []
                if st and not st.startswith(('typedef', '_Static_assert', 'enum', 'struct ')):
                    m = re.match(r'^(?:[\w\s\*]+?)\b(\w+)\s*\(', st)
                    if m and m.group(1) not in KW and '(*' not in st.split(m.group(1))[0]:
                        res.setdefault(m.group(1), 'declared')
            else: buf.append(ch)
    return res
pub = {}   # module -> {fn: kind}
for sub, m in modules():
    d = f'{CLUB}/{sub}/{m}'
    fs = {}
    for f in sorted(os.listdir(d)):
        if f.endswith('.h'): fs.update(header_funcs(f'{d}/{f}'))
    pub[f'{sub}/{m}'] = fs
owner = collections.defaultdict(list)
for k, fs in pub.items():
    for fn in fs: owner[fn].append(k)
coll = {fn: v for fn, v in owner.items() if len(v) > 1}
print('public functions', sum(len(v) for v in pub.values()), 'collisions', coll)
calls = collections.defaultdict(lambda: collections.Counter())   # (A,B) -> Counter(fn) call sites
sites = {}
for sub, m in modules():
    A = f'{sub}/{m}'
    d = f'{CLUB}/{sub}/{m}'
    own_defs = set()
    texts = []
    for f in files_of(d, False):
        texts.append((f, prep(read(f))))
        own_defs |= {x['name'] for x in functions(f)}
    for f, t in texts:
        for mm in re.finditer(r'\b([A-Za-z_]\w*)\s*\(', t):
            fn = mm.group(1)
            if fn in KW or fn not in owner: continue
            if fn in own_defs and A in owner[fn]: continue
            for B in owner[fn]:
                if B == A: continue
                # skip declaration/definition sites: previous non-space char before name being a type token (decl) is hard; header decl sites in own header only matter for B==A
                calls[(A, B)][fn] += 1
res = {f'{a}|{b}': dict(c) for (a, b), c in calls.items()}
json.dump(dict(pub={k: sorted(v) for k, v in pub.items()}, calls=res, collisions=coll), open('../out/calls.json', 'w'), indent=1)
print(len(res), 'module pairs', sum(sum(c.values()) for c in calls.values()), 'call sites')
```

### assemble.py

```python
import json, collections, re, os, subprocess, math
from inv import *
O = '../out/'
L = lambda n: json.load(open(O + n))
mods = L('modules.json'); ev = L('events.json'); wj = L('wiring.json'); tools = L('tools.json'); ad = L('adapters.json')
libs = L('libs.json'); lim = L('limits.json'); mut = L('mutable.json'); calls = L('calls.json'); deps = L('deps.json'); flds = L('fields.json'); txt = L('text.json')
def T(headers, rows):
    out = ['| ' + ' | '.join(headers) + ' |', '|' + '|'.join('---' for _ in headers) + '|']
    for r in rows: out.append('| ' + ' | '.join(str(c) for c in r) + ' |')
    return '\n'.join(out)
def sysof(sub): return SYSTEM_OF.get(sub, '?')
def sysmod(m): return sysof(m.split('/')[0])
out = []
w = out.append
ROLE = {'base/hub': 'runtime composition (hub)', 'base/kit': 'shared contracts and 5 root event types (kit)', 'access/tokencheck': 'sign-in token check', 'root/app': 'composition root',
        'root/clubd': 'server binary and loop', 'root/route': 'HTTP rules of the MCP endpoint', 'd1/joint': 'tests only (joint)', 'icash/joint': 'tests only (joint)', 'viva/joint': 'tests only (joint)'}
# ---------- 1 modules
w('## 1. Modules\n')
w('Produced by `s01_modules.py` (appendix A). Code lines: non-blank lines of `.c`/`.h` files outside `tests/` after comments are removed; files: the same set; test lines: the same count over files under `tests/`. Targets: `c_test(` and `c_fuzz(` calls in the module `BUCK`. Kind: `event` = defines a `club_module_t`, `tool` = a `club_toolset_t`, `connector` = a `club_adapter_t` (non-extern definition in a non-test source), `wire` = module name ends in `wire` and defines none of the three; otherwise `other` with its role from the module README line 1.\n')
rows = []
for r in mods:
    k = '+'.join(r['kinds']);
    if k.startswith('other'): k = 'other: ' + ROLE.get(f"{r['sub']}/{r['mod']}", '')
    rows.append([r['sub'], r['mod'], sysof(r['sub']), k, r['code'], r['files'], r['tests'], r['c_test'], r['c_fuzz']])
w(T(['subsystem', 'module', 'system', 'kind', 'code lines', 'files', 'test lines', 'c_test', 'c_fuzz'], rows))
tc = sum(r['code'] for r in mods)
w(f"| **all** | **{len(mods)} modules** | | | **{tc}** | **{sum(r['files'] for r in mods)}** | **{sum(r['tests'] for r in mods)}** | **{sum(r['c_test'] for r in mods)}** | **{sum(r['c_fuzz'] for r in mods)}** |")
w('')
kc = collections.OrderedDict()
def kind_of(r): return 'wire' if r['kinds'] == ['wire'] else ('other' if r['kinds'][0].startswith('other') else '+'.join(r['kinds']))
for r in mods:
    d = kc.setdefault(kind_of(r), collections.Counter()); d['n'] += 1; d['code'] += r['code']; d['files'] += r['files']; d['tests'] += r['tests']
w('Totals by kind (a module with two kinds is counted once, under the combined kind):\n')
w(T(['kind', 'modules', 'code lines', 'share of code lines', 'files', 'test lines'], [[k, d['n'], d['code'], f"{100*d['code']/tc:.1f}%", d['files'], d['tests']] for k, d in kc.items()]))
nev = sum(1 for r in mods if 'event' in r['kinds']); ntool = sum(1 for r in mods if 'tool' in r['kinds']); ncon = sum(1 for r in mods if 'connector' in r['kinds'])
w(f"\nModules with an `event` kind: {nev}; `tool`: {ntool}; `connector`: {ncon}; `wire`: {sum(1 for r in mods if r['kinds']==['wire'])}. Tool modules hold {sum(r['code'] for r in mods if 'tool' in r['kinds'])} of {tc} code lines ({100*sum(r['code'] for r in mods if 'tool' in r['kinds'])/tc:.1f}%).")
w('')
# per system totals
sy = collections.OrderedDict()
for r in mods:
    d = sy.setdefault(sysof(r['sub']), collections.Counter()); d['n'] += 1; d['code'] += r['code']; d['tests'] += r['tests']
w(T(['system', 'modules', 'code lines', 'test lines'], [[k, d['n'], d['code'], d['tests']] for k, d in sy.items()]))
w('')
# ---------- 2 events
w('## 2. Event types\n')
w('Produced by `s02_events.py`, `s03_events_md.py` (appendix A). Every row of every `ev_type_t` table in non-test sources under `systems/club` (24 tables; the table of `base/kit` holds the 5 root types). `id` is resolved from the enum constants; bytes come from the `_Static_assert(sizeof(T) == N` that names the row\'s payload struct, shown in the last column (`file:line`). Where no equality assert exists the cell says `unknown`; no row is unknown. `flow`: `E` = some reactor lists the type in `emits`, `R` = some reactor lists it in `in`, `F` = some fold lists it in `in`, `-` = none of these. No row has class `EV_SESSION`. The `module` column is the directory whose source holds the table (the `icash_types` table sits in `icash/icashwire`, `viva_types` in `viva/vivawire`).\n')
emits = collections.defaultdict(set); rin = set(); fin = set(); eemit = set()
for r in wj['reacts']:
    for c in r['ins']: rin.add(c)
    for c in r['ems']: eemit.add(c)
for f in wj['folds']:
    for c in f['ins']: fin.add(c)
def flow(c): 
    s = ('E' if c in eemit else '') + ('R' if c in rin else '') + ('F' if c in fin else '')
    return s or '-'
rows = []
for r in ev:
    rows.append([r['module'], r['const'], f"0x{r['id']:04X}", r['name'], r['cls'].replace('EV_', ''), r['payload'], r['bytes'] if r['bytes'] is not None else 'unknown', (r['assert'] or 'unknown').replace('systems/club/', ''), flow(r['const'])])
w(T(['module', 'constant', 'id', 'name string', 'class', 'payload struct', 'bytes', 'pinned by', 'flow'], rows))
w('')
w('Totals per module and overall (`s03_events_md.py`):\n')
w(open(O + 'events_totals.md').read())
cl = collections.Counter(r['cls'] for r in ev)
w(f"Overall: {len(ev)} event types: {cl['EV_DURABLE']} DURABLE, {cl['EV_EPHEMERAL']} EPHEMERAL, {cl.get('EV_SESSION', 0)} SESSION. Mean payload {sum(r['bytes'] for r in ev)/len(ev):.2f} bytes; {sum(1 for r in ev if r['bytes']==72)} types use all 72 bytes of `EV_PAYLOAD_BYTES`.\n")
w('Histogram of payload sizes (bytes = pinned `sizeof`):\n')
w(open(O + 'events_hist.md').read())
w('\nThe same in bands:\n')
w(open(O + 'events_bands.md').read())
cnt_flow = collections.Counter(flow(r['const']) for r in ev)
w('\nCount of event types by `flow` code and class:\n')
fc = collections.defaultdict(collections.Counter)
for r in ev: fc[flow(r['const'])][r['cls'].replace('EV_', '')] += 1
w(T(['flow', 'DURABLE', 'EPHEMERAL', 'total'], [[k, v['DURABLE'], v['EPHEMERAL'], v['DURABLE'] + v['EPHEMERAL']] for k, v in sorted(fc.items())]))
w('')
open(O + 'part1.md', 'w').write('\n'.join(out)); out.clear()
```

### assemble2.py

```python
exec(open('assemble.py').read().split("# ---------- 1 modules")[0])
from consts import Consts
from structs import parse_structs
C = Consts(); S = parse_structs()
# ---------- 3 text
w('## 3. Text sent as its own events\n')
w('Produced by `s03_text.py` and the formatting code in `assemble2.py` (appendix A). Table 3a: modules whose event tables use `textparts_part_t` (`lib/ds/textparts`: 52 text bytes per part, at most 255 parts, one 72-byte payload per part). Max text = the constant named in the cell (resolved by `consts.py`); parts = ceil(max/52). Table 3b: reject reasons that the module emits only from the part handler or the text store.\n')
rows = []
for mod, d in txt.items():
    fl = '; '.join(f"{a}: {c.split('_', 1)[1]}={m} ({p} part{'s' if p > 1 else ''})" for a, c, m, p in d['fields'])
    rows.append([mod, ', '.join(d['kinds']), fl])
w(T(['module', 'part event kinds (command, fact)', 'text fields: max bytes (parts)'], rows))
w('')
w('Reject reasons (3b). `part-handler only` = the constant is used in no non-test source file except the text handler (`*_react_text.c`, `*_react_note.c`, `*_react_reason.c`); file names in brackets are the emitting sources. `store full` = reasons for a full text pool, emitted when the owning record or its text is declared. `shared` = also used outside the text handler.\n')
rows = []
for mod, d in txt.items():
    def fmt(k): return k.split('_REJECT_')[1] + ' [' + ','.join(d['sites'].get(k, ['?'])) + ']'
    allk = d['split_only']
    rows.append([mod, '; '.join(fmt(k) for k in allk) or 'none', '; '.join(fmt(k) for k in d['pool'] if k not in allk) or 'none', '; '.join(fmt(k) for k in d['textish']) or 'none'])
w(T(['module', 'part-handler only', 'store full', 'shared'], rows))
w('')
nsplit = sum(len(d['split_only']) for d in txt.values())
src_users = []
for sub_, m_ in modules():
    if any('textparts' in blank(read(f)) or 'textparts' in read(f) for f in files_of(f'{CLUB}/{sub_}/{m_}', False)): src_users.append(f'{sub_}/{m_}')
kindof = {f"{r['sub']}/{r['mod']}": r['kinds'][0] for r in mods}
others = [m for m in src_users if m not in txt]
w(f"Total: {len(txt)} event modules use `textparts` and {nsplit} reject reasons are emitted only by their part handlers. Modules whose non-test sources mention `textparts` ({len(src_users)}): the {len(txt)} above plus " + ', '.join(f"{m} ({kindof[m]})" for m in others) + f". Modules whose `c_library` lists `lib/ds/textparts` in `BUCK` ({len(libs['ds/textparts']['direct_users'])}): " + ', '.join(libs['ds/textparts']['direct_users']) + ". `plan/wave5.md` and `docs/architecture.md` section 15.2 say 9 modules send long texts as several events; the measurement finds 8 event modules.\n")
json.dump(dict(src_users=src_users), open(O + 'textparts_users.json', 'w'))
# 3c other text events
w('Table 3c: event kinds dedicated to a text (constant name contains NAME, NAMED, SLUG, NOTE, TEXT or EMAIL) whose payload is not `textparts_part_t`; each text fits one event; max = array size of the `char` field, resolved from the struct:\n')
rows = []
other_inline = collections.Counter()
for r in ev:
    if r['payload'] == 'textparts_part_t': continue
    st = S.get(r['payload'])
    if not st: continue
    for ct, n, a in st['fields']:
        if ct == 'char' and a:
            nm = re.search(r'(NAME|NAMED|SLUG|NOTE|TEXT|EMAIL)', r['const'])
            dim = C.ev(a.strip('[]'), st['file'])
            if nm: rows.append([r['module'], r['const'], r['payload'], n, dim if dim is not None else a])
            else: other_inline[r['module']] += 1
w(T(['module', 'event kind', 'payload struct', 'char field', 'bytes'], rows))
w('\nOther event kinds with an inline `char` array that is not a dedicated text event (per module; counted per event kind and char field): ' + ', '.join(f'{k} {v}' for k, v in sorted(other_inline.items())) + '.')
w('')
# ---------- 4 fields
w('## 4. Time and caller in payloads\n')
w('Produced by `s04_fields_md.py` (appendix A) from the payload struct of every event row (nested struct fields are flattened with a dotted prefix). Time patterns: a field name ending in `_utc`, `_ms`, `_us`, `_ns`, `_s`, `_day`, `_days`, `_night`, `_min`, `_minutes`, `_months`, `_at`, `_time`, `_date`, `_until`, `_since`, or equal to `night`, `day`, `at`, `since`, `until`, `time`, `date`, `when`, `minutes`, `deadline`, `expires`, `month`. Caller patterns: a name equal to or ending in `_by`: `by`, `author`, `caller`, `person`, `actor`, `user`, `who` (so `recorded_by`, `voided_by` and the like are included). The name match alone does not prove a caller: `person` is also the subject of a change. Column `caller set at` lists assignments in non-test sources where the right side is the caller (`call->person`, `caller`, `reqtool_caller()`) and the left side resolves to this struct and field (the declared type of the left variable is looked up in the enclosing function); `none found` means no such assignment exists, so the field holds something else (for `people.person` the person being changed).\n')
w('Table 4a: time fields. `type` is the C type; the struct does not record the unit, the name suffix is the only hint.\n')
trow = [r for r in flds['rows'] if r['kind'] == 'time']
w(T(['module', 'payload struct', 'field', 'type', 'event kinds using the struct'], [[r['module'], r['container'] if r['container'] == r['payload'] else r['payload'] + ' > ' + r['container'], r['field'], r['ctype'], (', '.join(r['events']) if len(r['events']) <= 4 else ', '.join(r['events'][:3]) + f' +{len(r["events"])-3} more')] for r in trow]))
cnt = collections.Counter(r['leaf'] for r in trow)
w(f"\nTotal: {len(trow)} time fields in {len(set((r['module'], r['payload']) for r in trow))} (module, payload) pairs; by leaf name: " + ', '.join(f'{k} {v}' for k, v in sorted(cnt.items(), key=lambda x: -x[1])) + '.\n')
w('Table 4b: caller-like fields.\n')
irow = [r for r in flds['rows'] if r['kind'] == 'identity']
w(T(['module', 'payload struct', 'field', 'type', 'event kinds using the struct', 'caller set at'], [[r['module'], r['container'] if r['container'] == r['payload'] else r['payload'] + ' > ' + r['container'], r['field'], r['ctype'], (', '.join(r['events']) if len(r['events']) <= 4 else ', '.join(r['events'][:3]) + f' +{len(r["events"])-3} more'), ', '.join(r['sites']) or 'none found'] for r in irow]))
w(f"\nTotal: {len(irow)} caller-like fields; {sum(1 for r in irow if r['sites'])} have an assignment from the caller, {sum(1 for r in irow if not r['sites'])} have none.\n")
open(O + 'part2.md', 'w').write('\n'.join(out))
```

### assemble3.py

```python
exec(open('assemble.py').read().split("# ---------- 1 modules")[0])
# ---------- 5 state
w('## 5. State\n')
w('Produced by `s06_wiring_md.py` (appendix A), which parses every `club_fold_t` table (31 folds in 24 modules; `monthcheck` has a reactor and no fold). A slice is one fold. `id` is the numeric slice id (`CLUB_SLICE_*` or a module constant). bytes = the pinned `sizeof` of the struct in the fold row. `consumes` = the fold\'s `in` list cut to `n_in`. `calendar/cal` is `unknown`: its header asserts only `sizeof(cal_slice_t) <= 256 KiB`; a test (`cal_series_layout_test.c:79`) checks 95312, which is not an assert in the product code and is not used in the total.\n')
w(open(O + 'slices.md').read())
w('')
fo = wj['folds']
known = [f for f in fo if f['size'] is not None]
w(f"Totals: {len(fo)} slices in {len(set(f['moddir'] for f in fo))} modules; {len(known)} have a pinned size, sum {sum(f['size'] for f in known)} bytes ({sum(f['size'] for f in known)/1048576:.2f} MiB); largest {max(known, key=lambda f: f['size'])['ty']} {max(f['size'] for f in known)} bytes; {sum(len(f['ins']) for f in fo)} (fold, event kind) pairs. Fold functions of `club_fold_t` have no `reads`: a fold sees only its slice and the event.\n")
w('')
# ---------- 6 reads
w('## 6. Reads across modules\n')
w('### 6a. Slices each reactor declares in `reads`\n')
w('From the same parse. `reads` = the reactor row\'s `reads` list cut to `n_reads`; each slice shows `constant=id[owner module]`, the owner being the module whose fold has that id. `foreign reads` counts slices owned by another module. Fold rows have no `reads` field (the table of section 5 is their full wiring). Note: the `resv.tick` reactor (`resv_tick_react`) points at the same three-slice array as `resv.react` but sets `n_reads = 2` (`resv_types.c:92`), so only the first two count.\n')
w(open(O + 'reactors.md').read())
rs = wj['reacts']
tot_reads = sum(len(r['rds']) for r in rs); fr = len(wj['cross'])
w(f"\nTotals: {len(rs)} reactors declare {tot_reads} slice reads; {fr} are slices of another module ({sum(1 for r in rs if r['foreign'])} reactors read at least one foreign slice).\n")
sp = collections.Counter(); 
for a, b, s, fnn in wj['cross']: sp[(sysmod(a), sysmod(b))] += 1
w('Foreign slice reads per pair of systems (reader system to owner system; same system = inside):\n')
w(T(['reader system', 'owner system', 'slice reads', 'inside or across'], [[a, b, n, 'inside' if a == b else 'across'] for (a, b), n in sorted(sp.items())]))
w('')
# 6b
w('### 6b. Functions of another module that a module calls\n')
w('Produced by `s13_calls.py` (appendix A). Public functions of module B = functions declared or defined in the `.h` files directly in B\'s directory (462 names, no name clashes between modules). A call site = an occurrence of `name(` in a non-test source of module A (including in a header) for a name declared by B; A != B. Blind spots: a call through a function pointer is not seen; a call in a comment or string is not counted (both are blanked); a local variable named like a public function would be miscounted (no case found by the name-clash check). Border: systems as in the task (Venue, Money, Outside, Front); `base` (hub, kit) belongs to none and is listed separately. Calls into `base` are summarised after the tables.\n')
rows = []; pair = {}
for k, v in sorted(calls['calls'].items()):
    a, b = k.split('|')
    if b.startswith('base/') : continue
    sa, sb = sysmod(a), sysmod(b)
    border = 'inside ' + sa if sa == sb else f'ACROSS {sa}->{sb}'
    rows.append([a, b, border, sum(v.values()), len(v), ', '.join(f'{fn} ({n})' for fn, n in sorted(v.items(), key=lambda x: (-x[1], x[0])))])
    d = pair.setdefault((sa, sb), collections.Counter()); d['modpairs'] += 1; d['fns'] += len(v); d['sites'] += sum(v.values())
w(T(['caller module', 'defining module', 'border', 'call sites', 'functions', 'functions (call sites each)'], rows))
w('')
w('Counts per pair of systems (caller system to defining system), excluding `base`:\n')
w(T(['caller system', 'defining system', 'inside or across', 'module pairs', 'distinct (pair, function) entries', 'call sites'], [[a, b, 'inside' if a == b else 'across', d['modpairs'], d['fns'], d['sites']] for (a, b), d in sorted(pair.items())]))
ins = sum(d['sites'] for (a, b), d in pair.items() if a == b); acr = sum(d['sites'] for (a, b), d in pair.items() if a != b)
insp = sum(d['modpairs'] for (a, b), d in pair.items() if a == b); acrp = sum(d['modpairs'] for (a, b), d in pair.items() if a != b)
w(f"\nTotals excluding `base`: inside one system {insp} module pairs, {ins} call sites; across a border {acrp} module pairs, {acr} call sites.\n")
# base calls
bs = collections.Counter(); bsm = collections.Counter()
for k, v in calls['calls'].items():
    a, b = k.split('|')
    if b.startswith('base/'):
        bs[b] += sum(v.values()); bsm[b] += 1
w('Calls into `base`: ' + ', '.join(f'{b}: {bsm[b]} modules, {n} call sites' for b, n in bs.items()) + '.\n')
# across by tool vs not
tool_across = collections.Counter()
for r in rows:
    if r[2].startswith('ACROSS'):
        a = r[0]; kind = 'tool' if a.endswith('tool') or a.endswith('tool') else 'other'
        k_ = [m for m in mods if f"{m['sub']}/{m['mod']}" == a][0]['kinds'][0]
        tool_across[k_] += r[3]
w('Call sites across a border by the kind of the calling module: ' + ', '.join(f'{k} {v}' for k, v in tool_across.items()) + '.\n')
# BUCK deps
w('### 6c. Supplementary: build dependencies between modules (BUCK `deps` and `exported_deps` of `c_library` targets)\n')
w('Produced by `s05_deps.py`. A dependency A -> B means the `c_library` of A lists a target of B. This is the figure `docs/architecture.md` section 15.3 summarises as about 100 dependencies.\n')
pc = collections.Counter(); cross = []
for a, d in deps.items():
    for b in d['club']:
        sa, sb = sysmod(a), sysmod(b)
        pc[(sa, sb)] += 1
        if sa != sb and 'Base' not in (sa, sb): cross.append((a, b, sa, sb))
w(T(['from system', 'to system', 'dependencies'], [[a, b, n] for (a, b), n in sorted(pc.items())]))
inside = sum(n for (a, b), n in pc.items() if a == b); acr2 = sum(n for (a, b), n in pc.items() if a != b and 'Base' not in (a, b)); tobase = sum(n for (a, b), n in pc.items() if 'Base' in (a, b) and a != b)
w(f"\nTotal {sum(pc.values())} dependencies: {inside} inside one system, {acr2} across a border, {tobase} to or from `base`.\n")
w('Cross-border dependencies (module -> module):\n')
w(T(['from', 'to', 'systems'], [[a, b, f'{sa}->{sb}'] for a, b, sa, sb in sorted(cross)]))
w('')
open(O + 'part3.md', 'w').write('\n'.join(out))
```

### assemble4.py

```python
exec(open('assemble.py').read().split("# ---------- 1 modules")[0])
# ---------- 7 tools
w('## 7. Tools\n')
w('Produced by `s07_tools.py` (appendix A). Families and actions: the `mcp_action_t` and `mcp_family_t` tables of `systems/club/root/app/src/registry.c` (15 families, 99 actions); each action names an MCP tool; the tool row (name, function, flags) is found in the table named by that module\'s `club_toolset_t`. `W` = the function reaches a call of `club_submit` (or a sink submit) through the call graph of its module; `R` = it does not; the result agrees with the absence or presence of the `MCP_TOOL_READ_ONLY` flag for all 99 actions. Commands: event constants that are inputs of a reactor (in some `in` list, in no `emits` list) and occur in the reachable functions and data tables of the tool module, plus those in the `*_make_*` functions of other modules that the tool calls. Slices: slice constants named in the reachable code plus those requested in the toolset\'s `bind` function (shown without the `CLUB_SLICE_` prefix and `_SLICE` suffix). Blind spots: the call graph follows names, so a tool that goes through a shared function or a dispatch table gets the union of what that code can do (e.g. every tool of `banktool`, `booktool` and `closetool` lists all slices their shared open function requests; `shifts` actions list `SHIFTS_REMOVE`); a command built by a function in another module that is not named `*_make_*` is missed; the tool modules do not read other state than the slices listed.\n')
def sl(x): return re.sub(r'^CLUB_SLICE_', '', re.sub(r'_SLICE$', '', x))
rows = []
fam = collections.OrderedDict()
for o in tools['actions']:
    sls = sorted(set(sl(x) for x in o['slices'] + o['bind_slices']))
    rows.append([o['family'], o['action'], o['tool'], o['module'], o['fn'], 'W' if o['writes'] else 'R', ', '.join(o['commands']) or '-', ', '.join(sls) or '-'])
    d = fam.setdefault(o['family'], collections.Counter()); d['n'] += 1; d['w'] += 1 if o['writes'] else 0
w(T(['family', 'action', 'MCP tool', 'tool module', 'function', 'W/R', 'commands submitted', 'slices read'], rows))
w('')
w('Totals per family:\n')
w(T(['family', 'actions', 'write', 'read only', 'tool module'], [[k, d['n'], d['w'], d['n'] - d['w'], sorted(set(o['module'] for o in tools['actions'] if o['family'] == k))[0]] for k, d in fam.items()]))
na = len(tools['actions']); nw = sum(1 for o in tools['actions'] if o['writes'])
w(f"\nTotal: {len(fam)} families, {na} actions, {nw} write, {na-nw} read only; {len(set(c for o in tools['actions'] for c in o['commands']))} distinct commands are reachable from tools. Tool modules registered: {len(set(o['module'] for o in tools['actions']))}. Note: the family `cash` is served by `money/ledgertool`, `notifications` by `notify/alerttool`, `sync` by `root/synctool`, and `bank`, `books`, `monthend`, `labour`, `invoices` by their tool modules; the tool `sync_now` submits `CLUB_SYNC_NOW`, an input of the sync reactors.\n")
# ---------- 8 connectors
w('## 8. Connectors\n')
w('Produced by `s08_adapters.py` (appendix A). Every non-extern `club_adapter_t` definition. Operations: the `*_OP_*` enum constants in the wire module header (these are the values of `op` in `club_net_wanted_t`). Session: the struct named in `session_bytes`, size from its `_Static_assert`. Commands of `parse`: the command inputs (as in section 7) reachable from the `parse` function in the wire module, plus `*_make_*` calls; the adapter hands them to the host through `club_commands_t`. `keywire_parse` produces none: it writes the keys it fetched into its session store.\n')
rows = []
for a in ad:
    rows.append([a['sym'], f"{a['module']} (wire: {a['wire_module']})", a['name'], a['idv'], ', '.join(f'{k.split("_OP_")[1]}={v}' for k, v in a['ops']), a['session'], a['session_bytes'], ', '.join(a['parse_commands']) or 'none', f"{a['build']} / {a['parse']} / {a['status']}"])
w(T(['adapter', 'module', 'name', 'id', 'operations', 'session struct', 'bytes', 'commands from parse', 'build / parse / status'], rows))
w('\nEach adapter\'s sync state is one slice (`sync_slice`): ' + ', '.join(f"{a['sym']} -> {a['sync_slice']}" for a in ad) + '.\n')
# ---------- 9 libs
w('## 9. Libraries\n')
w('Produced by `s09_libs.py` (appendix A) from `lib/<tier>/<module>` and the `BUCK` files. Code lines and test lines as in section 1. `club users` = `systems/club` modules whose non-test `c_library` lists the library (direct); `via libs` = modules that reach it only through another library; `tests only` = modules whose test targets list it and no library target does. `NONE` marks a library that no `systems/` module reaches directly or through other libraries by a library target. Dependencies are the `deps` and `exported_deps` lists; `lib/` has no dependency on `systems/`.\n')
rows = []; many = []
for k, v in libs.items():
    users = v['direct_users']
    cell = ', '.join(users) if len(users) <= 6 else f'{len(users)} modules (list below)'
    if len(users) > 6: many.append((k, users))
    flag = ''
    if not users and not v['trans_users']: flag = 'NONE'
    rows.append([k, v['tier'], v['code'], v['files'], v['tests'], v['c_test'], v['c_fuzz'], cell or '-', ', '.join(v['trans_users']) if len(v['trans_users']) <= 4 else f"{len(v['trans_users'])} modules", ', '.join(v['test_only_users']) or '-', ', '.join(v['used_by_libs']) or '-', flag])
w(T(['library', 'tier', 'code lines', 'files', 'test lines', 'c_test', 'c_fuzz', 'club users (direct)', 'via libs', 'tests only', 'used by libs', 'unused in systems/'], rows))
w('')
for k, users in many: w(f'- `{k}` direct users: ' + ', '.join(users))
w('')
none = [k for k, v in libs.items() if not v['direct_users'] and not v['trans_users']]
nonet = [k for k in none if not libs[k]['used_by_libs']]
w(f"Libraries nothing in `systems/` reaches ({len(none)}): " + ', '.join(none) + f". Of these, also used by no other library: " + (', '.join(nonet) or 'none') + '. Libraries used in `systems/` only through other libraries (no direct user): ' + ', '.join(k for k, v in libs.items() if not v['direct_users'] and v['trans_users']) + '.\n')
tier = collections.OrderedDict()
for k, v in libs.items():
    d = tier.setdefault(v['tier'], collections.Counter()); d['n'] += 1; d['code'] += v['code']; d['tests'] += v['tests']
w(T(['tier', 'modules', 'code lines', 'test lines'], [[k, d['n'], d['code'], d['tests']] for k, d in tier.items()]) + f"\n\nTotal: {len(libs)} library modules, {sum(v['code'] for v in libs.values())} code lines, {sum(v['tests'] for v in libs.values())} test lines.\n")
# ---------- 10 limits
w('## 10. Limits against the new rules\n')
w('Produced by `s10_limits.py` with `cfun.py` (appendix A), over `.c` and `.h` files outside `tests/` of `systems/club`. Method: a function is a definition at file scope whose header ends in `)` and is followed by `{` (the file is first stripped of comments and string contents and of preprocessor lines). Body length = the physical lines strictly between the opening and the closing brace (blank lines included; a function with a one-line body has length 1; the signature is not counted). Parameters = top-level commas of the parameter list (`void` and empty = 0). File length = `wc -l` style physical lines. Blind spots: statement count (the rule also says 20 statements), nesting depth and cyclomatic complexity are not measured; functions that exist only through macros are not seen (there are no function-like macros in these sources: the script counts `#define NAME(` lines and finds none); a definition the parser mis-reads would be missed or merged (the spot checks in section 13 compare the parser with the source for sample files). Counting only non-blank body lines gives the same totals.\n')
rows = []
sub = collections.OrderedDict()
for r in lim:
    d = sub.setdefault(r['sub'], collections.Counter())
    for k in ('funcs', 'over20', 'over30', 'params5', 'files', 'files500', 'long_lines'): d[k] += r[k]
    if r['maxfn'][1] > d['maxlen']: d['maxlen'] = r['maxfn'][1]; d['maxname'] = r['maxfn'][0]
    if r['maxlines_file'][1] > d['maxfile']: d['maxfile'] = r['maxlines_file'][1]; d['maxfname'] = r['mod'] + '/' + r['maxlines_file'][0]
for k, d in sub.items():
    rows.append([k, sysof(k), d['funcs'], d['over20'], d['params5'], d['files'], d['files500'], f"{d['maxname']} ({d['maxlen']})", f"{d['maxfname']} ({d['maxfile']})"])
tf = sum(d['funcs'] for d in sub.values()); t20 = sum(d['over20'] for d in sub.values()); t5 = sum(d['params5'] for d in sub.values()); tfi = sum(d['files'] for d in sub.values()); t500 = sum(d['files500'] for d in sub.values())
w(T(['subsystem', 'system', 'functions', 'body > 20 lines', '> 4 parameters', 'files', 'files > 500 lines', 'longest function (lines)', 'longest file (lines)'], rows))
w(f"| **all** | | **{tf}** | **{t20}** | **{t5}** | **{tfi}** | **{t500}** | | |")
w(f"\nFunctions with a body over 30 lines: {sum(d['over30'] for d in sub.values())}. Lines over 160 characters: {sum(d['long_lines'] for d in sub.values())}.\n")
w('Per module (only modules with at least one hit):\n')
rows = []
for r in lim:
    if r['over20'] or r['params5'] or r['files500']:
        rows.append([f"{r['sub']}/{r['mod']}", r['funcs'], r['over20'], r['params5'], r['files500'], f"{r['maxfn'][0]} ({r['maxfn'][1]})"])
w(T(['module', 'functions', 'body > 20', '> 4 params', 'files > 500', 'longest function (lines)'], rows))
w('\nEvery function with a body over 20 lines (name, file:line, body lines):\n')
rows = []
for r in lim:
    for n, f, ln, L_ in sorted(r['long'], key=lambda x: -x[3]): rows.append([f"{r['sub']}/{r['mod']}", n, f"{f.replace('systems/club/', '')}:{ln}", L_])
w(T(['module', 'function', 'file:line', 'body lines'], rows))
w('\nThe file over 500 lines: ' + ', '.join(f"{r['sub']}/{r['mod']}/{r['maxlines_file'][0]} ({r['maxlines_file'][1]} lines)" for r in lim if r['files500']) + '.\n')
# lib limits
import cfun
ll = collections.OrderedDict()
for k, v in libs.items():
    t = v['tier']; d = ll.setdefault(t, collections.Counter())
    base = f'{ROOT}/lib/{k}'
    for f in files_of(base, False):
        d['files'] += 1
        if total_lines(f) > 500: d['f500'] += 1
        for fn in cfun.functions(f):
            d['funcs'] += 1
            if fn['close'] - fn['open'] - 1 > 20: d['o20'] += 1
            if fn['nparams'] > 4: d['p5'] += 1
w('For comparison, the same counts for `lib/` per tier (same script logic):\n')
w(T(['tier', 'functions', 'body > 20 lines', '> 4 parameters', 'files', 'files > 500 lines'], [[k, d['funcs'], d['o20'], d['p5'], d['files'], d['f500']] for k, d in ll.items()]))
w('')
# ---------- 11 mutable
w('## 11. Mutable file-scope data (outside tests)\n')
w('Produced by `s11_mutable.py` (appendix A): every file-scope definition in non-test `.c`/`.h` files whose declared object is not const (a pointer to const that can be reassigned counts as mutable), and every `static` object inside a function body that is not const. Cross-check with a line-based `grep -rnE` over the same files, which found the same three lines. `extern` declarations are not definitions and are not listed.\n')
rows = [[m['area'], f"{m['file']}:{m['line']}", m['name'], m['kind'], m['decl']] for m in mut]
w(T(['area', 'file:line', 'object', 'kind', 'declaration'], rows))
w(f"\nTotal: {len(mut)} ({sum(1 for m in mut if m['area']=='systems/club')} in `systems/club`, {sum(1 for m in mut if m['area']=='lib')} in `lib`); function-local mutable statics: {sum(1 for m in mut if m['kind'].startswith('function'))}.\n")
# ---------- 12 tests
w('## 12. Tests\n')
w('From the `BUCK` files (`s01_modules.py`, `s09_libs.py`): number of `c_test(` and `c_fuzz(` calls. Test lines: code lines under `tests/`.\n')
subt = collections.OrderedDict()
for r in mods:
    d = subt.setdefault(r['sub'], collections.Counter()); d['mods'] += 1; d['t'] += r['c_test']; d['f'] += r['c_fuzz']; d['lines'] += r['tests']
w(T(['subsystem', 'system', 'modules', 'c_test', 'c_fuzz', 'test lines'], [[k, sysof(k), d['mods'], d['t'], d['f'], d['lines']] for k, d in subt.items()]))
w(f"| **systems/club** | | **{sum(d['mods'] for d in subt.values())}** | **{sum(d['t'] for d in subt.values())}** | **{sum(d['f'] for d in subt.values())}** | **{sum(d['lines'] for d in subt.values())}** |")
w('')
lt = collections.OrderedDict()
for k, v in libs.items():
    d = lt.setdefault(v['tier'], collections.Counter()); d['mods'] += 1; d['t'] += v['c_test']; d['f'] += v['c_fuzz']; d['lines'] += v['tests']
w(T(['library tier', 'modules', 'c_test', 'c_fuzz', 'test lines'], [[k, d['mods'], d['t'], d['f'], d['lines']] for k, d in lt.items()]))
w(f"| **lib** | **{sum(d['mods'] for d in lt.values())}** | **{sum(d['t'] for d in lt.values())}** | **{sum(d['f'] for d in lt.values())}** | **{sum(d['lines'] for d in lt.values())}** |")
w(f"\nGrand total: {sum(d['t'] for d in subt.values())+sum(d['t'] for d in lt.values())} `c_test` and {sum(d['f'] for d in subt.values())+sum(d['f'] for d in lt.values())} `c_fuzz` targets. Fuzz targets exist in {sum(1 for r in mods if r['c_fuzz'])} of {len(mods)} `systems/club` modules; the modules with a parser or `validate` and no fuzz target are not separated here.\n")
open(O + 'part4.md', 'w').write('\n'.join(out))
```

### final.py

```python
import os, json, re, collections
O = '../out/'
head = f"""# Wave 5 inventory: measured facts about the first application

*2026-12-02 · facts only, no design · base commit `aa74b42` (branch `task/D504-inventory`) · all numbers measured on the files of that commit*

Scope: `systems/club` (17 subsystems, 52 module directories) and `lib/` (6 tiers, 53 modules). Nothing was built, compiled or run; every number comes from reading the source files and the `BUCK` files with the scripts of appendix A.
Where a number could not be determined the cell says `unknown` and why. Systems for the border columns: Venue = calendar, people, reservations, staff, feedback; Money = money, bank, invoices, books, pos; Outside = icash, d1, viva; Front = access, notify, root; `base` (hub, kit) belongs to none (shown as Base).
Sections 1 to 12 follow the task list; section 13 records the spot checks; section 14 lists where the measurements differ from the statements in `plan/wave5.md` and `docs/architecture.md`; appendix A holds the scripts.

Conventions used by every table: a *module* is a directory `systems/club/<subsystem>/<module>`; a *code line* is a non-blank line of a `.c` or `.h` file after comments are removed; a file under `tests/` is a test file; a *type* is a row of an `ev_type_t` table; a *slice* is the memory of one fold.

## 0. Headline numbers

"""
parts = [open(O + f'part{i}.md').read() for i in range(1, 5)]
ev = json.load(open(O + 'events.json')); mods = json.load(open(O + 'modules.json')); tools = json.load(open(O + 'tools.json')); wj = json.load(open(O + 'wiring.json')); libs = json.load(open(O + 'libs.json'))
lim = json.load(open(O + 'limits.json')); calls = json.load(open(O + 'calls.json')); mut = json.load(open(O + 'mutable.json'))
cl = collections.Counter(r['cls'] for r in ev)
from inv import SYSTEM_OF
def sm(m): return SYSTEM_OF[m.split('/')[0]]
pair = collections.Counter()
for k, v in calls['calls'].items():
    a, b = k.split('|')
    if b.startswith('base/'): continue
    pair[(sm(a), sm(b))] += sum(v.values())
acr = {f'{a}->{b}': n for (a, b), n in pair.items() if a != b}
kinds = collections.Counter()
for r in mods:
    for k in r['kinds']: kinds[k.split(':')[0]] += 1
fo = wj['folds']; known = [f for f in fo if f['size'] is not None]
bul = [
 f"- Modules: {len(mods)} directories, {sum(r['code'] for r in mods)} code lines, {sum(r['tests'] for r in mods)} test lines; kinds (a module can have two): event {kinds['event']}, tool {kinds['tool']}, connector {kinds['connector']}, wire {kinds['wire']}, other {kinds['other']} (including 3 test-only `joint` modules).",
 f"- Event types: {len(ev)} in 24 tables: {cl['EV_DURABLE']} DURABLE, {cl['EV_EPHEMERAL']} EPHEMERAL, 0 SESSION; payloads 8 to 72 bytes, 108 of them 72 bytes; every size is pinned by an assert.",
 f"- State: {len(fo)} slices in {len(set(f['moddir'] for f in fo))} modules, {sum(f['size'] for f in known)} bytes pinned for {len(known)} of them (`cal` is not pinned).",
 f"- Reads: {len(wj['reacts'])} reactors declare {sum(len(r['rds']) for r in wj['reacts'])} slice reads, {len(wj['cross'])} of them of another module's slice.",
 f"- Tools: {len(tools['families'])} families, {len(tools['actions'])} actions ({sum(1 for o in tools['actions'] if o['writes'])} write, {sum(1 for o in tools['actions'] if not o['writes'])} read only) in {len(set(o['module'] for o in tools['actions']))} tool modules.",
 "- Cross-border function calls (call sites, caller system -> defining system): " + ', '.join(f'{k} {v}' for k, v in sorted(acr.items())) + f"; total across a border {sum(acr.values())}, inside one system {sum(n for (a, b), n in pair.items() if a == b)}.",
 f"- Limits (`systems/club`): {sum(1 for r in lim for _ in r['long'])} functions with a body over 20 lines, {sum(r['params5'] for r in lim)} functions with more than 4 parameters, {sum(r['files500'] for r in lim)} file over 500 lines, out of {sum(r['funcs'] for r in lim)} functions in {sum(r['files'] for r in lim)} files.",
 f"- Mutable file-scope data outside tests: {sum(1 for m in mut if m['area']=='systems/club')} object in `systems/club`, {sum(1 for m in mut if m['area']=='lib')} in `lib`.",
 f"- Tests: {sum(r['c_test'] for r in mods)} `c_test` + {sum(v['c_test'] for v in libs.values())} in `lib` = {sum(r['c_test'] for r in mods)+sum(v['c_test'] for v in libs.values())}; `c_fuzz` {sum(r['c_fuzz'] for r in mods)} + {sum(v['c_fuzz'] for v in libs.values())} = {sum(r['c_fuzz'] for r in mods)+sum(v['c_fuzz'] for v in libs.values())}.",
 "- Libraries: 53 modules; those no `systems/` module reaches: see section 9.",
]
head += '\n'.join(bul) + '\n\n'
spot = """## 13. Spot checks

Three rows per table were checked by reading the source (or by an independent command), apart from the script that produced the row. All rows checked were correct.

| table | rows checked | how |
|---|---|---|
| 1 modules | `people/people`, `root/route`, `staff/contracts` | `grep -cv` of blank lines over the concatenated files (found with `find`) for code and test lines (555/1480, 125/313, 2138/1998), `find | wc -l` for files (10, 2, 22), `grep -c c_test` in `BUCK` (9, 1, 11); `people` has one `c_fuzz`. These three files contain no comments, so the independent count matches the comment-stripping count. |
| 2 events | `PEOPLE_ADD`, `PEOPLE_REJECTED`, `CARDPAY_PUT_TAKEN_UP_TO` (and `CLUB_CALLED`) | read the enum, the row and the assert: `people.h:84` (72, EPHEMERAL, id 0x0200), `people.h:90` (12, DURABLE, id 0x0200 + 0x40 + 4 = 0x0244), `cardpay.h:99` (8), `kit.h:131` (16, DURABLE). |
| 3 text | `requests` (title 160, body 4096), `payreq` (reason 140), `notify` reasons | `requests.h:18-19`, `payreq.h:19`; `NOTIFY_REJECT_NOT_DONE` and `NO_NOTE` are returned only in `notify_react_note.c:26-27`; ledger note 768 is `ledger.h:21`. |
| 4 fields | `requests_open_t.at`, `ledger_entry_t.recorded_by`, `payreq_paid_t.paid_by` | `requests.h:87` is `int64_t at`; `ledgertool_entry_args.c:178` is `entry->recorded_by = ctx->env.call->person`; `paid_by` is a `uint8_t` (`payreq.h:79`) with no assignment from the caller. |
| 5 slices | `keysync` (id 36, 56 bytes), `payreq` (46, 196624), `requests_bodies` (4202496) | `keysync_module.c:24` and `keysync.h:98`; `payreq.h:161`; `requests.h:246`. |
| 6a reads | `payreq_watch`, `contracts_watch`, `resv_tick_react` | `payreq_types.c:35` (4 slices, 3 foreign), `contracts_module.c:45` (6 slices), `resv_types.c:44,92` (array of 3, `n_reads = 2`). |
| 6b calls | `bank/payreq -> notify/alerts`, `bank/banktool -> people/people`, `d1/d1sync -> reservations/resv` | `payreq_watch.c:51,59` (`notify_raise_make`, `notify_raised`), `banktool_text.c:123` (`people_name`), `d1sync_next.c:23,34` and `d1sync_react.c:76` (`resv_next_change`, `resv_record_ids`, `resv_counts`). |
| 7 tools | `people/remove`, `pos/remove_product`, `cash/void` | `peopletool_tools.c` (`people_make_remove` -> `PEOPLE_REMOVE`), `postool_write.c:45` (`POS_REQUEST_CHANGE` for change, remove and restore), `ledgertool_void.c:116` (`LEDGER_VOID_ENTRY`). |
| 8 connectors | `d1_adapter`, `icash_adapter`, `access_adapter` | `d1wire.h:171` (712), `icashwire.h:46-56` (10 operations) and `:220` (304), `keywire.h:79` (2640); `keywire` source has no `out->command` use. |
| 9 libraries | `fmt/mcp`, `ds/dset`, `rt/mbox` | `grep -rl` of the `BUCK` files: 18 `systems` BUCK files list `lib/fmt/mcp:mcp`; only `lib/sim/simhost/BUCK` lists `lib/ds/dset` and no `BUCK` lists `lib/rt/mbox`. |
| 10 limits | `utf8_sequence_length` in `people_value.c`, `peopletool_open`, `people_emit` | lines 7-29 read: 21 body lines; `peopletool_open` has 6 parameters (`peopletool_args.c:37`); `people_emit` has 5. |
| 11 mutable | the three listed objects | `grep -rnE` for column-0 non-const declarations and for function-local `static` over `systems` and `lib` finds the same three lines and no other. |
| 12 tests | sums | `grep -c '^c_test('` over all `BUCK` files = 777 = 510 (`systems/club`) + 267 (`lib`); `c_fuzz` 32 = 27 + 5. |

"""
diff = """## 14. Where the measurements differ from the design papers

Facts only; nothing here is a recommendation.

- `docs/architecture.md` 15.2 and `plan/wave5.md`: "9 modules send a long text as several events through `lib/ds/textparts`". Measured: 8 event modules use it (section 3); 16 modules mention it in non-test sources (8 event modules, 7 tool modules and the `d1wire` wire module) and 14 list it in `BUCK`.
- `docs/architecture.md` 15.3: "about 100 dependencies between modules, 70 inside one of the four systems, 30 across; 7 from tool modules". Measured on build dependencies (section 6c): 237 `c_library` dependency edges, of which 96 inside one system, 75 across a border and 66 to or from `base`; measured on function calls (section 6b): 80 module pairs inside one system and 28 pairs across a border, 69 call sites across against 941 inside.
- `docs/architecture.md` 15.3: "tool modules are 43% of the first system's source lines". Measured: 43.5% of code lines (section 1).
- `docs/architecture.md` 15.2: "in the first system half of the event types are of that class (EPHEMERAL)". Measured: 121 of 240.
- `plan/wave5.md` section 2 limits, measured against today's code: 56 functions longer than 20 body lines, 314 with more than 4 parameters, 1 file over 500 lines (section 10). Statement count, nesting and complexity were not measured.
- `AGENTS.md` rule 1 ("the only mutable static data lives in a system's composition root"): measured one mutable object in `systems/club`, `g_clubd` in `root/clubd/src/main.c`, and two in `lib/io` (section 11).
- Reactor `resv.tick` declares an array of three slices but `n_reads = 2`; the third (calendar) is not declared (section 6a).
- `cal_slice_t` has no equality assert (upper bound 256 KiB only), so its size is `unknown` in section 5.
- `utf8_sequence_length` (21 body lines) exists as a separate static copy in `people`, `calendar/cal`, `feedback/requests` and `staff/shifts` (section 10 list; found by name).
- The shared payload struct `textparts_part_t` is used by 20 event kinds in 8 modules; the 72-byte payload area is full for 108 of 240 types (section 2).
"""
# appendix
order = ['run_all.sh', 'inv.py', 'consts.py', 'structs.py', 'cfun.py', 'wiring.py', 'closure.py', 's01_modules.py', 's02_events.py', 's03_events_md.py', 's03_text.py', 's04_fields_md.py', 's05_deps.py', 's06_wiring_md.py', 's07_tools.py', 's08_adapters.py', 's09_libs.py', 's10_limits.py', 's11_mutable.py', 's13_calls.py', 'assemble.py', 'assemble2.py', 'assemble3.py', 'assemble4.py', 'final.py']
app = ['## Appendix A. Scripts\n', 'All scripts are Python 3 (standard library only), run from one scratch directory in the order of `run_all.sh`; `ROOT` in `inv.py` is the path of the worktree (shown here as `<worktree>`), outputs are JSON and Markdown fragments in a sibling directory. `assemble*.py` and `final.py` format the fragments into this file. They are reproduced in full.\n']
for f in order:
    t = open(f).read().replace('<worktree>', '<worktree>')
    app.append(f'### {f}\n\n```' + ('sh' if f.endswith('.sh') else 'python') + '\n' + t.rstrip('\n') + '\n```\n')
out = head + '\n'.join(parts) + '\n' + spot + diff + '\n' + '\n'.join(app)
os.makedirs('<worktree>/plan/wave5', exist_ok=True)
open('<worktree>/plan/wave5/inventory.md', 'w').write(out)
print(len(out.split('\n')))
```

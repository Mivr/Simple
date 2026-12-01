# Wave 4: the month-end papers

*2026-12-01 · T400-design · orchestrator document · status: design for the owner's review, not yet split into
tasks by the lead*

*Revised 2026-12-01: five fiscal devices of two vendors (two Datecs outside the I-Cash mirror, three Daisy
SmartPro tills inside it); Datecs month figures come automatically from the journals already collected (sections 5,
12, 13, rulings 12, questions 3 and 14–18, task 9d; close.md 4).*

Waves 2 and 3 made `clubd` mirror the till, the cash book, the shifts, Viva's card money and the supplier invoices.
Wave 4 turns those mirrors into the **papers the accountant needs every month**, and into two management views the
owner asked for: the month's profit and loss (the accounting one and the real one) and the labour records.

[wave3.md](wave3.md) and [wave2.md](wave2.md) still bind every task (wave 2 sections 2, 3, 7, 8, 9 and every
ruling of section 11; wave 3 sections 2, 3, 7, 8, 10). This file adds what wave 4 tasks share. Where it disagrees
with them, this file wins. Each subsystem has its own contract file in [wave4/](wave4/):

| Contract | Binds |
|---|---|
| [wave4/books.md](wave4/books.md) | `systems/club/books/bankbook`, `recon`, `booktool` |
| [wave4/close.md](wave4/close.md) | `systems/club/books/fiscal`, `monthend`, `closetool`, change S3/S4 to `money/sales` |
| [wave4/labour.md](wave4/labour.md) | `systems/club/staff/contracts`, `labourtool` |
| section 12 below | the papers reader (private repository), the pack program (private repository) |

Every value in these files and in their examples is invented. Real names, the accountant, account numbers, device
serials and register numbers are in the private notes (`simple-private/notes/monthend-private.md`) only.

## 1. Purpose

The owner's words, condensed: at the end of every month,

1. get the statements of every bank account that was active in the month (Paysera, Viva, any other; Paysera will
   be closed soon),
2. get two reports per fiscal device: payments by type (cash, card) and the fiscal report with VAT groups,
3. scan the invoices that exist only on paper,
4. match every bank transaction to an invoice, so that the accountant can book the month,
5. compute the accounting profit and loss,
6. keep money paid out without a document (for example cash for a shift with no payroll document) apart as
   **undocumented expenses**, and take it out of the monthly **real** profit and loss,
7. prepare the shift reports for labour control: hours per declared person per week (part-time barmen at 20 hours a
   week, people who fill in, the owner), and whether the declared staff on shift fit the turnover of each night.

Wave 4 builds the parts of this that software can do, keeps a checklist of the parts people do, tells the team
(notifications) where a gap is, and produces the package of files the accountant receives. It never moves money,
never issues or changes a fiscal receipt, never writes to Drive, and never sends anything to anyone: a person sends
the package.

## 2. The process, as a checklist

A **month** M is a calendar month in local time. What belongs to M (ruling 4):

| Record | Belongs to the month of |
|---|---|
| bank line | its booking day |
| statement | every day it covers |
| fiscal report | the calendar month it is printed for (a Z sum: the Z reports dated in the month) |
| fiscal sales (receipts) | the local calendar day of completion (the fiscal day: devices close a Z report at 23:59:59) |
| cash ledger entry, cash count, shift, bar night | the night's start date |
| invoice | its tax event date, else its issue date |

The steps, in the order the team does them. "Blocks" means the month cannot be closed while the step is open,
unless a person waives it with a reason.

| # | Step | Who | How it enters | Done when | Blocks | Target day (of M+1) |
|---|---|---|---|---|---|---|
| 1 | Bank statements | owner downloads; reader imports | statement files into the Drive month folder; the reader parses them and calls `books.submit_statement` / `submit_lines`; a person may type a short one | every account active in M is covered day by day for its active days, balances chain, every statement has its file attached | yes (`STATEMENTS`) | 3rd |
| 2 | Fiscal reports | Datecs: automatic; Daisy: owner prints on each device, scans | Datecs: the month summary sums the stored Z journals and the reader submits it; Daisy: the two report scans into the Drive month folder, the reader (or a person) enters the figures; both with `monthend.submit_fiscal_report` | every device active in M has both reports; a Daisy's figures agree with the mirrored receipts within 1.00 EUR, a Datecs's Z numbers continue without a gap (or a person accepts the difference) | yes (`FISCAL`) | 8th (stornos for operator error are allowed until the 7th, Н-18 art. 31(4)) |
| 3 | Paper invoices | staff scan | the office scanner into the Drive inbox; the wave 3 reader reads them | a person confirms "all paper invoices of M are scanned", and every invoice file is read (no file `new` or `unreadable`, no field waiting for a check) | yes (`PAPER_SCANNED`, `INVOICES`) | 5th |
| 4 | Bank matching | agent proposes, person confirms | `books.suggest`, `books.apply_suggestions`, `books.match` | every bank line booked in M is fully allocated in balanced matches | yes (`BANK_MATCHED`) | 9th |
| 5 | Cash book | staff count; person explains | `cash.count` on the last night of M (exists); `books.match` for each cash entry taken out | a count exists for the last night of M or later, and every cash entry taken out in M is allocated (to an invoice, a documented reason, or **undocumented**) | yes (`CASH`) | 9th |
| 6 | Undocumented expenses | owner | `books.match` with reason `undocumented` (step 5), then reviewed in `monthend.pnl` | the owner confirms the month's undocumented expenses | yes (`UNDOCUMENTED_REVIEWED`) | 9th |
| 7 | Shifts and labour | manager | shifts (exist), contracts and schedule approval (`labour.*`) | every night of M with sales has its shifts with people; the labour report has no blocking finding | yes (`SHIFTS`) | 5th |
| 8 | Profit and loss | computed | `monthend.pnl` | always available; final once the month is closed | no | - |
| 9 | Close | owner | `monthend.close` | all blocking steps done or waived, and not before the 8th of M+1 | - | 10th |
| 10 | Package | pack program, then a person | `monthend.export` per part, assembled by the pack program (section 12) | the package is built from the closed month; a person sends it and confirms | no (`PACKAGE_SENT`, after closing) | 10th |

The VAT return for M is due by the 14th of M+1 (ЗДДС art. 125; not re-checked in this design). Closing by the 10th
leaves the accountant four days.

### 2.1 States of a month

| State | Meaning | Leaves by |
|---|---|---|
| `open` | the default for every month | `close` (to `closed`) |
| `ready` (derived, not stored) | open, every blocking item done or waived, and today is on or after the 8th of M+1 | `close` |
| `closed` | closed by a person; the books modules refuse changes that touch M; a fingerprint of the month's figures is stored | `reopen` with a reason (to `open`) |
| `changed` (derived) | closed, but a figure outside the books modules (cash book, invoices, receipts, shifts) no longer equals the fingerprint | `reopen`, fix, close again |

Items are computed from the slices at call time; only the manual confirmations, the waivers, the close and the
reopen are stored (`monthend` module, [close.md](wave4/close.md)).

## 3. Shape

```
                    ┌─ bankbook (pure): accounts, statements, bank lines
books (new) ────────┼─ recon (pure): matches of money (bank lines, cash entries) to documents
  0x1000, slices    ├─ fiscal (pure): fiscal devices, their monthly report figures
  56..59            └─ monthend (pure): confirmations, waivers, close, reopen, supplier classes; watch → notify
staff (changed) ──── contracts (pure, new): labour contracts, position roles, schedule approvals; watch → notify
money (changed) ──── sales: per night, per register, before/after midnight split and hourly buckets (S3, S4)

booktool   (family `books`)     statements in, lines, matching, suggestions
closetool  (family `monthend`)  checklist, fiscal reports, profit and loss, export, close
labourtool (family `labour`)    contracts, labour report, coverage, schedule approval, export

outside clubd:
  papers reader = the wave 3 invoice reader, extended: statement files, fiscal report scans, Datecs month summaries
  pack program  = a subcommand of the reader: builds the accountant's package from `monthend.export` and the mirror
  fiscal-month  = the Datecs month summary (close.md 4.5): sums the Z journals the existing collector stored;
                  no device access
```

- **books** is a new subsystem: it keeps what the month's papers say and how money is explained. It reads the
  other subsystems' slices through their selectors and writes only its own slices (and `NOTIFY_RAISE`).
- **recon** treats both bank lines and cash ledger entries as *money*, and invoices, payment requests and reasons
  as *explanations*. One match is a balanced group of both. That one model covers partial payments, one transfer
  for several invoices, fees, transfers between own accounts, card settlements, payouts, cash deposits and
  **undocumented expenses** (section 6).
- **contracts** (in `staff`) holds the declared labour contracts; the labour report is computed from the shifts the
  team already records.
- No new adapter: statements come as files (section 5). `APP_ADAPTERS_MAX` stays 4.

## 4. Ids, budgets and limits

| Subsystem / module | Type base | Type ids | Slice | Types |
|---|---|---|---|---|
| books / `bankbook` | `CLUB_BASE_BOOKS = 0x1000` | commands 0x1000..0x1003, facts 0x1040..0x1044 | `CLUB_SLICE_BOOKS + 0` = 56 | 9 |
| books / `recon` | same | commands 0x1010..0x1012, facts 0x1050..0x1053 | 57 | 7 |
| books / `fiscal` | same | commands 0x1020..0x1021, facts 0x1060..0x1062 | 58 | 5 |
| books / `monthend` | same | commands 0x1030..0x1033, facts 0x1070..0x1074 | 59 | 9 |
| staff / `contracts` | `CLUB_BASE_STAFF` (0x0600) | commands 0x0610..0x0612, facts 0x0650..0x0653 | `CLUB_SLICE_STAFF + 1` = 21 | 7 |

`kit.h` gains `CLUB_BASE_BOOKS = 0x1000` and `CLUB_SLICE_BOOKS = 56` (the last free range of four slice ids;
`CLUB_SLICE_ROOT` 60 stays). Books uses 30 of a budget of 40 types; contracts 7.

Counted on `main` today (2026-12-01, from the module tables): 199 event types of `HUB_MAX_TYPES` 256, 18 modules of
`HUB_MAX_MODULES` 24, 26 folds of 40, 24 reactors of 40, 71 tools of `APP_TOOLS_MAX` 96, 26 slices using 16.5 MiB of
`APP_SLICE_BYTES` 32 MiB. Wave 4 adds:

| Limit | Today | Wave 4 adds | After | Cap | Change |
|---|---|---|---|---|---|
| event types | 199 | 37 | 236 | 256 | raise to 320 (T401-caps), so wave 5 has room |
| modules | 18 | 5 | 23 | 24 | raise to 32 (T401-caps) |
| folds / slices | 26 | 5 | 31 | 40 | none |
| reactors | 24 | 7 (5 command reactors, 2 watches) | 31 | 40 | none |
| tools | 71 | 26 | 97 | 96 | raise to 128 (T402-registry) |
| families | 12 | 3 | 15 | - | none |
| slice memory | 16.5 MiB | about 5.6 MiB (bankbook 1.9, recon 2.6, fiscal 0.08, monthend 0.25, contracts 0.03, sales +0.55) | about 22 MiB | 32 MiB | none |
| tick weight | 18 | 4 (`monthend.watch` 2, `contracts.watch` 2) | 22 | 32 | none |

`RXW_MAX_TYPES` (`lib/rt/rxwire`) moves with `HUB_MAX_TYPES`; `HUB_INDEX_BYTES` (8,192) still holds 320 types
(16 + 10 × 320 + 2 × in-entries).

## 5. Data sources and how each enters

| Source | Format available (research, section 13) | How it enters | Notes |
|---|---|---|---|
| **Paysera** business account | PDF and XLS from the web bank (Paysera's own page); ISO 20022 XML per a third-party FAQ (unverified); a Wallet API with a statements scope that Paysera support must grant; PSD2 access needs a licensed provider | **file import**: the owner downloads; the papers reader parses the XLS (or XML when offered) and attaches the PDF | **no API integration**: the account closes soon, and the API needs credentials granted by support. Download every month of history in PDF and the machine-readable format **before** asking to close (section 7.1) |
| **Viva** wallet | portal: monthly account statement (PDF, XLS), MT940, "Wallet Transactions" report (Excel, also offered as CSV); API `accounttransactions/Search` needs Data Services access, which the venue's credentials do not have today (`invalid_scope`) | **file import** of the Wallet Transactions export (CSV or XLSX), the PDF attached; card-sale credits and their per-sale fees are summed per day (ruling 6) | when Data Services is granted, the wave 3 adapter's `ACCOUNT_TXNS` operation can feed the same `bankbook` lines (task T41x-vivalines, later) |
| **another bank** active in a month | camt.053 or MT940 preferred, then CSV/XLS, then PDF | file import, or typed by a person for a few lines (`source` typed) | the account registry has open and close days (section 7) |
| **Datecs** fiscal devices (2 today: door, bar), two reports per month | every receipt and every daily Z report is a document the device serves by number over its LAN API; the existing collectors already pull them with GET requests only and keep the raw journals (section 13). A Z journal holds the day's payment types (cash, card) and turnover, rate and VAT per group, so the month's two reports are the sum of its Z reports; a periodic report a person prints also lands in the journal | **automatic, no device access**: `fiscal-month` (close.md 4.5) reads the stored journals and writes a month summary per device; the reader submits it as `zsum` (and a printed periodic report as `printed`) | `clubd` does **not** mirror Datecs receipts (they never pass through I-Cash): the check is the Z sum itself, Z numbers continuing from the previous month, and a printed report agreeing with the sum |
| **Daisy SmartPro** fiscal devices (3 today: door, bar, a third), two reports per month | the device prints a short periodic fiscal-memory report (Н-18 appendix 1, section III item 7; VAT groups, not payment types) and, if its menu offers one, a report by payment type for a range; I-Cash's client API has no report method and its back office reports come from its own records; no Daisy protocol client exists | **scan**: the owner prints on or after the 8th, scans into Drive; the reader extracts about ten figures with the same two-extractor scheme as invoices and submits them as `printed`; a person checks flagged figures | `clubd` compares each figure with the receipts it mirrors from I-Cash (S3) per register kind and shows differences |
| **paper invoices** | scans and phone photos | wave 3 unchanged: Drive inbox, the reader | the month checklist adds the person's confirmation that the paper pile of M is scanned |
| **cash** | the cash ledger (wave 2) | unchanged; each cash entry taken out is explained in `recon` | undocumented expenses are cash (or bank) money explained as `undocumented` |
| **shifts** | `staff/shifts` (wave 2) | unchanged; times fixed by the manager become the attendance | labour contracts are new (`contracts`) |
| **payroll** (ТРЗ) | done by the accountant | salary and contribution payments are bank lines explained as `salary` / `tax` | the accountant receives the worked hours (package part `staff_hours`) |

`clubd` still never reads a file, never talks to Drive and never runs a model (wave 3 ruling). Files are parsed by the
papers reader on the workstation, which submits fields through tools as the invoice reader does.

## 6. The matching model

### 6.1 Words

- **Money**: a bank line (one row of a statement, signed: in +, out −) or a cash ledger entry (in +, taken out −).
- **Explanation**: an invoice, a payment request, or a **reason** (fee, card income, salary, tax, owner, own
  transfer, refund, undocumented, other).
- **Match**: a group of money and explanations whose **signed amounts add up to zero**. Each member carries an
  *allocation*: how much of its money or document this match uses.

Sign rule: money members carry the sign of the money; explanation members carry the opposite sign of the money they
explain. An invoice that money paid is `+`; a credit note refunded to us is `−`; card income received is `−`; a
fee taken from us is `+`.

### 6.2 Cases

| Case | Members (example) | Notes |
|---|---|---|
| one transfer pays one invoice | line −245.80, invoice +245.80 | |
| one transfer pays three invoices | line −900.00, invoices +300.00 each | |
| two transfers pay one invoice (partial) | line −400.00, line −600.00 (next month), invoice +1000.00 | the first match is `line −400, invoice +400`; the second `line −600, invoice +600`. An invoice can be allocated across matches; it is settled when its allocations reach its gross in euro |
| fee inside the transfer | line −246.10, invoice +245.80, reason `fee` +0.30 | some banks book the transfer fee as its own row instead (next case) |
| a fee row | line −0.30, reason `fee` +0.30 | `apply_suggestions` matches these without a person |
| card settlement (Viva credits card sales) | line +912.40 (one day, summed), reason `card_income` −912.40 for night N | the night's fiscal receipts are the document; `bank` already compares card money with receipts per night |
| transfer between own accounts | line −500.00 (Paysera), line +500.00 (Viva) | no explanation; both sides are money |
| payout from Viva to a bank | as above | |
| cash deposited into a bank | cash entry −1000.00 (taken out), line +1000.00 | |
| cash withdrawn | line −200.00, cash entry +200.00 | |
| invoice paid in cash | cash entry −32.50, invoice +32.50 | wave 3's invoice link to the cash entry is kept in step (books.md 7.7) |
| invoice paid through a payment request | line −512.40, request (reference, 0.00), its invoices +512.40 | the request is a reference member; the amounts sit on its invoices; the request is marked paid in step |
| salary, social contributions, taxes | line −612.00, reason `salary` +612.00 (person) | the payroll is the accountant's; the bank line is the evidence |
| a shift paid in cash without documents | cash entry −80.00, reason `undocumented` / `shift pay` +80.00 (person, night) | **undocumented expense**; never in the package |
| money in from the owner (loan, capital) or out to the owner | line +2000.00, reason `owner` −2000.00 | |
| anything else | reason `other` with a note | |

### 6.3 Rules

1. A match has at least one money member, at most 32 members, and is **balanced** when its signed sum is 0.
2. A money member's allocations, over all live matches, never exceed its amount; it is **matched** when they equal
   it. An invoice's allocations never exceed its gross in euro (wave 3 `invoices_to_euro`); a request's never
   exceed its amount.
3. A match is never edited. A wrong one is **dissolved** (with a reason) and matched again. A dissolved match
   stays listed.
4. A match that touches a closed month cannot be added to or dissolved.
5. Nothing is matched by itself. `suggest` proposes; a person (or an agent acting for one) applies. Only
   suggestions of the kinds that cannot be wrong in a way that matters (a fee row, a card settlement of one day,
   an own transfer with exactly one counterpart, a cash deposit with exactly one ledger entry) are applied in bulk
   by `apply_suggestions`, which a person calls for a month.
6. `recon` owns "money X is explained by Y". The wave 3 links stay the operational truth for payments in progress
   (an invoice's link to a request or a cash entry, a request's paid mark); `booktool` keeps them in step when a
   match completes (books.md 7.7), so the unpaid-invoice and overdue-request notifications stop.

## 7. Bank accounts that open and close

### 7.1 Paysera, now

1. **Before asking Paysera to close**: the owner downloads every month since the account opened, as PDF and as XLS
   (and ISO 20022 XML if the statement page offers it), into the Drive month folders, next to the statements already there. Ask Paysera support in writing whether statements stay available after closing (the
   closing guide says nothing; research section A3).
2. Move every payment that still arrives there first: the door Datecs device's card terminal settles into this
   account (question 18).
3. Move the balance to the main account (an own transfer: two lines, one match) and close.
4. In `clubd`: `books.set_account` with `closed_date` = the day of closing. The last statement must end on that day
   with a closing balance of 0.00; otherwise the month shows "closed account not at zero".

### 7.2 The rule

An account has `opened_day` and `closed_day` (0 while open). It is **active in M** when its range overlaps M. For each
active month the statements must cover the days `max(first of M, opened)` to `min(last of M, closed)`. A line outside
the account's range is refused (`NOT_ACTIVE`). A closed account stays listed for ever; its history is kept. An account
that is opened again is a new account (new id, same IBAN allowed).

## 8. Profit and loss

`monthend.pnl` computes both views at call time from the slices; nothing is stored except the close fingerprint.

**Accounting P&L of M** (what the documents support):

| Line | Source | Basis |
|---|---|---|
| sales, net of VAT | fiscal report figures per device, all vendors (`fiscal_register_month`: Daisy printed reports, Datecs Z sums; turnover of groups Б, В, Г net of the VAT their printed rates give); where a Daisy report is missing, the mirrored receipts (labelled so) | fiscal days of M |
| tips collected (group А) | fiscal group А (the tip line) | shown apart, not as sales: tips are passed to staff (owner's question 6) |
| purchases by class | invoices of M (net when the company is VAT registered, gross otherwise; credit notes negative), grouped by the supplier's class (`monthend.set_supplier_class`, by EIK; unclassified shown as such) | tax event date |
| fees | bank lines explained `fee` | booking day |
| salaries and contributions | bank or cash money explained `salary`, `tax` | booking day / night |
| **result** | sales − purchases − fees − salaries and contributions | |

**Real P&L of M** = accounting result − **undocumented expenses** of M (money explained `undocumented`, by class:
shift pay, purchases without invoice, other). It also shows, for information only: shift pay owed by the shifts of M
(`shifts` pay) against shift pay paid (cash explained as shift pay), and card income the bank received against the
receipts (`bank`). Undocumented expenses and the real P&L appear only in `monthend.pnl` with `view` `real` or
`both`; they are never part of `monthend.export` (ruling 9).

Purchases are counted once, whatever paid them (an invoice paid in cash and matched to a cash entry is a purchase,
not also a cash expense). Money explained by an invoice is not an expense line of its own.

## 9. Labour records

### 9.1 What the law asks (research section D; Bulgarian Labour Code, КТ; working-time ordinance, НРВПО)

- A part-time contract (КТ art. 138) of 4 h a day is 20 h a week. Bar nights of 6 to 9 hours fit only under
  **summarised working time** (СИРВ, КТ art. 142): reference period 1 to 4 months, shift at most 12 h, week at most
  56 h, and the period total within the norm = working days × contract hours (НРВПО art. 9б). Night hours
  (22:00–06:00) of a shift with 4 h or more of night work count × 8/7 against the norm (НРВПО art. 9а(4)).
- A **named schedule** for the whole period is approved and shown to the staff **before** the period starts, and kept
  3 years (НРВПО art. 9а); it may change only when circumstances change.
- Work outside the agreed time by a part-time worker may make the contract count as full time (КТ art. 138(4)).
  Overtime under СИРВ is the excess over the norm at the end of the period (НРВПО art. 9г).
- Rest: 12 h between shifts (КТ art. 152), 36 h a week under СИРВ (art. 153), no two consecutive shifts (art.
  141(5)). Night workers need a medical check (art. 140а).
- Inspectors ask for contracts and their register entries, the schedules, the internal rules, attendance and
  payroll (КТ art. 402, 403а). Admitting someone to work without a contract is fined (КТ art. 414(3)).

### 9.2 What wave 4 produces

- `contracts`: each declared person's contract (kind, daily minutes, start and end, reference period, register entry
  date, night-work medical check date, break), the shift positions that count as bar or door staff, and the
  approval of each month's schedule (who, when, and a fingerprint of the planned shifts).
- `labour.report`: per person per week: shifts with start and end, hours, night hours, converted hours, rest
  gaps; per reference period: norm, worked, idle time or excess; findings with the rule broken.
- `labour.coverage`: per night: turnover and receipts per hour (from S4), the declared staff on shift per hour, and
  the staffing rule below. S4 holds the receipts `clubd` mirrors (the Daisy tills through I-Cash); receipts rung on
  a Datecs device are not counted until a later wave mirrors them (question 14), and the report says so.
- `labour.export`: the named schedule and the attendance of the declared staff for a month, as CSV for the package.

### 9.3 The staffing rule (the owner's call; proposed)

For every bar night, per clock hour from the first to the last receipt, with the declared bar staff of that hour
(people with a contract, or the owner, on a shift whose position counts as bar and whose time covers at least half
of the hour):

1. **Presence**: an hour with a bar receipt has at least one declared bar person on shift. Same for the door.
2. **Load**: declared bar staff ≥ ⌈bar receipts in the hour ÷ 45⌉ — one person rings up about 45 receipts an hour.
3. **Turnover**: bar turnover of the night ÷ declared bar staff-hours ≤ 300.00 EUR.

The numbers (45 receipts, 300.00 EUR) are constants the owner sets (owner's question 8). Why this rule: it is
explainable to an inspector in one sentence per line, it uses only records the fiscal devices and the schedule
already prove (receipt times are on every fiscal receipt), and it flags the nights a reviewer would ask about. No law
sets a ratio of staff to turnover (research D6); this is an internal control.

### 9.4 Truthfulness (ruling 10)

The labour records are built **only from the shifts as recorded**, with the person who worked each one. No tool
moves a shift to another person, invents a shift, or produces a schedule or attendance that differs from the
recorded shifts. Shifts worked by someone without a contract are listed in the owner's view of the report as
**not declared**, with the coverage they leave once they are taken out. The remedy for a night that fails the rule
is a declared person on the shift (a contract, the owner, a fill-in with a contract), not a different record.

## 10. Notifications

New kinds, raised by the owning watch reactor, at most one per tick each (wave 3 section 3). Values are the type base
of the raising subsystem plus a number; the lead adds them to `alerts.h` with the raising task.

| Kind | Value | Raised by | When | Subject |
|---|---|---|---|---|
| `NOTIFY_KIND_STATEMENT_MISSING` | 0x1001 | `monthend.watch` | from the 3rd of M+1: an account active in M not covered (and not waived) | byte 0 account, bytes 1..4 month (first day, i32 LE) |
| `NOTIFY_KIND_FISCAL_MISSING` | 0x1002 | `monthend.watch` | from the 8th: a device active in M without both reports | byte 0 device, bytes 1..4 month |
| `NOTIFY_KIND_UNMATCHED` | 0x1003 | `monthend.watch` | from the 9th: M has money not matched (bank lines, cash taken out) | bytes 0..3 month |
| `NOTIFY_KIND_MONTH_OPEN` | 0x1004 | `monthend.watch` | from the 11th: M is not closed | bytes 0..3 month |
| `NOTIFY_KIND_CLOSED_CHANGED` | 0x1005 | `monthend.watch` | a closed month's figures no longer equal its fingerprint | bytes 0..3 month, byte 4 the close count |
| `NOTIFY_KIND_LABOUR_FINDING` | 0x0601 | `contracts.watch` | a recorded shift of the last 14 nights breaks a blocking labour rule | bytes 0..3 person, bytes 4..7 week (Monday, i32), byte 8 rule |
| `NOTIFY_KIND_SCHEDULE_UNAPPROVED` | 0x0602 | `contracts.watch` | from the 25th of M−1: the schedule of M is not approved | bytes 0..3 month |
| `NOTIFY_KIND_COVERAGE` | 0x0603 | `contracts.watch` | a final bar night of the last 14 fails the staffing rule | bytes 0..3 night |

## 11. Tool families

Three new toolsets, appended to `app_toolsets` and to the families (wave 3 families.md rules: one tool per family,
an `action`, old names visible in parentheses, description at most 2,048 bytes):

| # | Family | Toolset | Title | Actions |
|---|---|---|---|---|
| 12 | `books` | `booktool` | Bank books | `accounts`, `set_account`, `submit_statement`, `submit_lines`, `lines`, `suggest`, `apply_suggestions`, `match`, `unmatch` |
| 13 | `monthend` | `closetool` | Month end | `status`, `confirm`, `devices`, `set_device`, `submit_fiscal_report`, `fiscal`, `set_supplier_class`, `pnl`, `export`, `close`, `reopen` |
| 14 | `labour` | `labourtool` | Labour records | `contracts`, `set_contract`, `set_role`, `report`, `coverage`, `approve_schedule`, `export` |

Who calls what: the papers reader calls `books.submit_statement`, `books.submit_lines`,
`monthend.submit_fiscal_report` and `monthend.export` (the pack); people and agents call the rest. Everyone signed
in may call every action, as today; the owner's view (`pnl` with `view` `real`) is not restricted by the server
(owner's question 11).

## 12. Outside `clubd` (private repository, and the Datecs month summary)

**Papers reader** (extension of the wave 3 invoice reader, same identity, same timer):

1. Routes a new file by name and content: Viva wallet transaction exports (CSV, or the New Reports XLSX), Viva
   monthly statements (PDF), Paysera statements (XLS, XML, PDF), other banks
   (camt.053, MT940); fiscal report scans; everything else as today (invoices).
2. Statements: marks the file `not_an_invoice` (reason "bank statement"), parses rows, folds Viva card-sale credits
   and their per-sale fees per local day and subtype (ruling 6), computes `bank_ref` (books.md 4.1) and submits the
   statement and its lines. A PDF of the same account and period is attached as the statement's `file`.
3. Fiscal report scans: marks the file `not_an_invoice` (reason "fiscal report"), extracts the figures with both
   local extractors, checks them (groups add up to the total; VAT of Б = 20/120 of its turnover within a cent; cash
   + card + other = total), submits them with the fields that disagree flagged; a person confirms those in
   `monthend.fiscal`.
4. Datecs month summaries: reads the `datecs-<serial>-<YYYY-MM>.json` files `fiscal-month` wrote (close.md 4.5),
   maps each serial to its device with `monthend.devices`, and submits both kinds with `source` `zsum` (and the
   printed periodic report, when present, with `source` `printed` and no file). It refuses a summary whose device is
   unknown or is a mirrored one.
5. Never writes to Drive and never deletes. Its tests use invented files.

**Datecs month summary** (`fiscal-month`, close.md 4.5): runs on the workstation that already pulls the Datecs
journals, after the collector's pull, from the 1st of M+1 (and again on demand). It reuses the proven parser and
grammar; it never talks to a device, never prints, and logs counts only.

**Pack program** (`./run.sh pack YYYY-MM`): refuses an open month; calls `monthend.export` for each part (CSV, paged)
and copies the source files from its read-only mirror by the Drive ids `clubd` holds; writes the package under
`/data/invoice-reader/packs/<YYYY-MM>/`; prints a summary. A person uploads or sends it, then calls `monthend.confirm`
`package_sent`. Package layout (names are ASCII; `<label>` is the account or device label):

```
<YYYY-MM>/
  00-manifest.txt                        what is inside: counts, sums, the close fingerprint, open items (none when closed)
  01-bank/<label>-<YYYY-MM>.pdf          statement files as downloaded (original names listed in the manifest)
  01-bank/bank-lines-<YYYY-MM>.csv       every line of every account, with its match (invoice numbers, reason)
  02-fiscal/<label>-payments-<YYYY-MM>.pdf, <label>-vat-<YYYY-MM>.pdf   Daisy scans
  02-fiscal/<label>-z-<YYYY-MM>.txt      Datecs: the month's Z journals (and a printed periodic report), from fiscal-month
  02-fiscal/fiscal-<YYYY-MM>.csv         per device: VAT groups, payment types, the receipts cross-check
  03-purchases/<YYYY-MM-DD>-<EIK>-<number>.<ext>   the month's invoice files, renamed
  03-purchases/purchases-<YYYY-MM>.csv   invoice register: number, dates, supplier, EIK, net, VAT, gross, currency, how paid
  04-cash/cash-<YYYY-MM>.csv             cash entries with a document, the counts, and one line "cash without documents" with the net amount (owner's question 5)
  05-staff/schedule-<YYYY-MM>.csv, hours-<YYYY-MM>.csv   declared staff only: named schedule, hours, night hours
```

CSV: UTF-8 with a byte order mark, `;` separated, decimal point `.`, dates `YYYY-MM-DD`, one header row (owner's
question 10 asks the accountant).

## 13. Research findings (public sources, 2026-12-01)

Full notes with every link: `/data/simple-cache/D400-monthend/research-banks.md` and `research-bg.md` (scratch).
The ones the design rests on:

| Finding | Source | Sure? |
|---|---|---|
| Paysera web statements download as PDF or XLS | paysera.com/v2/en-GB/blog/download-statements | yes ("XSL" on the page) |
| Paysera ISO 20022 XML statements | xolo.io FAQ (third party) | **unverified** |
| Paysera Wallet API `GET /wallet/{id}/statements` needs a statements scope granted by support; MAC auth | developers.paysera.com/api/wallet/get-wallet-statements | yes; whether a small business gets the scope: **unverified** |
| Paysera says nothing on statements after closing | paysera.com/v2/en-GB/blog/close-paysera-account | yes (absence) |
| Viva portal: monthly account statement (PDF/XLS), MT940, Wallet Transactions report (Excel, columns listed) | developer.viva.com tutorials: classic-reports, new-reports | yes |
| Viva `accounttransactions/Search` needs Data Services scope; our credentials get `invalid_scope` | developer.viva.com account-api; private notes | yes |
| Viva monthly commission invoice under Reports > Monthly Invoices | euhelp.viva.com (Greek market text) | **unverified** for Bulgaria |
| Devices make a Z report per calendar day at 23:59:59 | Н-18 art. 39(1) | yes |
| A periodic report (short or detailed) by date or Z range lists turnover and VAT per group, not payment types | Н-18 appendix 1, section III items 6–7 | yes |
| Monthly periodic report and the reports book are mandatory only for fuel systems since 2019 | Н-18 art. 39(5), 41 | yes |
| Storno for operator error allowed until the 7th of the next month | Н-18 art. 31(4) | yes |
| VAT groups: А exempt/0 %/outside VAT, Б 20 %, В fuel, Г 9 %; Д–З undefined | Н-18 art. 27(1) | yes |
| 9 % for restaurant service ended 31.12.2024 and never covered alcohol | ЗДДС § 15д | yes (no 2026 reinstatement found) |
| VAT sales report for receipts, monthly, into the sales ledger | ЗДДС art. 119, 124 | yes |
| Part-time work outside the set time can make the contract full time | КТ art. 138(4) | yes |
| СИРВ: period 1–4 months, 12 h shift, 56 h week; norm = working days × contract hours; night × 8/7 | КТ art. 142; НРВПО art. 9а, 9б | yes; part-time with СИРВ has **no explicit inspectorate opinion** |
| Named schedules approved before the period, kept 3 years | НРВПО art. 9а | yes |
| Night supplement at least 0.15 % of the minimum wage (620.20 EUR in 2026) per night hour | НСОРЗ art. 8 | yes; rounding **unverified** |
| Contracts go into the Employment Register (since 01.06.2025, replaces the art. 62(5) notice) | КТ art. 62(3) | yes |
| No legal staff-to-turnover ratio | research D6 | yes (absence) |
| I-Cash is made by Online Services Ltd; its period and operator reports exist on the device; archive or export to accountants not documented | icash.bg | **unverified** beyond that |
| I-Cash's client API (24 methods: catalogue, operations, documents) has no fiscal report method; its back office reports sales, items, stock, margin and payment methods from its own records; the КЛЕН can be extracted by the device's service provider | I-Cash API PDF (private notes); icash.bg/faq | yes |
| No public protocol or report documentation found for the Daisy SmartPro; Daisy's PC protocol is documented for other models (FX 1300) by integrators | web search, 2026-12-01 | **unverified** for SmartPro |
| Datecs BlueCash Fiscal Service API v3: `GET /status`, `GET /documents-by-date`, `GET /document-info?number=` (any document with its journal), `GET /fiscalday?number=` (one Z day from fiscal memory: gross by tax group, read only); `POST /fiscalday` closes the day (Z) and `periodical-report`, `periodicalreports`, `fm-reports-print` print | the owner's data-ingestion repository (API notes, Postman collections) | yes (in daily use) |
| Proven Datecs code, read only: two collectors that gap-fill documents by number over GET (a Python one in daily use by the staff bot; a Rust one with a typed four-GET client, at most 2 requests in flight, a structural guard against POST and print routes, a simulator, and a parser of sales, Z, X and periodic reports with payment and VAT lines, tested on anonymised real fixtures); reconciliation: receipt lines = receipt total, receipts = Z turnover, Viva card = fiscal card per night | data-ingestion; the club-apps repository (tasks T162–T169, T175 merged) | yes; the Rust collector is not yet run unattended against the real devices |
| Datecs Z journals print payment lines (cash in EUR, debit card) and, per group, rate, turnover and VAT; the devices are programmed А 0 %, Б 20 %, В 20 %, Г 9 %; 2026 Z reports carry turnover only in А and Б | the stored journals (counts only) | yes |

## 14. Rulings

1. **No bank adapter in wave 4.** Statements enter as files through the papers reader. Paysera closes; Viva's
   account transactions API is not granted; a file import serves both and any future bank.
2. **One subsystem `books`** holds statements, lines, matches, fiscal reports and the month state; it takes the last
   free slice range (56..59). Labour contracts live in `staff`.
3. **Money is bank lines and cash entries; one match model explains both** (section 6). Undocumented expenses are
   money explained `undocumented`; no separate store.
4. **Month membership** is fixed by section 2's table. Bars nights stay noon to noon; fiscal figures use calendar
   days (S3 gives the split at midnight).
5. **The books modules refuse changes in a closed month** (`CLOSED`). Modules outside books are not changed to
   refuse; a closed month whose outside figures change is flagged (`changed`, notification) and must be reopened.
6. **Viva card-sale credits and their per-sale fees are summed per local day and subtype** by the reader before
   submitting (one line, `rows` = the count, flag `AGGREGATE`); every other row is one line. The source file holds
   the detail and goes into the package.
7. **Lines are immutable.** The same `(account, bank_ref)` with other content is refused (`CHANGED`); a wrong import
   is fixed in the reader and the statement re-submitted only for lines not yet held. (A wrong line in an open month
   can be neutralised by matching it with reason `other` and a note; deleting is a later feature if ever needed.)
8. **Close checks readiness in the tool**, at call time, from every slice; the `monthend` reactor checks only that
   the month is open, the day is on or after the 8th of M+1, and stores the fingerprint the tool computed.
9. **The accountant's package contains documented records only**, plus one line for the month's cash without
   documents as a single net amount (owner's question 5). The real P&L and the undocumented details never leave
   `monthend.pnl`.
10. **Labour records are truthful** (section 9.4). The software flags; it never rewrites who worked.
11. **Wave 3 links are kept in step by `booktool`**, using existing commands (`invoices.set_payment` with
    `INVOICES_PAID_BY_LEDGER` or `INVOICES_PAID_ELSEWHERE`, `payreq.mark_paid`). No wave 3 module changes in wave 4
    except `sales` (S3, S4).
12. **No wave 4 program talks to a fiscal device.** Datecs figures come from the journals the existing collector
    already stores; nothing prints a report, and nothing sends a POST to a device. Daisy figures come from scans.

## 15. Open questions for the owner (each with a recommendation)

1. **Paysera history.** Download every month now, PDF plus XLS (and XML if offered)? *Recommended: yes, before the
   closing request; ask support in writing about access after closing.*
2. **Other accounts.** Which other accounts were active since the start of the books (a bank, the Viva BGN wallet)?
   *Recommended: register every one with its open and close days; the empty BGN wallet gets a zero statement per
   month or a standing waiver.*
3. **Daisy fiscal reports.** Can the Daisy SmartPro tills print a periodic fiscal-memory report for a date range,
   and a report by payment type for a range? *Recommended: try once on each device on the 8th; if there is no
   payment-type report, waive the payments report per Daisy device (close.md 5.1) and the accountant takes the
   payment split the package's `fiscal` CSV adds up from the mirrored receipts.* For the Datecs devices the Z sums
   give both reports with nothing printed.
4. **VAT registration.** Is the company VAT registered? *Recommended: assume yes (the supplier invoices it receives
   carry its BG VAT number, and receipts carry 20 % in group Б); purchases count net of VAT in the accounting P&L.*
5. **Cash without documents in the package.** The cash book the accountant keeps will not equal the counted cash.
   *Recommended: the package states the net difference as one line, so the accountant books it (for example as an
   owner's withdrawal) instead of finding it later; the details stay out.*
6. **Tips.** Group А (the tip line) is passed to staff. *Recommended: show tips apart from sales in both P&L views;
   the accountant decides how they are booked and paid out.*
7. **Barmen pay.** Are the three barmen paid a salary by bank (payroll) and also cash per shift? *Recommended: bank
   salary lines explained `salary`; cash per shift explained `undocumented` / `shift pay` unless a payroll document
   covers it.*
8. **The staffing rule.** Accept presence + 45 receipts per person-hour + 300.00 EUR per person-hour? *Recommended:
   yes for a first month; tune after seeing a month of coverage.*
9. **The second fill-in.** What contract does the fill-in who is not the owner have? *Recommended: a part-time
   contract like the barmen, so their shifts are declared; until then their shifts show as not declared.*
10. **CSV format for the accountant.** `;`, decimal point, ISO dates? *Recommended: ask the accountant once; the
    pack program can switch to DD.MM.YYYY and decimal comma.*
11. **Who sees the real P&L.** Everyone signed in can call every tool today. *Recommended: accept for now (the team
    is small); a role check is a later wave.*
12. **Target days.** Statements by the 3rd, paper invoices by the 5th, fiscal reports on the 8th, matching by the
    9th, close by the 10th? *Recommended: yes; they are constants in `monthend`.*
13. **Summarised working time.** Is СИРВ introduced by order and in the internal rules, and with which reference
    period? *Recommended: yes, 1 month (simplest to check and to plan); confirm with the accountant, who does
    payroll.*
14. **Datecs receipts in `clubd`.** Datecs sales reach the P&L and the fiscal check only as month sums; nights,
    the staffing rule and the cash-to-receipts views see the Daisy tills only. *Recommended: accept for wave 4; if
    the Datecs devices stay in use after the move to the Daisy tills, a later wave mirrors their receipts into
    `sales` from the same stored journals.*
15. **Which Datecs collector feeds the summary.** The Python pull the staff bot uses daily, or the Rust collector
    (typed GET-only client, structural guard, simulator-tested, not yet run unattended on the real devices)?
    *Recommended: the summary reads whichever store is current (same file layout); keep the daily pull until the
    orchestrator has run the Rust collector on the real devices, then switch.*
16. **The printed Datecs periodic report.** Does the accountant want the device's own periodic report on paper, or
    do the Z sum and the Z journals in the package do? *Recommended: the Z sum and journals; if a printed one is
    wanted, a person prints it from the device menu (it then enters automatically from the journal). Wave 4 code
    never prints.*
17. **The third Daisy till and retired devices.** Is the third till fiscalised and in use? Are the Datecs devices
    staying, and until when? *Recommended: register every fiscalised device with its first day; a device not used
    in a month still needs its reports (a zero periodic report, or a zero Z sum) or a waiver; set `to_date` only
    when the device is deregistered.*
18. **The door Datecs card terminal and Paysera.** The door device's built-in card terminal settles into the Paysera
    account that is closing. *Recommended: move its settlement to the account that stays (or retire it) before
    asking Paysera to close (section 7.1).*

## 16. Implementation tasks

A task starts when the tasks it names are merged. Each touches only its paths. Contract files fix the names.

| # | Task | Paths | After | What | Useful alone |
|---|---|---|---|---|---|
| 0 | owner: Paysera download | Drive | - | section 7.1, now | yes: the history is safe |
| 1 | T401-caps | `lib/rt/rxwire/**`, `systems/club/base/hub/**`, `systems/club/base/kit/**` | - | `RXW_MAX_TYPES`/`HUB_MAX_TYPES` 256 → 320, `HUB_MAX_MODULES` 24 → 32, `CLUB_BASE_BOOKS`, `CLUB_SLICE_BOOKS`; tests that pin them | - |
| 2 | T401-eutime | `lib/fmt/eutime/**` | - | `eutime_month_first`, `eutime_month_next`, `eutime_month_days`, `eutime_weekday`, `eutime_week_monday` (close.md 2) | - |
| 3 | T400-fix | `plan/wave4*`, stub headers of every wave 4 module | review | headers and stubs as the contracts fix them | - |
| 4 | T401-bankbook | `systems/club/books/bankbook/**` | 1, 2, 3 | books.md 3, 4 | with 5a: statements and lines in |
| 5a | T401-booktool-in | `systems/club/books/booktool/**` (submit and list actions) | 4 | books.md 7.1–7.5 | yes: the reader can import Paysera and Viva |
| 5b | T400-reader-statements (private) | private repository | 5a, 10 | section 12 items 1–2 | yes |
| 6 | T401-recon | `systems/club/books/recon/**` | 4 | books.md 5, 6 |  - |
| 7 | T401-booktool-match | `systems/club/books/booktool/**` (match actions) | 5a, 6 | books.md 7.6–7.10 | yes: the matching the accountant needs |
| 8 | T400-sales | `systems/club/money/sales/**` | - | close.md 3 (S3, S4) | - |
| 9a | T402-fiscal | `systems/club/books/fiscal/**` | 3, 8 | close.md 4 | - |
| 9b | T402-monthend | `systems/club/books/monthend/**` | 4, 6, 9a | close.md 5, the watch included | - |
| 9c | T402-closetool | `systems/club/books/closetool/**` | 7, 9a, 9b | close.md 6 | yes: checklist, P&L, close |
| 9d | T404-datecs-month | the repository holding the Datecs collector and parser (question 15) | - | close.md 4.5: `fiscal-month`, the month summary from stored journals, reusing the existing Z and periodic report grammar; no network | yes: the Datecs month figures and Z gaps, before `clubd` has `fiscal` |
| 10 | T402-registry | `systems/club/root/app/**`, `tools/mcp-conformance.sh` | 1, then each module as it merges (two rounds: after 5a, after 9c and 12b) | append modules, toolsets, families; `APP_TOOLS_MAX` 96 → 128; tests | - |
| 11 | T402-alerts | `systems/club/notify/alerts/**` | 3 | the eight kinds of section 10 and their words | - |
| 12a | T403-contracts | `systems/club/staff/contracts/**` | 1, 2, 3, 8, 11 | labour.md 3–4 | - |
| 12b | T403-labourtool | `systems/club/staff/labourtool/**` | 12a | labour.md 5 | yes: labour report and coverage |
| 13 | T400-reader-fiscal (private) | private repository | 9c, 9d | section 12 items 3–4 (Daisy scans, Datecs summaries) | - |
| 14 | T400-pack (private) | private repository | 9c, 9d, 12b | section 12, pack program (with the Datecs Z journals) | yes: the accountant's package |
| 15 | T402-deploy (private) | private repository | 10 | memory limit unchanged (22 of 32 MiB); register the accounts and the five devices (vendor, register, mirror); the lead runs the month-end of the first month by hand with the owner | - |

**What ships first and is useful alone:** tasks 1, 2, 3, 4, 5a, 10 (first round) and 5b let the reader import every
Paysera and Viva statement into `clubd`, before Paysera is closed. Tasks 6 and 7 then give the matching the
accountant needs. The fiscal reports, the month close, the P&L and the labour records follow; none of them blocks the
first two.

**Parallel lanes:** 4 → 5a → 6 → 7 (bank); 8 → 9a → 9b → 9c (close); 12a → 12b (labour); 11 any time after 3;
9d any time (it depends only on close.md 4.5 and the existing Datecs code), so the Datecs figures of the first month
are ready before the close lane ends. One
registry task per round keeps `registry.c` conflicts out of the module tasks.

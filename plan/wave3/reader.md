# Wave 3 contract: the invoice reader

*2026-11-30 · T300-invoices · contract designer · binds the implementer of the reader (T300-reader, private
repository) and fixes what `clubd` may expect from it. Revised 2026-11-30 after T300-reader: timer every 30
minutes, family actions (families.md), extractor A on images also for text-layer PDFs, narrowed Claude rule.*

[wave3.md](../wave3.md) sections 1, 4 and 6 and [invoices.md](invoices.md) section 5 (the tools) bind this file.
The OCR and model choices were made in a separate trial (private notes); this file fixes the stages, their order,
what each must decide, and the interface to `clubd`. Model names, file names and thresholds below are configuration
unless a rule says otherwise. This file is public: no folder id, path of ours, account or key appears here, and
every example value is invented.

## 1. Purpose and scope

The reader is a Python program on a workstation with a GPU. It mirrors the invoices folder of Drive with rclone,
submits every new file to `clubd`, reads each file waiting to be read (text layer for digital PDFs, OCR for scans
and photos), extracts the invoice fields with two local extractors and, when they are not sure, Claude as a third,
checks the fields, and submits the reading. `clubd` never sees a file's bytes, only the facts of 3.3 and the fields
of 3.10.

Out of scope: payment, matching to bank or cash (people and `clubd` do that), writing to Drive (the reader has
read-only scope and never moves, renames or deletes a file), splitting multi-invoice scans (a person splits them in
Drive; the parts come back as new files), sales invoices, payroll and HR documents (never mirrored).

## 2. Where it runs and who it is

- One process at a time on the workstation, started by a timer every 30 minutes (`flock` on a lock file; a run
  that finds the lock held exits 0 at once). A run extracts at most `max_documents_per_run` (default 50) documents so
  GPU time stays bounded (outcomes decided by routing alone, 3.5, are not counted); the rest wait for the next run.
- It calls `clubd` as its own person (wave3 4): MCP over HTTPS through the sign-in proxy with its own service
  credential. Every write is attributed to that person in `CLUB_CALLED`. It has no other access to `clubd`.
- Configuration is one private file (TOML) next to the program, mode 0600:

| key | meaning |
|---|---|
| `clubd_url` | the MCP endpoint behind the proxy |
| `clubd_credential_file` | file holding the service credential for the proxy |
| `rclone_remote`, `drive_folder` | the rclone remote (scope `drive.readonly`) and the folder to mirror |
| `mirror_dir`, `state_db`, `audit_dir` | local directories and the state database, mode 0700 |
| `skip_folders` | folder name patterns never mirrored (payroll, HR, accident, sales, statements and the like) |
| `buyer_eiks` | the club's own EIKs, so the buyer is never taken for the supplier |
| `models` | paths and sha256 of the local model files and the pinned inference build |
| `review_threshold` | default 0.70 |
| `claude_env_file`, `claude_key_variable` | the env file on the workstation and the variable name in it that holds the API key |
| `claude_model` | `claude-sonnet-5-5` (owner's decision) |
| `claude_max_pages` | default 6 |
| `claude_daily_cap_usd`, `claude_prices` | the daily spend cap (default 2.00) and the per-million-token input and output prices used to count it |
| `max_documents_per_run` | default 50 |

No key, credential or folder id is ever written to the repository, a log line, the audit files or `clubd`.

## 3. Pipeline

Stages run in this order for each run. A stage that fails for one file records the failure in the state database
and moves on to the next file; only a failure to reach `clubd` or rclone ends the run early (exit code 2).

### 3.1 Mirror

`rclone copy <remote>:<folder> <mirror_dir> --checksum --filter-from <generated filter>` with read-only scope. The
filter includes the top-level inbox files, the year and month folders and their purchase subfolders, and excludes
every folder whose name matches `skip_folders` (the whole subtree). `copy` never deletes locally; a file removed in
Drive stays in the mirror and in `clubd`. Google-native documents (no md5 in Drive) are not copied.

### 3.2 Inventory

`rclone lsjson -R --files-only --hash --hash-type md5 <remote>:<folder>` with the same filter gives per file: `ID`
(Drive file id), `Path`, `Size`, `MimeType`, `ModTime`, `Hashes.md5`. The reader checks the local copy's md5 against
Drive's; a mismatch is copied again next run and not submitted now. Files without an md5 are skipped and logged.

Every call to `clubd` is a `tools/call` of the family tool `invoices` with `action` plus that action's arguments
(families.md section 5): `submit_file` (`submit_invoice_file`, invoices.md 5.2), `list_files`
(`list_invoice_files_to_read`, 5.3) and `submit_reading` (`submit_invoice_reading`, 5.4). The answers are the
member tools' texts, unchanged. The old tool names below name the operations; they are not callable.

### 3.3 Submit new files

For every inventoried file whose (Drive id, md5) the state database has not seen acknowledged by `clubd`, call
`invoices` action `submit_file` (`submit_invoice_file`) with `drive_file_id`, `path` (relative to the folder, cut to
255 bytes on a character boundary), `md5` (lower-case hex), `size_bytes`, `mime_type` and `modified_utc_s` (from
`ModTime`). Both answers "Added invoice <id>" and "Already known: invoice <id>" acknowledge the file and give its
invoice id, which the state database stores against the md5. A refusal is logged and retried next run. The call is
idempotent (invoices.md 5.2), so after a lost state database the reader simply submits everything again.

### 3.4 Work list

`invoices` action `list_files` (`list_invoice_files_to_read`, paged with `offset`) is the authority on what to read;
the reader does not read a file `clubd` does not list. Once a local day, the first run also passes
`include_unreadable` true, so files found unreadable earlier are tried again with the current models. A listed invoice
whose md5 the mirror does not hold is logged and left for the next run.

### 3.5 Route

By MIME kind and content:

| case | outcome submitted (3.10) |
|---|---|
| sheet, document or other kind | `skipped`, reason `<kind> file: not read by the invoice reader` |
| PDF that is encrypted or cannot be opened | `unreadable`, reason says so |
| more than `max_pages` (default 12) pages | `unreadable`, reason `<n> pages: probably several documents; split the file in Drive` |
| PDF or image | continue |

### 3.6 Normalise and choose text or OCR

- PDF pages are rendered at 200 dpi (no lower: the trial lost digits at lower resolution); images get their EXIF
  rotation and, for photos, deskewing.
- **Text layer test** per document: it passes when no page is covered by an image, the text has at least three
  invoice keywords (Bulgarian and English) and no word mixes Latin and Cyrillic letters. Scanner PDFs carry an OCR
  layer that reads Cyrillic as Latin and fail this test by design. Passing documents use their text; failing ones
  are OCRed. The old layer's digits may still serve as one check in 3.8.

### 3.7 Two local extractors

Both produce the same JSON (the fields of invoices.md 3.2 plus each amount per currency, document kind, payment
method as printed, the paid mark), constrained by a JSON schema grammar:

- **A**: a vision-language model given the page images (all pages in one request, at most `vlm_max_pages`, default
  6), also when the text layer passed: B already reads that text, and two text-only calls of the same model would
  agree by construction and make agreement meaningless. Configurable (`vlm_sees_images_for_text_layer`, default
  true).
- **B**: an OCR model's page text (or the text layer), then a language model given that text.

Amounts are asked per currency (EUR, BGN, other); the code, not the prompt, picks the currency: EUR for documents
dated on or after 2026-01-01, BGN before, the other currency when only that is printed. Model files and the
inference build are pinned by sha256 (`models`); a mismatch stops the run (exit code 3).

### 3.8 Resolve and check

Per field, in code:

1. Normalise before comparing: supplier names without quotes, extra spaces and with the legal form written one
   way (ООД, ЕООД, АД, ЕТ …); codes without spaces and upper-cased; dates as days; amounts as cents.
2. Agreement: a field on which the extractors give equal normalised values is agreed.
3. Checks: EIK checksum (9 and 13 digits, invoices.md 3.2; prefer a candidate that passes); the EIK is not one of
   `buyer_eiks`; VAT number = `BG` + EIK for Bulgarian suppliers; IBAN mod-97; net + VAT = gross within 2 cents
   with a VAT rate of 20, 9 or 0 %; issue date not after today + 1 and not before today − 2 years; due date not
   before the issue date; the value appears in the OCR or text layer (digits compared without spaces).
4. Confidence per field, 0..1, from agreement and the checks (the trial's scoring: agreement weighs most; a failed
   check caps the field below the threshold). A field nobody found is absent, not 0.
5. **needs_review** = fields with confidence below `review_threshold`, plus `document_kind` when it is not
   `invoice`, plus every field when the extractors disagree on whether this is an invoice at all.

### 3.9 Claude stage (automatic; owner's decision)

Runs for a document only when a **key field** disagrees between the local extractors (one found it and the other
did not counts as a disagreement) or its confidence is below the threshold. Key fields: `supplier_eik`,
`invoice_number`, `issue_date`, `gross`, and `iban` when the resolved `payment_method` is `bank_transfer` (lead's
decision, 2026-11-30). Other flagged fields, and a disagreement on whether the document is an invoice, go to
`needs_review` for a person without a Claude call. The daily spend cap below is unchanged (2.00 USD).

- Model `claude_model` (`claude-sonnet-5-5`). Input: the rendered page images of the document (at most
  `claude_max_pages`, 6; a document with more pages is not sent and keeps its flags), the OCR or text-layer text,
  and the same JSON schema as 3.7 as structured output; for a digital PDF that passed the text test, the text
  alone. Nothing else about the club is sent.
- Its answer is a **third extractor**: 3.8 runs again over three; a field is accepted when at least two agree and
  its checks pass, and its confidence is recomputed. Fields still below the threshold stay in needs_review for a
  person.
- The key is read at start from `claude_env_file` by `claude_key_variable` and held only in memory. Missing file or
  variable: the stage is off for the run, the summary says so, readings go out with `extractors` `local`.
- **Daily spend cap**: the reader counts each call's input and output tokens (from the answer's usage) times
  `claude_prices` into the state database per local day. Before a call, when that day's spend plus the estimate of
  this call (pages × a per-page estimate) would exceed `claude_daily_cap_usd`, the document is held (not submitted)
  and tried again on a later run; after 48 hours held it is submitted with `extractors` `local` and its flags.
- Answers 429 or 5xx are retried at most 3 times with backoff; then the document is treated as above (held).
  A refusal or an answer that does not match the schema counts as no third opinion.
- Every reading records which extractors were used: `extractors` `local_and_claude` when Claude's answer took part,
  else `local` (stored in `clubd` as the `CLAUDE` flag).

### 3.10 Classify and submit the reading

| finding | call |
|---|---|
| an invoice, credit note, debit note or proforma | `submit_reading` (`submit_invoice_reading`) outcome `read`, the fields found, `confidence` (0..1 × 100, rounded), `needs_review`, `extractors`, optionally `reason` as a remark (for example `till receipt attached`) |
| a delivery note, statement, export, payment receipt without invoice data, manual, or any other document | outcome `not_an_invoice`, `reason` naming what it is, `extractors` |
| several invoices in one file | outcome `unreadable`, reason `<n> invoices in one file; split the file in Drive` |
| no field could be read | outcome `unreadable`, reason the cause |

Field mapping: amounts as numbers with two decimals in the chosen currency; dates `YYYY-MM-DD`; `due_date` only when
printed; `payment_method` from the printed method (bank transfer → `bank_transfer`, terminal or card → `card`, cash
→ `cash`, anything else → `other`); `paid_on_document` true when the document says it was paid (a paid mark, an
attached till receipt, or card payment at a terminal). The reader drops a field it cannot fit `clubd`'s limits
(invoices.md 5.1) and flags it in needs_review.

Answers: "Recorded …" and "Already recorded" mark the file done in the state database; "Refused: a person already
corrected or marked …" and "Refused: … was already read" mark it done without retry; other refusals and transport
errors are retried next run, at most 5 times per file, then reported in the summary until a person looks.

## 4. Local state and audit

- `state_db` (SQLite): files (Drive id, md5, path, invoice id, stage reached, attempts, last error), Claude spend per
  local day, the last daily retry of unreadable files.
- `audit_dir`: per invoice id, the OCR text, each extractor's JSON and the submitted reading, kept 400 days, mode
  0700, never copied elsewhere. These contain supplier data and stay on the workstation.

## 5. Run summary and exit codes

One line per run on standard output: `files <n> new <a> known <k> | read <r> unreadable <u> not_invoice <x> skipped
<s> held <h> failed <f> | claude <c> calls <usd> USD today`. Exit 0 when the run completed (failures of single files
included), 2 when `clubd` or rclone could not be reached, 3 for a model hash mismatch or bad configuration.

## 6. Tests (private repository)

Validators (EIK both lengths and fallbacks, IBAN, totals with each rate, date window, currency rule, name
normalisation) on invented values; the resolver over two and three extractors (agree, disagree, check failing);
the Claude stage with a fake client (triggering rule, page cap, spend cap reached and the 48-hour release, key
missing, retries); the routing table; a fake `clubd` MCP server answering each outcome of invoices.md 5.2 to 5.4,
including idempotent repeats and refusals; a dry-run mode that prints the calls it would make.

## 7. Open questions (with recommendations)

1. **Spend cap default.** At about 0.01 USD per page and a few hundred flagged pages a month, 2.00 USD a day is
   never reached in normal use and stops a runaway loop. Recommended: 2.00.
2. **Held documents.** Over the cap a document waits up to 48 hours for Claude rather than going to a person
   early. Recommended: accept; the cap should almost never bite.
3. **sha256 as well as md5.** `clubd` keys on Drive's md5 (no download needed to deduplicate). The reader may keep a
   sha256 in its own state for audit. Recommended: md5 only in `clubd`.

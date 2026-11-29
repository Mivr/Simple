# Wave 2 contract: `feedback` (requests and bug reports)

*2026-11-29 · task T200-feedback · modules `systems/club/feedback/requests` (state) and
`systems/club/feedback/reqtool` (tools)*

## 1. Purpose and scope

The people who use this server through a chat assistant ask for new functions and report what does not work. Each
request is stored with a status that moves from idea to implemented (or reported to fixed), with comments and a
full history, so people can follow it and see how the system develops. It is the first write feature to go live.

Out of scope in this wave: roles and permissions (any signed-in person may set any status), notifications, text
search, votes, priorities, attachments, deleting requests or comments, editing comments, links to outside trackers,
and any outside system (every change is immediate; nothing waits for an adapter).

All examples below are invented. Example people: person 3 "Mira Dobreva", person 5 "Teo Lazarov". Example "now":
2026-11-29T10:00:00Z.

## 2. Decisions and their reasons

**One status set, two vocabularies.** The stored status is one enum; the tool text names it by the request's kind:

| value | constant | feature word | bug word | open |
|---|---|---|---|---|
| 1 | `REQUESTS_STATUS_NEW` | `idea` | `reported` | yes |
| 2 | `REQUESTS_STATUS_ACCEPTED` | `accepted` | `confirmed` | yes |
| 3 | `REQUESTS_STATUS_PLANNED` | `planned` | `planned` | yes |
| 4 | `REQUESTS_STATUS_IN_PROGRESS` | `in_progress` | `in_progress` | yes |
| 5 | `REQUESTS_STATUS_DONE` | `implemented` | `fixed` | no |
| 6 | `REQUESTS_STATUS_DECLINED` | `declined` | `declined` | no |
| 7 | `REQUESTS_STATUS_DUPLICATE` | `duplicate` | `duplicate` | no |
| 8 | `REQUESTS_STATUS_WITHDRAWN` | `withdrawn` | `withdrawn` | no |

Reasons: the two machines have the same states and the same transitions, so one table, one set of reactor rules and
one set of tests cover both; "open" means the same for both; the kind never changes, so the word is a pure function
of (kind, status) and lives only in the tool module. In tool input the words at one stage are synonyms (`idea` =
`reported`, `accepted` = `confirmed`, `implemented` = `fixed`); output always uses the word of the request's kind.

**Transitions are free.** Any status may follow any other (a wrong "implemented" must be correctable, a declined
request may be reconsidered, a regression may reopen a fix). Exceptions: `withdrawn` is entered only by the author
and only from an open status; a withdrawn request may be moved again only by its author (that is how the author
reopens it); setting the status a request already has is refused; `duplicate` must name an existing other request
that is not itself a duplicate (this makes cycles impossible: the target of the last link of a would-be cycle would
have to be a non-duplicate at that time).

**Editing.** Only the author, only while open. An edit replaces the title, the body or both; the old text is not
kept in the slices (the log keeps it). Every edit adds an entry to the request's history ("edited the body"), so a
reader knows that comments before it may refer to older text. An edit does not change the status or the order of
the list.

**Text limits** (bytes of UTF-8, after the tool trims and drops CR, see section 8.1):

| text | limit | travels as | stored in |
|---|---|---|---|
| title | 160 (`REQUESTS_TITLE_MAX`), at least 1 | textparts, field 1 | list slice, inline in the entry |
| body | 1024 (`REQUESTS_BODY_MAX`), may be empty | textparts, field 2 | bodies slice |
| comment | 256 (`REQUESTS_COMMENT_MAX`), at least 1 | textparts, field 3 | comments slice |
| status note | 48 (`REQUESTS_NOTE_MAX`), may be empty | inline in the status payload | history slice |

160 bytes is 80 Cyrillic letters, a full sentence. 1024 bytes is enough for "what I did, what happened, what I
expected" in either alphabet; more detail goes into comments. A note is a few words by design ("not this season",
"done in the December release"); it is inline so a status change is one atomic fact that can never be half
received; longer explanations belong in a comment, and the tool descriptions say so.

**Characters are not counted.** The limits are bytes. The tool reports a text that does not fit as a tool error
naming the argument, its size in bytes, the limit in bytes, how many bytes to cut, and the rule of thumb
"a Latin letter, digit or space is 1 byte, a Cyrillic letter 2, most emoji 4" (section 8.1). The descriptions
state the limits in the same words.

**Capacities.** 1024 requests, 4096 comments, 4096 history entries (status changes and edits, about four per
request). Assumed: a team of up to 20 people, one or two requests a day at the start and fewer later, which is
1024 requests in three to five years. Full is a rejection with its own reason; nothing is ever overwritten or
dropped.

**Slices.** Four slices so that short facts do not pay for long text and every text fact is folded into exactly
one slice:

| slice id | struct | contents | bytes |
|---|---|---|---|
| `CLUB_SLICE_FEEDBACK + 0` `REQUESTS_SLICE_LIST` | `requests_slice_t` | 1024 entries of 216 (meta and title) + 8 | 221,192 |
| `CLUB_SLICE_FEEDBACK + 1` `REQUESTS_SLICE_BODIES` | `requests_bodies_t` | 1024 bodies of 1032 | 1,056,768 |
| `CLUB_SLICE_FEEDBACK + 2` `REQUESTS_SLICE_COMMENTS` | `requests_comments_t` | 4096 comments of 280 + 8 | 1,146,888 |
| `CLUB_SLICE_FEEDBACK + 3` `REQUESTS_SLICE_HISTORY` | `requests_history_t` | 4096 changes of 72 + 8 | 294,920 |

Total 2,719,768 bytes. Three slices are above the 256 KB guidance. Justification: the list slice, the one every
list and every write reads, stays at 216 KB; bodies and comments are the long text the guidance tells us to put in
slices of their own, and each is written only by its own part facts (one fold call per part). History is 13 % over
because the history of a request must be complete and an entry carries its note; it is written only by status
changes and edits, a few a day. Cost until T20B removes the per-fold copy and compare: a live write copies at most
2.2 MB per part (well under a millisecond); a replay moves every part through memcpy and memcmp of its slice:
with realistic texts (about 8,000 body parts and 12,000 comment parts in a full store) about 45 GB, around 5 s at
startup; with every text at its limit about 100 GB, around 10 s. Smaller text limits would cut it, but a 512-byte
bug report is too short. The hub's rx scratch must be at least 1,146,888 bytes (the largest slice).

**List order and paging.** Default order: the time of the last status change, newest first (creation counts as the
first status), then id, newest first. So new requests and requests that moved are at the top; comments and edits do
not reorder. Each line marks `NEW` (created in the last 7 days) and `MOVED` (status changed in the last 7 days).
Pages of 20 (`REQTOOL_PAGE`), chosen by page number; the first line gives the total and the page count. Page numbers
over a list that changes between calls may shift by a line; for a small team that is acceptable and simpler for a
language model than a cursor. Default filter: every status (so finished requests show how the system develops).

**Incomplete text.** Every record command declares the byte length of each text that follows. A text is complete
only when its parts have arrived in order and add up to exactly that length; a declared length of 0 (an empty body)
is complete at once. A request whose title or body is not complete is shown everywhere with the mark `INCOMPLETE`,
the title as `(title not fully received)`, the body as `not fully received`, and the instruction to send it again
with `edit_request` (section 8). A partial text is never shown, and an incomplete body is never shown as empty.
In normal operation this happens only if the process stops between the record and its last part, or a part submit
fails; the tool then says so in its answer.

## 3. Events

Version 1, rank 0 for every row. Commands are `EV_EPHEMERAL`, facts are `EV_DURABLE`. No signals.

| id | name | kind | payload | bytes | emitted by | consumed by |
|---|---|---|---|---|---|---|
| `base + 0x00` 0x0300 `REQUESTS_OPEN` | `requests.open` | command | `requests_open_t` | 24 | reqtool | `requests_react` |
| `base + 0x01` 0x0301 `REQUESTS_PUT_TEXT` | `requests.put_text` | command | `textparts_part_t` | 72 | reqtool | `requests_react` |
| `base + 0x02` 0x0302 `REQUESTS_EDIT` | `requests.edit` | command | `requests_edit_t` | 24 | reqtool | `requests_react` |
| `base + 0x03` 0x0303 `REQUESTS_SET_STATUS` | `requests.set_status` | command | `requests_status_t` | 72 | reqtool | `requests_react` |
| `base + 0x04` 0x0304 `REQUESTS_COMMENT` | `requests.comment` | command | `requests_comment_t` | 24 | reqtool | `requests_react` |
| `base + 0x40` 0x0340 `REQUESTS_OPENED` | `requests.opened` | fact | `requests_open_t` | 24 | `requests_react` | list, bodies folds |
| `base + 0x41` 0x0341 `REQUESTS_TITLE_PART` | `requests.title_part` | fact | `textparts_part_t` | 72 | `requests_react` | list fold |
| `base + 0x42` 0x0342 `REQUESTS_BODY_PART` | `requests.body_part` | fact | `textparts_part_t` | 72 | `requests_react` | bodies fold |
| `base + 0x43` 0x0343 `REQUESTS_EDITED` | `requests.edited` | fact | `requests_edit_t` | 24 | `requests_react` | list, bodies, history folds |
| `base + 0x44` 0x0344 `REQUESTS_STATUS_SET` | `requests.status_set` | fact | `requests_status_t` | 72 | `requests_react` | list, history folds |
| `base + 0x45` 0x0345 `REQUESTS_COMMENTED` | `requests.commented` | fact | `requests_comment_t` | 24 | `requests_react` | list, comments folds |
| `base + 0x46` 0x0346 `REQUESTS_COMMENT_PART` | `requests.comment_part` | fact | `textparts_part_t` | 72 | `requests_react` | comments fold |
| `base + 0x47` 0x0347 `REQUESTS_REJECTED` | `requests.rejected` | fact | `requests_rejected_t` | 8 | `requests_react` | list fold |

`base` is `CLUB_BASE_FEEDBACK` (0x0300). Withdrawing is `REQUESTS_SET_STATUS` with status `withdrawn`; the rules
of section 3.3 make it author-only.

### 3.1 Payloads (little-endian, no implicit padding, pinned in `requests.h`)

`requests_open_t` (24), command `REQUESTS_OPEN` and fact `REQUESTS_OPENED`:

| field | offset | meaning |
|---|---|---|
| `int64_t at` | 0 | Unix seconds UTC of the call (`club_call_t.now_utc`), > 0 |
| `uint32_t id` | 8 | 0 in the command; the new request id in the fact |
| `uint32_t author` | 12 | person id of the caller, not 0 |
| `uint16_t title_len` | 16 | bytes of title that will follow, 1..160 |
| `uint16_t body_len` | 18 | bytes of body that will follow, 0..1024 |
| `uint8_t kind` | 20 | 1 feature, 2 bug |
| `uint8_t reserved[3]` | 21 | zero |

`requests_edit_t` (24), `REQUESTS_EDIT` and `REQUESTS_EDITED`:

| field | offset | meaning |
|---|---|---|
| `int64_t at` | 0 | time of the call, > 0 |
| `uint32_t request` | 8 | request id |
| `uint32_t by` | 12 | person id of the caller |
| `uint16_t title_len` | 16 | new title length if the title is edited (1..160), else 0 |
| `uint16_t body_len` | 18 | new body length if the body is edited (0..1024), else 0 |
| `uint8_t edits` | 20 | bits `REQUESTS_EDITS_TITLE` 1, `REQUESTS_EDITS_BODY` 2; not 0 |
| `uint8_t reserved[3]` | 21 | zero |

`requests_status_t` (72), `REQUESTS_SET_STATUS` and `REQUESTS_STATUS_SET`:

| field | offset | meaning |
|---|---|---|
| `int64_t at` | 0 | time of the call, > 0 |
| `uint32_t request` | 8 | request id |
| `uint32_t by` | 12 | person id of the caller |
| `uint32_t duplicate_of` | 16 | the original when `status` is duplicate, else 0 |
| `uint8_t status` | 20 | the new status, 1..8 |
| `uint8_t from` | 21 | 0 in the command; the previous status in the fact |
| `uint8_t note_len` | 22 | 0..48 |
| `uint8_t reserved` | 23 | zero |
| `char note[48]` | 24 | UTF-8, `note_len` bytes, then zero bytes |

`requests_comment_t` (24), `REQUESTS_COMMENT` and `REQUESTS_COMMENTED`:

| field | offset | meaning |
|---|---|---|
| `int64_t at` | 0 | time of the call, > 0 |
| `uint32_t id` | 8 | 0 in the command; the new comment id (counter from 1) in the fact |
| `uint32_t request` | 12 | request id |
| `uint32_t author` | 16 | person id of the caller |
| `uint16_t len` | 20 | bytes of text that will follow, 1..256 |
| `uint16_t reserved` | 22 | zero |

`textparts_part_t` (72) for `REQUESTS_PUT_TEXT` and the three part facts: `owner` is
`club_id_from_u32(n)` where n is the request id (fields 1 and 2) or the comment id (field 3); `field` is
`REQUESTS_FIELD_TITLE` 1, `REQUESTS_FIELD_BODY` 2 or `REQUESTS_FIELD_COMMENT` 3; the rest as `lib/ds/textparts`
makes it. The fact is a byte copy of the command payload; its type says the field again.

`requests_rejected_t` (8), `REQUESTS_REJECTED`: `uint32_t subject` at 0 (the request id of the command; for
`REQUESTS_OPEN` 0; for `REQUESTS_PUT_TEXT` the owner number if it decodes, else 0), `uint16_t command` at 4 (the
command's type id), `uint8_t reason` at 6, `uint8_t field` at 7 (the part's field for `REQUESTS_PUT_TEXT`, else 0).

### 3.2 Rejection reasons

| code | constant | meaning |
|---|---|---|
| 1 | `REQUESTS_REJECT_FULL` | 1024 requests exist |
| 2 | `REQUESTS_REJECT_COMMENTS_FULL` | 4096 comments exist |
| 3 | `REQUESTS_REJECT_CHANGES_FULL` | 4096 history entries exist |
| 4 | `REQUESTS_REJECT_UNKNOWN` | no such request (or comment, for a comment part) |
| 5 | `REQUESTS_REJECT_NOBODY` | person id 0 |
| 6 | `REQUESTS_REJECT_MALFORMED` | a reserved byte, an id or `from` that must be 0, a bad bit set, `at <= 0`, a bad part |
| 7 | `REQUESTS_REJECT_BAD_KIND` | kind not 1 or 2 |
| 8 | `REQUESTS_REJECT_BAD_STATUS` | status not 1..8 |
| 9 | `REQUESTS_REJECT_BAD_LENGTH` | a declared length outside its range |
| 10 | `REQUESTS_REJECT_BAD_TEXT` | invalid UTF-8 or a forbidden control character |
| 11 | `REQUESTS_REJECT_TEXT_NOT_EXPECTED` | a part that does not continue an announced, incomplete text |
| 12 | `REQUESTS_REJECT_NOT_AUTHOR` | edit or withdraw by someone other than the author |
| 13 | `REQUESTS_REJECT_CLOSED` | edit or withdraw of a request that is not open |
| 14 | `REQUESTS_REJECT_WITHDRAWN` | a status change of a withdrawn request by someone other than the author |
| 15 | `REQUESTS_REJECT_SAME_STATUS` | the request already has that status (and, for duplicate, that original) |
| 16 | `REQUESTS_REJECT_BAD_DUPLICATE` | the original is unknown, the request itself, or a duplicate |

Forbidden control characters: in a title and a note every byte 0x00..0x1F and 0x7F; in a body and a comment the
same except TAB (0x09) and LF (0x0A). UTF-8 validity as in `cal` (no overlong form, no surrogate, nothing above
U+10FFFF).

### 3.3 Reactor `requests_react`

Rank `CLUB_RANK_DOMAIN`, `in` = the five commands, `reads` = {LIST, BODIES, COMMENTS, HISTORY} (in that order:
`slices[0..3]`), `emits` = the eight facts, `max_emit` = 1. Every command yields exactly one fact: the success fact
or `REQUESTS_REJECTED`. The fact copies `corr` and `mono_ms` from the command. NULL arguments, a type that is not
one of the five commands, or a command whose `ev_get` fails (wrong version or size) yield nothing. The checks run
in the order listed; the first failure is the reason.

`REQUESTS_OPEN` → `REQUESTS_OPENED` with `id = n_requests + 1`, the other fields copied:
1. `id != 0`, a reserved byte not 0, or `at <= 0`: MALFORMED. 2. `author == 0`: NOBODY. 3. `kind` not 1 or 2:
BAD_KIND. 4. `title_len` 0 or above 160, or `body_len` above 1024: BAD_LENGTH. 5. `n_requests == 1024`: FULL.

`REQUESTS_PUT_TEXT` → `REQUESTS_TITLE_PART`, `REQUESTS_BODY_PART` or `REQUESTS_COMMENT_PART` by `field`:
1. `textparts_part_ok` false, `field` not 1..3, or `club_id_to_u32(owner)` false: MALFORMED. 2. the owner is not
an existing request (fields 1, 2) or comment (field 3): UNKNOWN. 3. the part's text is not valid UTF-8 or holds a
control character forbidden for that field: BAD_TEXT. 4. not expected: TEXT_NOT_EXPECTED. With L the declared
length and S the stored `textparts_state_t` of that text, a part P is expected exactly when L > 0, the text is not
complete, and either P.part is 0 (a restart) with P.len <= L, or P.part == S.next_part, P.n_parts == S.n_parts and
S.len + P.len <= L; and, when P is the last part (P.part == P.n_parts - 1), the length reached equals L.

`REQUESTS_EDIT` → `REQUESTS_EDITED`, a copy:
1. `at <= 0`, a reserved byte not 0, `edits` 0 or with bits other than 1 and 2, `title_len != 0` without the title
bit, or `body_len != 0` without the body bit: MALFORMED. 2. `by == 0`: NOBODY. 3. unknown request: UNKNOWN.
4. `by` is not the author: NOT_AUTHOR. 5. the status is not open: CLOSED. 6. title bit with `title_len` 0 or above
160, or `body_len` above 1024: BAD_LENGTH. 7. `n_changes == 4096`: CHANGES_FULL.

`REQUESTS_SET_STATUS` → `REQUESTS_STATUS_SET`, a copy with `from` = the current status:
1. `at <= 0`, `from != 0`, `reserved != 0`, `note_len > 48`, a non-zero note byte at or after `note_len`, or
`duplicate_of != 0` with a status other than duplicate: MALFORMED. 2. `by == 0`: NOBODY. 3. unknown request:
UNKNOWN. 4. status not 1..8: BAD_STATUS. 5. the note is not valid UTF-8 or holds a control character: BAD_TEXT.
6. status equals the current one and (status is not duplicate, or `duplicate_of` equals the stored one):
SAME_STATUS. 7. current status withdrawn and `by` is not the author: WITHDRAWN. 8. status withdrawn and `by` is not
the author: NOT_AUTHOR. 9. status withdrawn and the current status is not open: CLOSED. 10. status duplicate and
`duplicate_of` is not an existing request, equals `request`, or names a request whose status is duplicate:
BAD_DUPLICATE. 11. `n_changes == 4096`: CHANGES_FULL.

`REQUESTS_COMMENT` → `REQUESTS_COMMENTED` with `id = n_comments + 1`:
1. `id != 0`, `reserved != 0` or `at <= 0`: MALFORMED. 2. `author == 0`: NOBODY. 3. unknown request: UNKNOWN.
4. `len` 0 or above 256: BAD_LENGTH. 5. `n_comments == 4096`: COMMENTS_FULL.

The reactor does not look at the people slice: the tool module guarantees a signed-in person (`root` resolves every
caller to a person). This keeps the state module free of a dependency on `people`.

### 3.4 State machine (status of one request)

"open" is NEW, ACCEPTED, PLANNED or IN_PROGRESS; "closed" is DONE, DECLINED or DUPLICATE. s is any status other
than withdrawn and other than the current one.

| current | set s by anyone | set the current status | set withdrawn by the author | set withdrawn by another | edit by the author | edit by another | comment |
|---|---|---|---|---|---|---|---|
| open | STATUS_SET, next s | SAME_STATUS | STATUS_SET, next withdrawn | NOT_AUTHOR | EDITED, unchanged | NOT_AUTHOR | COMMENTED, unchanged |
| closed | STATUS_SET, next s | SAME_STATUS | CLOSED | NOT_AUTHOR | CLOSED | NOT_AUTHOR | COMMENTED, unchanged |
| withdrawn | author: STATUS_SET, next s; another: WITHDRAWN | SAME_STATUS | SAME_STATUS | SAME_STATUS | CLOSED | NOT_AUTHOR | COMMENTED, unchanged |

Duplicate to duplicate of another original is "set s" (allowed, subject to BAD_DUPLICATE). A new request starts in
NEW. Text parts never change the status.

## 4. Slices and folds

A zero-initialised slice is the empty state. Entry index is id - 1 for requests and comments. Slice structs are in
`requests.h` with `_Static_assert`ed sizes.

`requests_entry_t` (216): `created_utc` 0, `changed_utc` 8 (time of the last status change; creation counts),
`edited_utc` 16 (0: never), `commented_utc` 24 (0: no comment), `author` 32, `changed_by` 36, `duplicate_of` 40,
`n_comments` 44, `title_len` 46, `title_state` 48, `kind` 52, `status` 53, `prev_status` 54 (0: never changed),
`reserved` 55, `title[160]` 56. `requests_slice_t`: `req[1024]`, `n_requests`, `n_rejected`.

`requests_body_t` (1032): `len` (declared), `reserved`, `state`, `text[1024]`. `requests_bodies_t`: `body[1024]`.

`requests_comment_entry_t` (280): `at` 0, `request` 8, `author` 12, `len` 16, `reserved` 18, `state` 20, `text[256]`
24. `requests_comments_t`: `comment[4096]`, `n_comments`, `reserved`.

`requests_change_t` (72): `at`, `request`, `by`, `duplicate_of`, `status`, `from`, `note_len`, `edits`, `note[48]`
at the same offsets as `requests_status_t` (with `edits` at 23). A status change has `edits == 0`; an edit entry has
`edits` = the edited bits and `status`, `from`, `duplicate_of`, `note_len` 0. `requests_history_t`:
`change[4096]`, `n_changes`, `reserved`. Entries are in fold order, which is the order of the log.

Folds never fail and touch nothing for NULL arguments, other types or wrong versions. A fact that does not apply is
ignored (the reactor makes these unreachable; ignoring keeps a re-applied creation fact harmless).

| fold (slice) | fact | effect |
|---|---|---|
| `requests_fold_list` (LIST) | OPENED | if `id == n_requests + 1` and room: entry = {created = changed = at, author, changed_by = author, kind, status NEW, title_len}; `n_requests++` |
| | TITLE_PART | for a known request: `textparts_apply(&title_state, title, title_len, part)` |
| | EDITED | known request: `edited_utc = at`; title bit: `title_len` = new, `title_state` and `title` zeroed |
| | STATUS_SET | known request: `prev_status = from`, `status`, `changed_utc = at`, `changed_by = by`, `duplicate_of` |
| | COMMENTED | known request: `n_comments++` (saturating), `commented_utc = at` |
| | REJECTED | `n_rejected++` (saturating) |
| `requests_fold_bodies` (BODIES) | OPENED | id in 1..1024: body = {len = body_len, state and text zero} |
| | BODY_PART | id in 1..1024: `textparts_apply(&state, text, len, part)` |
| | EDITED | body bit, id in 1..1024: body = {len = body_len, state and text zero} |
| `requests_fold_comments` (COMMENTS) | COMMENTED | if `id == n_comments + 1` and room: entry = {at, request, author, len}; `n_comments++` |
| | COMMENT_PART | known comment: `textparts_apply(&state, text, len, part)` |
| `requests_fold_history` (HISTORY) | STATUS_SET | if room: append {at, request, by, duplicate_of, status, from, note_len, note, edits 0} |
| | EDITED | if room: append {at, request, by, edits} |

Creation facts (OPENED, COMMENTED) applied twice leave the slices byte-identical. STATUS_SET and EDITED append to the
history and are not idempotent; they are not "set" facts. Replay feeds each fact once and rebuilds the same bytes.

Full: requests full is `REQUESTS_REJECT_FULL`, comments full `REQUESTS_REJECT_COMMENTS_FULL`, history full
`REQUESTS_REJECT_CHANGES_FULL` (it blocks status changes, withdrawals and edits, not comments).

## 5. Module table

`requests_module` = {`"requests"`, `requests_types` (13 rows), four folds (slice, bytes, fn, `in`): LIST
`sizeof(requests_slice_t)` `requests_fold_list` {OPENED, TITLE_PART, EDITED, STATUS_SET, COMMENTED, REJECTED};
BODIES `requests_fold_bodies` {OPENED, BODY_PART, EDITED}; COMMENTS `requests_fold_comments` {COMMENTED,
COMMENT_PART}; HISTORY `requests_fold_history` {EDITED, STATUS_SET}; one reactor as in 3.3}. These rows are real in
the stub. With the types, a wiring of it passes `rxwire_validate` with depth 2 and fan-out 1.

## 6. Selectors (`requests.h`)

Pointers and strings point into the slice and are valid until it is next folded. Every function takes NULL slices.

| function | returns |
|---|---|
| `requests_row(id)` | the `requests_types` row with that id, or NULL |
| `requests_is_open(status)` | true for 1..4 |
| `requests_count(s)` | `n_requests`; 0 for NULL |
| `requests_get(s, id)` | the entry for 1 <= id <= `n_requests`, else NULL |
| `requests_title_complete(s, id)` | known id, `title_len > 0`, `textparts_complete(title_state)` and `title_state.len == title_len` |
| `requests_title(s, id)` | the title when complete, else empty |
| `requests_body_complete(b, id)` | id in 1..1024 and (`len == 0`, or complete with `state.len == len`); the caller checks that the request exists |
| `requests_body(b, id)` | the body when complete and not empty, else empty |
| `requests_list(s, f, skip, out, cap, total)` | ids of the entries matching `f` (NULL: all; `author` 0 any; `kind` 0 any; `statuses` 0 any, else bit `1 << status` must be set; `REQUESTS_OPEN_STATUSES` 0x1E is "open"), ordered by `changed_utc` descending then id descending; skips `skip` matches, writes at most `cap`; `*total` (if not NULL) = all matches; returns the number written. 0 and total 0 for NULL `s`, or NULL `out` with `cap > 0` |
| `requests_changes(h, request, skip, out, cap, total)` | the history entries of that request in history order, same skip/cap/total rules |
| `requests_comments_of(c, request, skip, out, cap, total)` | the comments of that request in id order, same rules |
| `requests_comment_complete(c)` | `len > 0`, complete and `state.len == len`; false for NULL |
| `requests_comment_text(c)` | the text when complete, else empty |

Cost: every selector is one pass over at most 4096 entries; `requests_list` may use a 1024-entry stack array.

## 7. Tool module `reqtool`

`reqtool_toolset` = {`"reqtool"`, the eight tools in this fixed order (`REQTOOL_*` indices 0..7; `CLUB_CALLED`
records the index, so the order never changes and new tools are appended), `sizeof(reqtool_ctx_t)`, `bind`}.

`bind(ctx, env)` copies `*env` into `ctx->env` and sets `requests`, `bodies`, `comments`, `history` (the four
slices by id) and `people` (`CLUB_SLICE_PEOPLE`) with `club_slice`; it returns false, and the context is not usable,
for a NULL argument or any missing slice. The caller is `ctx->env.call->person`, the time `ctx->env.call->now_utc`,
read at each call.

`people` is `const void *` in the stub because `people.h` is not in this branch; it becomes
`const people_slice_t *people` (and `reqtool.h` includes the people header) when `people` is merged (open question 1).
Names come from `people_name(people, id)`, cut to at most 64 bytes (`REQTOOL_NAME_SHOWN`) at a UTF-8 boundary; an
empty name is shown as `person <id>`.

Flags (T201 `mcp_tool_t.flags`):

| tool | title | flags |
|---|---|---|
| `request_feature` | Request a feature | 0 |
| `report_bug` | Report a bug | 0 |
| `list_requests` | List requests | `MCP_TOOL_READ_ONLY` \| `MCP_TOOL_IDEMPOTENT` |
| `get_request` | Show a request | `MCP_TOOL_READ_ONLY` \| `MCP_TOOL_IDEMPOTENT` |
| `comment_on_request` | Comment on a request | 0 |
| `edit_request` | Edit a request | 0 |
| `withdraw_request` | Withdraw a request | `MCP_TOOL_DESTRUCTIVE` |
| `set_request_status` | Set the status of a request | 0 |

## 8. Tools

### 8.1 Common rules

Output is plain text; every line ends with LF, the last one too. Times are UTC: a date is `YYYY-MM-DD`
(`eutime_day_to_text` of `floor(utc / 86400)`), a time is `YYYY-MM-DDTHH:MM:SSZ`. Ids are written `R-<n>`.

**Argument checks**, in this order, before any command is submitted; each failure is a tool error (`*is_error`
true) with exactly one line: (1) `args` is an object, or absent where the tool has no required argument, else
`arguments must be an object`; (2) no key outside the schema, else `unknown argument <key>; the arguments are
<list>`; (3) each argument in schema order; (4) for write tools, the caller's person is not 0, else
`you are not signed in as a person; nothing was changed`.

**Texts** (`title`, `body`, `text`, `note`): must be a JSON string (`<arg> must be a string`); CR bytes are dropped,
then leading and trailing ASCII whitespace is trimmed; then, in this order:
- not valid UTF-8: `<arg> is not valid UTF-8`
- title and note with a control character: `<arg> must be one line without control characters`
- body and text with a control character other than TAB and LF: `<arg> may contain line breaks and tabs but no other control characters`
- title or text empty: `<arg> must not be empty`
- too long: `<arg> is too long: <n> bytes, the limit is <max> bytes of UTF-8 (a Latin letter, digit or space is 1 byte, a Cyrillic letter 2, most emoji 4); shorten it by at least <n - max> bytes`

Example: `title is too long: 171 bytes, the limit is 160 bytes of UTF-8 (a Latin letter, digit or space is 1 byte, a Cyrillic letter 2, most emoji 4); shorten it by at least 11 bytes`.

An empty body after trimming is "no body". The sizes reported are after dropping CR and trimming.

**Ids** (`id`, `duplicate_of`): a JSON string `R-<digits>`, `r-<digits>` or `<digits>` (surrounding whitespace
allowed), or a JSON integer, with a value 1..4294967295; else `<arg> must be a request id such as R-12`. An id that
does not exist: `<arg>: there is no request R-<n>`.

**Status words**: ASCII case-insensitive; space and `-` count as `_`.

**Submitting.** The tool builds each command with `ev_put` and the `requests_row` of its type and calls
`club_submit(&ctx->env, &command, facts, 16, &n)`. It looks among the returned facts for the expected fact or
`REQUESTS_REJECTED` and ignores other types. A request or comment is created by its record command first, then the
parts of the title, then the parts of the body (`textparts_make`, owner `club_id_from_u32(id)`), one submit per part.
If the record command's submit does not return `CLUB_SUBMIT_OK` or yields neither fact: tool error
`the server could not store the change; nothing was changed`. A part whose submit fails or yields no part fact stops
the sending; the answer is the "not fully stored" outcome of the tool.

**Refusals.** A `REQUESTS_REJECTED` answer is `Refused: <text>` with `*is_error` true, followed by the request's
line (8.2) when the request exists. Texts (with `<r>` the request id, `<who>` the author's name, `<status>` the
word of the request's kind; `of R-<d>` is added after `duplicate` when it names an original):

| reason | text |
|---|---|
| FULL | `the list of requests is full (1024 requests); nothing was added. Tell the operator.` |
| COMMENTS_FULL | `there is no room for more comments (4096 in all); the comment was not added. Tell the operator.` |
| CHANGES_FULL | `there is no room for more status changes and edits (4096 in all); nothing was changed. Tell the operator.` |
| NOT_AUTHOR | `only the author of R-<r>, <who>, can edit or withdraw it; you can comment on it instead.` |
| CLOSED | `R-<r> is <status>; it can be edited or withdrawn only while it is open.` |
| WITHDRAWN | `R-<r> was withdrawn by its author, <who>; only the author can reopen it.` |
| SAME_STATUS | `R-<r> is already <status>.` |
| BAD_DUPLICATE | `R-<d> is itself a duplicate of R-<e>; name R-<e> as duplicate_of instead.` |
| any other | `the server refused the command (reason <code>); nothing was changed. This is a fault of the server: report it with report_bug.` |

Example: `Refused: only the author of R-12, Mira Dobreva, can edit or withdraw it; you can comment on it instead.`

### 8.2 The request line

Used by `list_requests` and after every write:

`R-<id> <kind> <status>[ of R-<dup>] since <date>[ (was <prev>)][ NEW][ MOVED][ INCOMPLETE]: <title> | by <author> on <created date> | <comments>`

- `<kind>` `feature` or `bug`; `<status>` and `<prev>` in the kind's words; `of R-<dup>` only for duplicate.
- `since <date>`: `changed_utc`. `(was <prev>)` when `prev_status != 0`.
- `NEW` when `created_utc >= now - 604800`; `MOVED` when `prev_status != 0` and `changed_utc >= now - 604800`
  (both may appear); `INCOMPLETE` when the title or the body is not complete.
- `<title>`: the title, or `(title not fully received)`.
- `<comments>`: `no comments`, `1 comment, last <date>` or `<n> comments, last <date>` (`commented_utc`).

Example: `R-12 feature planned since 2026-11-27 (was accepted) MOVED: Export sales by weekday | by Mira Dobreva on 2026-11-20 | 3 comments, last 2026-11-28`

### 8.3 `request_feature` and `report_bug`

Description of `request_feature` (exact):

> Records a request for a new function of this server, in the name of the person calling. The request is stored immediately with status idea and gets an id such as R-14; anyone can then follow it with list_requests and get_request. Needs a title, one line saying what is wanted (at most 160 bytes of UTF-8), and may have a body that explains what the person wants to do and why (at most 1024 bytes). Limits count bytes, not characters: a Latin letter, digit or space is 1 byte, a Cyrillic letter 2, most emoji 4. Before adding, check with list_requests whether the same request is already there; if so, comment on it with comment_on_request instead. For something that does not work as it should, use report_bug.

Schema:

```json
{"type":"object","properties":{"title":{"type":"string","description":"One line saying what is wanted, at most 160 bytes of UTF-8."},"body":{"type":"string","description":"Optional details: what the person wants to do and why, at most 1024 bytes of UTF-8. Line breaks are allowed."}},"required":["title"],"additionalProperties":false}
```

Description of `report_bug` (exact):

> Records a report that something on this server does not work as it should, in the name of the person calling. The report is stored immediately with status reported and gets an id such as R-15; anyone can then follow it with list_requests and get_request. Needs a title, one line saying what is wrong (at most 160 bytes of UTF-8), and should have a body with what the person did, what happened and what they expected (at most 1024 bytes). Limits count bytes, not characters: a Latin letter, digit or space is 1 byte, a Cyrillic letter 2, most emoji 4. Before adding, check with list_requests (kind bug) whether the problem is already reported; if so, comment on it with comment_on_request instead. For a new function, use request_feature.

Schema:

```json
{"type":"object","properties":{"title":{"type":"string","description":"One line saying what does not work, at most 160 bytes of UTF-8."},"body":{"type":"string","description":"What the person did, what happened and what they expected, at most 1024 bytes of UTF-8. Line breaks are allowed."}},"required":["title"],"additionalProperties":false}
```

Arguments in order: `title` (required: `title is required`), `body`. Unknown-argument list: `title and body`.
Commands: `REQUESTS_OPEN` {at = now, author = caller, kind 1 or 2, lengths}, then `REQUESTS_PUT_TEXT` for every
title part, then every body part.

| case | output |
|---|---|
| normal | `Added R-14.` then the line |
| a part failed | `Added R-14, but its text was not fully stored; call edit_request with id R-14 and the same title and body to send it again.` then the line (with `INCOMPLETE`); `*is_error` true |
| refused | 8.1 |

Example: `Added R-15.` / `R-15 feature idea since 2026-11-29 NEW: Show tonight's guest count | by Mira Dobreva on 2026-11-29 | no comments`

### 8.4 `list_requests`

Description (exact):

> Lists feature requests and bug reports, 20 per page, the ones whose status changed most recently first, so new and moving requests are at the top. Each line has the id, kind, status and the date it was set, the previous status, the marks NEW (created in the last 7 days), MOVED (status changed in the last 7 days) and INCOMPLETE (its text was not fully received), the title, the author and creation date, and the number of comments. Filters: status (a status word, or open for every request not yet implemented or fixed, declined, duplicate or withdrawn), kind (feature or bug) and mine (only the calling person's requests). Dates are UTC. Read-only. Does not show bodies, history or comments: use get_request for one request.

Schema:

```json
{"type":"object","properties":{"status":{"type":"string","enum":["open","idea","reported","accepted","confirmed","planned","in_progress","implemented","fixed","declined","duplicate","withdrawn"],"description":"Only requests in this status; open means not yet implemented or fixed, declined, duplicate or withdrawn. Words at the same stage are the same filter: idea = reported, accepted = confirmed, implemented = fixed."},"kind":{"type":"string","enum":["feature","bug"],"description":"Only feature requests or only bug reports."},"mine":{"type":"boolean","default":false,"description":"Only requests the calling person made."},"page":{"type":"integer","minimum":1,"default":1,"description":"Page of 20 lines; the first line of the result says how many pages there are."}},"additionalProperties":false}
```

Argument errors: `status must be open or one of idea, reported, accepted, confirmed, planned, in_progress, implemented, fixed, declined, duplicate, withdrawn`;
`kind must be feature or bug`; `mine must be true or false`; `mine needs a signed-in person` (mine true, caller 0);
`page must be an integer from 1 to <pages>` (pages = max(1, ceil(total / 20)), checked after the count). Unknown
list: `status, kind, mine and page`. No command.

Output: the first line, then one request line (8.2) per request of the page.
- total > 0: `<total> request(s) match status=<word|any> kind=<feature|bug|any> author=<you|anyone>; page <p> of <pages>, latest status change first.` with `1 request matches` / `<n> requests match`; `<word>` is the status argument as normalised.
- total 0: `0 requests match status=<..> kind=<..> author=<..>.`

Example:

```
3 requests match status=any kind=any author=anyone; page 1 of 1, latest status change first.
R-14 bug reported since 2026-11-28 NEW: Calendar shows last week's party as upcoming | by Teo Lazarov on 2026-11-28 | no comments
R-12 feature planned since 2026-11-27 (was accepted) MOVED: Export sales by weekday | by Mira Dobreva on 2026-11-20 | 3 comments, last 2026-11-28
R-9 feature implemented since 2026-11-10 (was in_progress): Remind me of my shifts | by Mira Dobreva on 2026-10-02 | 1 comment, last 2026-10-05
```

Largest output: 20 lines of at most about 400 bytes, 8 KB.

### 8.5 `get_request`

Description (exact):

> Shows one feature request or bug report in full: title, kind, status, author, body, every status change and edit in order with who, when and the note, and the comments in order with author and time. Shows the newest 20 comments; comment_page 2 shows the 20 before them, and so on. Needs the id, for example R-12. Times are UTC. Read-only.

Schema:

```json
{"type":"object","properties":{"id":{"type":"string","description":"The request id, for example R-12."},"comment_page":{"type":"integer","minimum":1,"default":1,"description":"1 shows the newest 20 comments, 2 the 20 before them, and so on."}},"required":["id"],"additionalProperties":false}
```

Argument errors: `id is required`, the id messages, `comment_page must be an integer from 1 to <pages>` (pages =
max(1, ceil(n_comments / 20))). Unknown list: `id and comment_page`. No command.

Output, in this order:

```
R-<id> <kind>: <title or (title not fully received)>
Status: <status>[ of R-<d> (now <status of R-d>)] since <time>, set by <name>
Author: <name>, created <time>[, last edited <time>]
[INCOMPLETE: the <title|body|title and the body> <was|were> not fully received; the author can send <it|them> again with edit_request.]
Body:                         followed by each body line indented by two spaces
| Body: none                  (empty body)
| Body: not fully received
History (<1 + changes>):
- <created time> <author>: created as <idea|reported>
[- (<k> earlier changes not shown)]
- <time> <name>: <from> -> <to>[ of R-<d>][; note: <note>]
- <time> <name>: edited the title | edited the body | edited the title and the body
Comments <a>-<b> of <total>, oldest first[; comment_page <p + 1> shows earlier ones]:
- <time> <name>: <first line of the comment, or (comment text not fully received)>
  <further lines, indented by two spaces>
| Comments: none
```

History shows the creation line and the latest 20 changes (`REQTOOL_CHANGES_SHOWN`). Comments: page p shows the
comments numbered b = total - 20 (p - 1) down to a = max(1, b - 19) of the request's comments in order, printed
oldest first. Line breaks inside a body or comment are written as LF followed by two spaces, so no stored text can
look like a header line.

Example:

```
R-12 feature: Export sales by weekday
Status: planned since 2026-11-27T09:10:00Z, set by Teo Lazarov
Author: Mira Dobreva, created 2026-11-20T18:02:11Z, last edited 2026-11-21T08:00:00Z
Body:
  I would like to see the sales of each weekday for the last three months,
  to plan the bar staff.
History (4):
- 2026-11-20T18:02:11Z Mira Dobreva: created as idea
- 2026-11-21T08:00:00Z Mira Dobreva: edited the body
- 2026-11-22T10:00:00Z Teo Lazarov: idea -> accepted; note: good idea
- 2026-11-27T09:10:00Z Teo Lazarov: accepted -> planned
Comments 1-3 of 3, oldest first:
- 2026-11-23T11:00:00Z Teo Lazarov: Per night or per calendar day?
- 2026-11-23T12:30:00Z Mira Dobreva: Per night.
- 2026-11-28T16:45:00Z Teo Lazarov: First version next week.
```

Largest output: header 1 KB, body 3.1 KB (every byte a line break), history 21 lines of at most 190 bytes (4 KB),
20 comments of at most 100 + 3 x 256 bytes (17.4 KB): under 26 KB, inside `APP_TEXT_CAP` (32768).

### 8.6 `comment_on_request`

Description (exact):

> Adds a comment to a feature request or bug report in the name of the person calling: a detail, a question, an answer, or that a problem happened again. Anyone signed in may comment on any request in any status. The comment is stored immediately and cannot be edited or removed. Needs the id (for example R-12) and the text, at most 256 bytes of UTF-8 (a Latin letter, digit or space is 1 byte, a Cyrillic letter 2, most emoji 4); for more, add several comments. Does not change the status: use set_request_status for that.

Schema:

```json
{"type":"object","properties":{"id":{"type":"string","description":"The request id, for example R-12."},"text":{"type":"string","description":"The comment, at most 256 bytes of UTF-8. Line breaks are allowed."}},"required":["id","text"],"additionalProperties":false}
```

Arguments: `id`, `text` (`text is required`). Unknown list: `id and text`. Commands: `REQUESTS_COMMENT`, then the
parts (owner = the comment id).

| case | output |
|---|---|
| normal | `Comment added to R-12.` then the line |
| a part failed | `Comment added to R-12, but its text was not fully stored; add it again with comment_on_request.` then the line; `*is_error` true |
| refused | 8.1 |

Example: `Comment added to R-12.` / `R-12 feature planned since 2026-11-27 (was accepted) MOVED: Export sales by weekday | by Mira Dobreva on 2026-11-20 | 4 comments, last 2026-11-29`

### 8.7 `edit_request`

Description (exact):

> Replaces the title, the body or both of a request the calling person made, while it is open (not yet implemented or fixed, declined, duplicate or withdrawn). The change is immediate and is recorded in the request's history; comments stay as they are. Needs the id and at least one of title (at most 160 bytes of UTF-8) and body (at most 1024 bytes; an empty body removes it). Also use it to send the text again when a request is marked INCOMPLETE. Only the author can edit; anyone else can comment instead.

Schema:

```json
{"type":"object","properties":{"id":{"type":"string","description":"The request id, for example R-12."},"title":{"type":"string","description":"The new title, at most 160 bytes of UTF-8. Leave out to keep the title."},"body":{"type":"string","description":"The new body, at most 1024 bytes of UTF-8; an empty string removes the body. Leave out to keep the body."}},"required":["id"],"additionalProperties":false}
```

Arguments: `id`, `title`, `body`; neither given: `give title, body or both`. Unknown list: `id, title and body`.
Commands: `REQUESTS_EDIT` {edits = the given fields, lengths}, then the title parts, then the body parts.

| case | output |
|---|---|
| normal | `Edited R-12 (<the title\|the body\|the title and the body>).` then the line |
| a part failed | `Edited R-12, but the new text was not fully stored; call edit_request again with the same text.` then the line; `*is_error` true |
| refused | 8.1 |

Example: `Edited R-12 (the body).` / then the line of R-12.

### 8.8 `withdraw_request`

Description (exact):

> Withdraws a request the calling person made and no longer wants: its status becomes withdrawn, recorded in its history with who, when and the optional note (at most 48 bytes of UTF-8). Only the author can withdraw, and only while the request is open (not yet implemented or fixed, declined or duplicate). The change is immediate; the request and its comments stay visible, and the author can reopen it later with set_request_status. Needs the id, for example R-12.

Schema:

```json
{"type":"object","properties":{"id":{"type":"string","description":"The request id, for example R-12."},"note":{"type":"string","description":"Optional reason, at most 48 bytes of UTF-8, one line."}},"required":["id"],"additionalProperties":false}
```

Arguments: `id`, `note`. Unknown list: `id and note`. Command: `REQUESTS_SET_STATUS` {status withdrawn, note}.

| case | output |
|---|---|
| normal | `Withdrawn R-12.` then the line |
| refused | 8.1 |

Example: `Withdrawn R-12.` / `R-12 feature withdrawn since 2026-11-29 (was planned) MOVED: Export sales by weekday | by Mira Dobreva on 2026-11-20 | 3 comments, last 2026-11-28`

### 8.9 `set_request_status`

Description (exact):

> Moves a feature request or bug report to another status, in the name of the person calling; anyone signed in may do this. Statuses of a feature: idea, accepted, planned, in_progress, implemented. Of a bug: reported, confirmed, planned, in_progress, fixed. For both: declined (will not be done) and duplicate (the same as another request, named in duplicate_of). Words at the same stage are interchangeable: idea = reported, accepted = confirmed, implemented = fixed. Any status may follow any other. The change is immediate and is recorded in the request's history with who, when and the optional note (at most 48 bytes of UTF-8; put longer explanations in a comment). A withdrawn request can be reopened only by its author. To withdraw a request, use withdraw_request.

Schema:

```json
{"type":"object","properties":{"id":{"type":"string","description":"The request id, for example R-12."},"status":{"type":"string","enum":["idea","reported","accepted","confirmed","planned","in_progress","implemented","fixed","declined","duplicate"],"description":"The new status."},"duplicate_of":{"type":"string","description":"With status duplicate only: the id of the original request, for example R-3."},"note":{"type":"string","description":"Optional short note, at most 48 bytes of UTF-8, one line; put longer explanations in a comment."}},"required":["id","status"],"additionalProperties":false}
```

Arguments in order: `id`; `status` (`status is required`; `status withdrawn is set with withdraw_request`;
`status must be one of idea, reported, accepted, confirmed, planned, in_progress, implemented, fixed, declined, duplicate`);
`duplicate_of` (`duplicate_of is required when status is duplicate`, `duplicate_of is allowed only with status duplicate`,
the id messages, `duplicate_of must name another request, not R-<id> itself`); `note`. Unknown list:
`id, status, duplicate_of and note`. Command: `REQUESTS_SET_STATUS`.

| case | output |
|---|---|
| normal | `Status of R-12: accepted -> planned.` (with ` of R-<d>` after duplicate) then the line |
| refused | 8.1 |

Example: `Status of R-14: reported -> duplicate of R-11.` / `R-14 bug duplicate of R-11 since 2026-11-29 (was reported) NEW MOVED: Calendar shows last week's party as upcoming | by Teo Lazarov on 2026-11-28 | no comments`

## 9. Tests

### `requests` (section 9 of `plan/wave2.md`)

- `requests_layout_test`: every payload size and offset of 3.1; entry and slice sizes of section 4; the 13 type rows
  (id, class, payload size, name); `requests_module` folds (slice, bytes, `in`) and reactor (`in`, `reads`, `emits`,
  `max_emit` 1, rank); `requests_row`.
- `requests_fold_test`: each fact on each fold that consumes it; facts that do not apply are ignored; REJECTED
  counts; other types and wrong versions change nothing.
- `requests_react_test`: each command's success fact (with `corr` and `mono_ms` copied, the assigned id, `from`);
  one test per rejection row of 3.3, named after it, showing that the earlier checks pass; nothing for a non-command
  or a wrong version; exactly one event per command.
- `requests_text_test`: part acceptance (in order, restart at part 0, skipped part, wrong `n_parts`, over the declared
  length, short last part, part after completion, part for a declared length 0, part for a comment); completeness of
  title, body (declared 0 is complete), comment; an edit resets only the edited field.
- `requests_state_test`: every cell of the table in 3.4.
- `requests_capacity_test`: request 1024 accepted and 1025 FULL; comment 4096 and 4097 COMMENTS_FULL; history 4096
  and 4097 CHANGES_FULL for a status change and for an edit, while comments still work.
- `requests_select_test`: list order (status time, then id), each filter, open, skip, cap, total; changes and
  comments in order with skip; NULL and bad ids.
- `requests_replay_test`: a scripted session (create, parts, edits, statuses, comments, rejections) through the
  reactor and folds; its facts folded into zeroed slices give the same bytes; OPENED and COMMENTED applied twice
  leave the bytes unchanged.
- `requests_rx_test`: a wiring built from `requests_module` passes `rxwire_validate` (depth 2, fan-out 1) and a
  create with title and body through the real runtime (`lib/rt/rx`, or `systems/club/base/hub` once merged) gives
  the expected slices.

### `reqtool`

A fixture `club_env_t` with the four slices and a people slice (built with the people module's own fold), and a sink
that runs `requests_react` and then the four folds on the fact, with a switch to fail the n-th submit.

- `reqtool_bind_test`: bind fills the context; false for each missing slice and NULL arguments.
- `reqtool_create_test`: both create tools: exact output; the commands in order (record, title parts, body parts);
  each text error (UTF-8, control characters, empty, too long with Cyrillic and emoji byte counts, CR dropped,
  trimming); not signed in; a failed part gives the "not fully stored" outcome and an `INCOMPLETE` line; FULL.
- `reqtool_list_test`: order, `NEW` and `MOVED` at exactly 7 days and one second more, `(was ...)`, both
  vocabularies, synonyms, `open`, `kind`, `mine`, paging and the page error, `INCOMPLETE`, `person <n>` for an
  unnamed person, the first-line forms for 0, 1 and many.
- `reqtool_get_test`: the exact full output; duplicate with the original's status; the history cut at 20; comment
  pages; incomplete title, body and comment; the worst-case content stays under 32768 bytes.
- `reqtool_write_test`: comment, edit, withdraw and set status: exact outputs, every argument error, every refusal
  text of 8.1 driven through the real reactor.
- `reqtool_args_fuzz` (`c_fuzz`): arbitrary bytes parsed as JSON and passed as arguments to each of the eight tools
  over a filled fixture; no crash, no sanitizer report, output never beyond the buffer.

## 10. Implementation tasks

| task | paths | depends on |
|---|---|---|
| feedback-requests | `systems/club/feedback/requests/**` | kit (`club_id_*`), `lib/ds/textparts` implemented; for the rx test `lib/rt/rx` (present) or hub (T204) |
| feedback-reqtool | `systems/club/feedback/reqtool/**` | this header of `requests` (tests need its implementation), `people` (`people_name`, people slice and fold), T201 (`mcp_tool_t.flags`), kit (`club_slice`, `club_submit`), `lib/fmt/jdom`, `lib/fmt/eutime` |

Each writes a `README.md` in its module directory. Registering `requests_module` and `reqtool_toolset` in `root` is
one line each in the root task (T204).

## 11. Open questions for the lead

1. **The people type in `reqtool_ctx_t`.** `people.h` is not on this branch, so the stub has `const void *people`.
   Recommendation: when merging `people`, change the field to `const people_slice_t *people` and include the people
   header (one line, before feedback-reqtool starts). Alternative: ask `people` to name its struct tag
   (`struct people_slice`) so a forward declaration works.
2. **Slices over 256 KB before T20B.** Bodies 1.03 MB, comments 1.09 MB, history 288 KB (section 2). Recommendation:
   accept; replay of a full store costs about 5 s (10 s at worst), live writes far less than a millisecond. If
   T20B slips and replay time matters, cut the body to 512 bytes and comments to 2048 entries.
3. **`withdraw_request` and `set_request_status`.** They submit the same command. Recommendation: keep both: withdraw
   is the author's own act, has its own description and is the one destructive write; merging would make the model
   reason about author-only rules inside a general tool.
4. **Default filter of `list_requests`.** Every status (shows finished work, "how the system develops") or `open`
   (shorter). Recommendation: every status; the order puts recent movement on top anyway.

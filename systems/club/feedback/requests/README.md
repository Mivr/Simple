# requests: feature requests and bug reports of the club system

The state module of the `feedback` subsystem. People ask for new functions and report what does not work; each
request has a kind, a status that moves from idea to implemented (or reported to fixed), a title, a body, comments
and a full history of status changes and edits. Pure: no allocation, no globals, no recursion, no I/O. The contract
is `plan/wave2/feedback.md` sections 2 to 6, with the text limits of `plan/wave2.md` section 11, ruling 4. This file
records the limits and what was decided where the plan is silent.

## Limits

| what | constant | value |
|---|---|---|
| requests | `REQUESTS_CAP` | 1,024 |
| comments, all requests together | `REQUESTS_COMMENTS_CAP` | 4,096 |
| history entries (status changes and edits) | `REQUESTS_CHANGES_CAP` | 4,096 |
| title, bytes of UTF-8, at least 1 | `REQUESTS_TITLE_MAX` | 160 |
| body, bytes, may be empty | `REQUESTS_BODY_MAX` | 4,096 |
| comment, bytes, at least 1 | `REQUESTS_COMMENT_MAX` | 1,024 |
| status note, bytes, inline | `REQUESTS_NOTE_MAX` | 48 |

A full store is a rejection with its own reason; nothing is ever overwritten or dropped. A full history blocks status
changes, withdrawals and edits, not comments.

## Slices

| slice id | struct | bytes |
|---|---|---|
| `REQUESTS_SLICE_LIST` (`CLUB_SLICE_FEEDBACK + 0`) | `requests_slice_t`: 1,024 entries of 216 + 8 | 221,192 |
| `REQUESTS_SLICE_BODIES` (+ 1) | `requests_bodies_t`: 1,024 bodies of 4,104 | 4,202,496 |
| `REQUESTS_SLICE_COMMENTS` (+ 2) | `requests_comments_t`: 4,096 comments of 1,048 + 8 | 4,292,616 |
| `REQUESTS_SLICE_HISTORY` (+ 3) | `requests_history_t`: 4,096 changes of 72 + 8 | 294,920 |

Total 9,011,224 bytes. Each slice is below `HUB_SLICE_MAX_BYTES` (8,388,608). The bodies and comments slices are far
above the 256 KB guidance, accepted with ruling 4 because version tracking by call (`RX_VERSIONS_BY_CALL`) copies no
slice. A zero slice is the empty state. Entry index is id - 1 for requests and comments.

## Events

Version 1, rank 0. Commands are `EV_EPHEMERAL`, facts `EV_DURABLE`, no signals.

| id | name | payload | bytes |
|---|---|---|---|
| 0x0300 | `requests.open` | `requests_open_t` | 24 |
| 0x0301 | `requests.put_text` | `textparts_part_t` | 72 |
| 0x0302 | `requests.edit` | `requests_edit_t` | 24 |
| 0x0303 | `requests.set_status` | `requests_status_t` | 72 |
| 0x0304 | `requests.comment` | `requests_comment_t` | 24 |
| 0x0340 | `requests.opened` | `requests_open_t` | 24 |
| 0x0341 | `requests.title_part` | `textparts_part_t` | 72 |
| 0x0342 | `requests.body_part` | `textparts_part_t` | 72 |
| 0x0343 | `requests.edited` | `requests_edit_t` | 24 |
| 0x0344 | `requests.status_set` | `requests_status_t` | 72 |
| 0x0345 | `requests.commented` | `requests_comment_t` | 24 |
| 0x0346 | `requests.comment_part` | `textparts_part_t` | 72 |
| 0x0347 | `requests.rejected` | `requests_rejected_t` | 8 |

Payload layouts are pinned in `requests.h` by `_Static_assert` and in `tests/requests_layout_test.c`. A text part's
`owner` is `club_id_from_u32(n)`, n the request id (field 1 title, 2 body) or the comment id (field 3 comment).

## Reactor

`requests_react`, rank `CLUB_RANK_DOMAIN`, reads the four slices in the order above, `max_emit` 1. Every command
yields exactly one fact: its success fact or `requests.rejected` with the first failing check, in the order of
`feedback.md` section 3.3. The fact copies `corr` and `mono_ms` of the command. NULL arguments, a NULL slice, a type
that is not a command and a wrong version or size yield nothing. With no room in the emit buffer the reactor sets the
overflow mark (`n = cap + 1`), as `rx_emit` does.

| reason | when |
|---|---|
| `FULL` | 1,024 requests exist |
| `COMMENTS_FULL` | 4,096 comments exist |
| `CHANGES_FULL` | 4,096 history entries exist |
| `UNKNOWN` | no such request, or no such comment for a comment part |
| `NOBODY` | person id 0 |
| `MALFORMED` | a reserved byte, an id or `from` that must be 0, a bad bit, `at <= 0`, a note byte after `note_len`, `duplicate_of` without duplicate, a part `textparts_part_ok` refuses, a field outside 1..3, an owner that is not a `club_id_from_u32` value, including the zero id (owner 0) |
| `BAD_KIND` | kind not 1 or 2 |
| `BAD_STATUS` | status not 1..8 |
| `BAD_LENGTH` | a declared length outside its range |
| `BAD_TEXT` | invalid UTF-8 or a forbidden control character (title and note: 0x00..0x1F and 0x7F; body and comment: the same except TAB and LF) |
| `TEXT_NOT_EXPECTED` | a part that does not continue an announced, incomplete text, or a last part that does not reach the declared length |
| `NOT_AUTHOR` | edit or withdraw by someone other than the author |
| `CLOSED` | edit or withdraw of a request that is not open |
| `WITHDRAWN` | a status change of a withdrawn request by someone other than the author |
| `SAME_STATUS` | the request already has that status (and, for duplicate, that original) |
| `BAD_DUPLICATE` | the original is unknown, the request itself, or a duplicate |

A part's text is judged twice: `textparts_part_ok` already requires whole UTF-8 characters, so invalid UTF-8 inside a
part is `MALFORMED`; `BAD_TEXT` is what is left, a control character. The subject of a rejection is 0 for
`requests.open`, the decoded owner (or 0) for a part, and the request id otherwise.

## Folds

The rules of `feedback.md` section 4, plus these decisions:

- **Creation facts applied twice change nothing.** `requests.opened` applies to the list only when its id is
  `n_requests + 1`, and to the bodies only while the body slot is untouched (length and state zero), so a second
  `opened` after body parts keeps them. `requests.commented` applies to the comments only when its id is
  `n_comments + 1`, and to the list only when its id is one more than the sum of `n_comments` over all entries,
  which is the same condition seen from the list slice. A second `opened` of a request whose body was later edited
  to empty would set the declared length again; the reactor never emits one, and replay never feeds one.
- A part fact applies only when its `field` matches its type and its owner decodes. Text is applied with the
  capacity `min(declared length, buffer)`, so a corrupt declared length can never write past a buffer.
- A history entry copies `note_len` bytes of the note; the rest stays zero.
- Folds never fail and change nothing for NULL arguments, other types or wrong versions. `n_rejected` and
  `n_comments` saturate.

## Selectors

As `feedback.md` section 6. Pointers and strings point into the slice and stay valid until it is next folded; every
selector takes NULL slices. `requests_list` uses no buffer: it walks the entries once per written id (at most
1,024 x (skip + cap) comparisons). `requests_body_complete` does not check that the request exists.

## Layout

- `requests.h`: the public header. `src/requests_internal.h`: helpers shared by the sources.
- `src/requests_types.c`: the type table, `requests_row` and `requests_module`.
- `src/requests_react.c` (open, edit, comment, dispatch), `src/requests_react_status.c`,
  `src/requests_react_text.c`: the reactor. `src/requests_check.c`: text checks and emitting.
- `src/requests_fold.c` (list), `src/requests_fold_text.c` (bodies, comments, history): the folds.
- `src/requests_select.c`, `src/requests_list.c`: the selectors.
- `tests/reqfx.h`, `tests/reqfx.c`: a store of the four slices, builders, and a runner that reacts and folds.
- Tests: `requests_layout_test`, `requests_fold_test`, `requests_react_test` (open, edit, comment),
  `requests_status_test` (set status), `requests_text_test` (parts and put text), `requests_state_test` (the table of
  `feedback.md` section 3.4), `requests_capacity_test`, `requests_select_test`, `requests_replay_test`,
  `requests_rx_test` (the module wired into `lib/rt/rx` with `RX_VERSIONS_BY_CALL`).

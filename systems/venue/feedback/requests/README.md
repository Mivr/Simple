# feedback.requests

The domain module of the `feedback` subsystem of the `venue` system (`plan/wave5/port.md` sections 4.1, 4.5 (feedback
row), 4.10, D8 to D12, D33, D41; rulings T1, AD1, AE1; the T615a row of 11.2). It decides the four typed requests of the
feedback tools and keeps the book of feature requests and bug reports: kind, status from idea to implemented (or reported
to fixed), title, body, comments and the history of status changes and edits. It replaces the old `requests` module
(`systems/club/feedback/requests`: five commands, eight facts, four slices) and the submit and judge steps of `reqtool`.

| Part | Content |
|---|---|
| module name | `feedback.requests`; descriptor `requests_module` (`src/requests_glue.c`) |
| handles | `feedback.open`, `feedback.edit`, `feedback.set_status`, `feedback.comment` (the typed requests of `feedback_ask`, T615b) |
| emits | `feedback.opened`, `edited`, `status_set`, `commented`, `rejected`, `answered` |
| selector | `feedback.book` (`requests_book`, 1,146,912 bytes), folds `opened`, `edited`, `status_set`, `commented`, `rejected` |
| reads | `feedback.book` |
| state | `requests_state` (the book alone); no scratch, no tick, no conversation |

The module is pure: no writable data, no I/O, no calls into another module, no allocation, no recursion. The book is the
fold of the module's own facts, so state changes only in folds of its own records (AE1) and a refused step leaves nothing
open: there is no conversation, a request is shape A. It reads no other selector: the caller's person is the ticket's
`person` (a request carries no author), so `venue.people` is not read here (its names are the view's, T615c).

## Requests

Each request starts with the 32-byte `call_request`. A request whose `call` is outside its catalog ranges (tool above 159,
a reserved byte, a caller outside 1 to 3, arguments above 65,472 bytes, a system outside 1 to 16, a slot outside 1 to 5)
is dropped with no answer (ruling AF2). Every other request ends with exactly one `feedback.answered`, emitted last,
which copies the request's `call` whole: `outcome` `CHANGED` with `request` (the new id for an open, else the request),
or `REFUSED` with the first failing reason, after a `feedback.rejected` (subject, command, reason, field). The answer's
`duplicate_of` is the status request's value in every answer of `set_status` and 0 in the others; its read fields
(`position`, `word`, `kind`, `mine`, `missing`, tail) are 0 and empty. The time of every record is the step's: the head
time, in whole seconds, is what the fold stores (D11). A step of unknown time or of 0 seconds or less is refused
`MALFORMED`, as the old `at <= 0` was.

The checks run in the order of the old reactor (`requests.h` reasons 1 to 16 are unchanged). The text checks that the old
`put_text` command did after the creation are done here, before anything is emitted, so one request is one decision (D9).

| Request | Checks, in order; the first failure is the reason |
|---|---|
| `open` | `MALFORMED` (time, a reserved byte, a tail unlike title plus body); `NOBODY` (person 0); `BAD_KIND` (not 1 or 2); `BAD_LENGTH` (title 0 or above 160, body above 4,096); `FULL` (1,024 requests); `BAD_TEXT` (title field 1, body field 2); `FULL` (no room in the body pool) |
| `edit` | `MALFORMED` (time, a reserved byte, a tail, `edits` 0 or a bit above 2, a title length without its bit, a body length without its bit); `NOBODY`; `UNKNOWN`; `NOT_AUTHOR`; `CLOSED` (status not 1 to 4); `BAD_LENGTH` (title bit with 0 or above 160, body above 4,096); `CHANGES_FULL` (4,096 changes); `BAD_TEXT` (field 1 or 2); `CHANGES_FULL` (no room in the body pool) |
| `set_status` | `MALFORMED` (time, a reserved byte, a note above 48 or a tail unlike it, `duplicate_of` without duplicate); `NOBODY`; `UNKNOWN`; `BAD_STATUS` (0 or above 8); `BAD_TEXT` (the note, field 0, no TAB or LF); `SAME_STATUS` (also the same original for a duplicate); `WITHDRAWN` (a withdrawn request is touched by another); `NOT_AUTHOR` and `CLOSED` (a withdrawal); `BAD_DUPLICATE` (original unknown, the request itself, or a duplicate); `CHANGES_FULL` |
| `comment` | `MALFORMED` (time, the reserved bytes, a tail); `NOBODY`; `UNKNOWN`; `BAD_LENGTH` (0 or above 1,024); `COMMENTS_FULL` (4,096 comments); `BAD_TEXT` (field 3); `COMMENTS_FULL` (no room in the comment pool) |

Withdrawing is `set_status` with status 8, as the old tool submitted it. Texts are valid UTF-8 without control bytes; a
body and a comment may hold TAB and LF (old `requests_text_ok`, byte for byte). A new request's id is `n_requests + 1`
and a new comment's `n_comments + 1`, both after the count was compared with its limit (T1).

## The book and its folds

One selector holds everything, so that handler and fold decide on the same part (D49, AD1): 1,024 request entries of 224
bytes (title inline), 4,096 comment entries of 24 bytes, 4,096 history entries of 72 bytes, a 262,144-byte body pool and
a 262,144-byte comment pool, seven counters. A fold reads the book and its record only.

| Record | Effect | Counted in `n_unapplied`, nothing else changed |
|---|---|---|
| `opened` | entry `n_requests + 1` with the head time as `created_utc` and `changed_utc`, status 1, title, body; `missing` bits of the record kept | not `n_requests + 1`, a full list, a title above 160, a body above 4,096, a tail unlike the lengths |
| `edited` | `edited_utc`; the title and body of each bit replaced (the `missing` marks follow the record); one history entry while the history has room | an unknown request (0, above `min(n_requests, 1,024)`), a length above its limit, a tail unlike the lengths |
| `status_set` | `prev_status`, `status`, `changed_utc` (the head time), `changed_by`, `duplicate_of`; one history entry with the note while the history has room | an unknown request, a status or `from_status` outside 1 to 8, a note above 48, a tail unlike the note |
| `commented` | comment `n_comments + 1`, `commented_utc`, the request's count (saturating) | an unknown request, a comment other than `n_comments + 1`, a full list, a text above 1,024, a tail unlike the text |
| `rejected` | `n_rejected` (saturating) | never |

A text that does not fit its pool in a fold (only a stored record can ask for it: the handler checks first) is stored empty
with its `missing` mark. A record with a `missing` mark keeps the part that was stored and is read as incomplete
(`requests_title_complete`, `requests_body_complete`, `requests_comment_complete`), which is D12's `text_missing`.

## Pools (a difference from the old module)

The old module kept a 4,104-byte slot for every one of 1,024 bodies and a 1,048-byte slot for every one of 4,096
comments: 9,011,224 bytes of state, which the step engine digests twice for every handler call and every fold. The book
keeps the old counts (1,024 requests, 4,096 comments, 4,096 changes) and the old text limits, and stores the texts in two
pools of 256 KiB, in request order (a body edit moves the later bodies, so there is no garbage) and in comment order. A
text that does not fit the pool is refused with the reason of the store that is full: `FULL` for an open, `COMMENTS_FULL`
for a comment, `CHANGES_FULL` for an edit. This differs from the old module only where the old store held more than 256 KiB
of bodies or of comments, which no real data approaches; the figure is for the owner (see the report of T615a).

## Selectors for the ask and the view

`requests_get`, `requests_count`, `requests_title`, `requests_body`, `requests_comment_text` (views into the book, valid
until it is next folded), `requests_title_complete`, `requests_body_complete`, `requests_comment_complete`,
`requests_is_open`, `requests_list` (filter, order by change time then id, newest first), `requests_changes` and
`requests_comments_of` (in order, one page: `skip`, `room`, and `total` as the count of every match). Every selector takes
NULL and every id is checked against `min(n_requests, 1,024)`. A stored count above the arrays reads as the array.

## Values read from state (ruling T1)

`n_requests`, `n_comments` and `n_changes` are only compared with their limits before any addition and clamped to the
arrays before any index; every request is reached through `requests_get` or `requests_entry_at`, which check the id;
every pool size is computed in 64 bits by one function (`requests_pool_fits`) and every pool offset is checked against the
pool before a byte is read, moved or written; a tail is compared with the declared lengths before a byte is read; a stored
status outside 1 to 8 gives `from_status` 1 so that the fact stays valid. No time is used in a sum.

## Differences from the old module

- The author is the ticket's person; `at` is the head time (D11): `created_utc`, `changed_utc`, `edited_utc` and
  `commented_utc` are the head time of the record that set them, in seconds; a history entry's time is the head time.
- Text parts, `put_text`, `title_part`, `body_part`, `comment_part` and their order rules (`TEXT_NOT_EXPECTED`, ids in
  owners) are gone: the texts are tails of the fact (D10). `REQUESTS_REJECT_TEXT_NOT_EXPECTED` (11) is kept in the catalog
  and never emitted.
- The text checks of a part are made on the request; `BAD_TEXT` carries the field (1 title, 2 body, 3 comment, 0 note).
- `requests_body_complete` of a request that does not exist is false (the old one said true for any id up to 1,024).
- The list, bodies, comments and history slices are one selector `feedback.book`.
- `requests_list`, `requests_changes` and `requests_comments_of` take a `requests_page` (4 parameters at most).

## Old tests

Each old case keeps its name where its meaning survives; those that cannot are listed.

| Old file | New file | Cases without a counterpart |
|---|---|---|
| `requests_react_test` | `requests_open_test`, `requests_edit_test`, `requests_comment_test`, `requests_direct_test` | `facts_other_types_and_wrong_versions_yield_nothing` (a fact is not a request: `other_types_change_nothing`), `no_room_to_emit_marks_overflow` (the runtime owns the emit buffer; an emit past `most` refuses the step); the reserved-byte and tail cases of `open_malformed`, `edit_malformed`, `comment_malformed` and `set_status_malformed` are refused by the layout check before the handler and run in `requests_direct_test` |
| `requests_status_test` | `requests_status_test` | none |
| `requests_state_test` | `requests_state_test` | `a_new_request_starts_in_new_and_parts_never_move_it` is `a_new_request_starts_in_new` (no parts) |
| `requests_capacity_test` | `requests_capacity_test` | none; the counts at the limit are preset (a step digests the book), the pool cases are new |
| `requests_fold_test` | `requests_fold_test` | the part cases (`title_part_*`, `body_part_fills_the_body`, `comment_part_fills_a_known_comment`) are `opened_creates_a_new_entry_and_stores_its_texts` and `a_missing_mark_keeps_the_text_marked_incomplete`; the null and version cases (`other_types_wrong_versions_and_null_change_nothing` is `other_types_change_nothing`) |
| `requests_select_test` | `requests_select_test` | none |
| `requests_text_test` | `requests_open_test`, `requests_edit_test`, `requests_comment_test` | the thirteen part-order cases (`parts_in_order_complete_the_text`, `part_zero_restarts_the_text`, `skipped_part_is_not_expected`, `wrong_n_parts_is_not_expected`, `part_over_the_declared_length_is_not_expected`, `short_last_part_is_not_expected`, `part_after_completion_is_not_expected`, `part_for_a_declared_length_zero_is_not_expected`, `title_is_incomplete_until_its_last_part`, `put_text_malformed`, `put_text_unknown`, `put_text_text_not_expected`, `put_text_checks_run_in_the_listed_order`); `put_text_bad_text` is `open_bad_text`, `edit_bad_text`, `comment_bad_text`; `an_edit_resets_only_the_edited_field` and `part_for_a_comment_completes_the_comment` keep their names |
| `requests_replay_test` | `requests_stored_test` | `the_session_produces_only_durable_facts` (durability is the catalog's), `a_creation_fact_applied_twice_at_once_is_harmless` (one fold per record); `replaying_the_facts_into_zeroed_slices_gives_the_same_bytes` is `refold_gives_the_same_state` |
| `requests_rx_test` | `requests_stored_test` | the wiring (`the_module_wiring_validates_with_depth_two_and_fan_out_one`, `open_through_the_runtime_emits_and_logs_one_fact`) is the system's; `create_with_title_and_body_fills_the_slices` is `title_and_body_in_one_request`; `a_refused_command_is_a_logged_and_counted_fact` is in `open_malformed`; `replaying_the_log_rebuilds_the_same_slices` is `refold_gives_the_same_state` |
| `requests_layout_test` | `requests_module_test`, the catalog's layout tests | the type table and slice sizes (the book's sizes are `_Static_assert`s in `requests.h` and pinned in `the_limits_are_the_old_ones_and_the_book_is_pinned`) |

New tests: `title_and_body_in_one_request`, `changed_utc_is_the_head_time`, the T1 tests in `requests_stored_test`
(`stored_fold_outside_the_array_changes_nothing_in_a_full_state`, `open_on_a_stored_count_past_the_limit_is_refused_full`,
`comment_on_a_stored_count_past_the_limit_is_refused_full`, `a_change_on_a_stored_history_count_past_the_limit_is_refused`),
`every_request_ends_with_answered`, `only_one_answer_is_given_to_a_request`, `the_answer_copies_the_call_whole`, the pool
cases of `requests_capacity_test` and the fold cases of an unknown time, a tail and a stored pool.

## Files

| File | Content |
|---|---|
| `requests.h` | the book types and the sizes pinned by `_Static_assert`, the descriptor, the selectors, `requests_text_ok` |
| `src/requests_glue.h`, `src/requests_glue.c` | the glue of runtime 5.2: thunks, emit tables, handler, fold, selector and read tables, the descriptor, the six emit functions |
| `src/requests_open.c`, `requests_edit.c`, `requests_status.c`, `requests_comment.c` | the four handlers |
| `src/requests_reply.c`, `requests_call.c` | the answer and refusal, the call ranges and the tail split |
| `src/requests_fold.c`, `requests_fold_more.c`, `requests_body.c` | the five folds, the body pool (append, replace, move) |
| `src/requests_book.c`, `requests_text.c` | counts, ids, pool arithmetic, the text rule |
| `src/requests_select.c`, `requests_list.c` | the selectors |
| `tests/requests_bench.*`, `requests_direct.*` | the bench on the kit (the feedback subsystem with this module alone) and a direct harness for payloads the layout check refuses (test kits) |
| `tests/requests_*_test.c` | the cases above |
| `tests/requests_model*.c`, `requests_fuzz_*.c`, `requests_fuzz.c` | a model of the rules in standard C (explicit entries after the preset counts, the zero entries below them touched on demand), the generators and the fuzz target: a prelude of counts and pools at their limits, up to 12 stored records with extreme fields, then up to 3 requests, each delivered directly and compared with the model byte for byte, the emitted records checked against the catalog (layout and values) and folded into both, the book compared with the model at the end |

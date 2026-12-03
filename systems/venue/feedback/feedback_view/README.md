# feedback.view

The view module of Venue's `feedback` tool group (`plan/wave5/port.md` 4.1, 4.5 (feedback row), 6.3 text 2, D24, D35, D43,
D12, D29; rulings BB1, BF1, T1 to T4): it turns the one closing record `feedback.answered` into the bytes a client gets,
as one `call.reply` of rows (`lib/view/rows`), with every reply text of the old module `systems/club/feedback/reqtool`
(`reqtool_create.c`, `_list.c`, `_get.c`, `_history.c`, `_change.c`, `_status.c`, `_refuse.c`, `_line.c`).

| Part | Content |
|---|---|
| module name | `feedback.view`; descriptor `feedback_view_module` (`src/feedback_view_glue.c`) |
| handles | `feedback.answered` (`FEEDBACK_ANSWERED`, with its tail: the argument error text, or the internal-failure text of a refusal with reason 0) |
| emits | `call.reply` (`FEEDBACK_CALL_REPLY`), exactly one per answer, `conn` the answer's `call.ticket.conn` |
| reads | `feedback.book` (`requests_book`, through `requests_get`, `requests_title`, `requests_body`, `requests_list`, `requests_changes`, `requests_comments_of`, `requests_comment_text`), `venue.people` (`venue_people_name`) |
| state, selector, scratch | none; the module is pure |

The tool is `call.ticket.tool` (`FEEDBACK_TOOL_*`): 0 `request_feature`, 1 `report_bug`, 2 `list_requests`, 3 `get_request`,
4 `comment_on_request`, 5 `edit_request`, 6 `withdraw_request`, 7 `set_request_status`. What the modules that close a call
must put in `feedback.answered` (the contract of T615a and T615b as this view reads it):

| Tool | Outcome | Fields read | Text | `is_error` |
|---|---|---|---|---|
| 0, 1 | `CHANGED` | `request` (the new id), `missing` | `Added R-<n>.\n` and the request line; with `missing` not 0 `Added R-<n>, but its text was not fully stored; call edit_request with id R-<n> and the same title and body to send it again.\n` and the line | 0, 1 with `missing` |
| 2 | `READ` | `word` (0 any, 1 open, 2 to 12 the status words), `kind` (0 any, 1 feature, 2 bug), `mine`, `position` (the offset), the ticket's `person` | `<n> request(s) match status=<word> kind=<kind> author=<you|anyone>; showing <a>-<b>, latest status change first.\n` (or `.\n` for none), up to 20 request lines, and `<k> more request(s) not shown; call list_requests with offset <b> and the same filters to see <it|them>.\n` | 0 |
| 3 | `READ` | `request`, `position` (`comments_from`, 0 for the newest) | title line, `Status:`, `Author:`, `INCOMPLETE:` line, `Body:`, `History (<n>):` (the creation and the latest 20 changes), `Comments <a>-<b> of <total>, oldest first:` or `Comments: none`, and the "earlier comments" line; the comments that fit 24,000 bytes less 200 | 0 |
| 4 | `CHANGED` | `request`, `missing` | `Comment added to R-<n>.\n` and the line; with `missing` not 0 `, but its text was not fully stored; add it again with comment_on_request.\n` (text 2 of 6.3) | 0, 1 with `missing` |
| 5 | `CHANGED` | `request`, `missing`; the newest change of the request in the book holds the `edits` bits | `Edited R-<n> (the title).\n`, `(the body)`, `(the title and the body)` and the line; with `missing` not 0 `Edited R-<n>, but the new text was not fully stored; call edit_request again with the same text.\n` | 0, 1 with `missing` |
| 6 | `CHANGED` | `request` | `Withdrawn R-<n>.\n` and the line | 0 |
| 7 | `CHANGED` | `request` | `Status of R-<n>: <was> -> <status>[ of R-<d>].\n` and the line, from the request's `prev_status` and `status` | 0 |
| 0, 1, 4 to 7 | `REFUSED` | `reason`, `request`, `duplicate_of` (reason 16) | `Refused: <text>\n` and the request line when the request exists (below) | 1 |
| any | `BAD_ARGUMENTS` | the tail | the tail, and `\n` unless the tail ends with one | 1 |
| any other combination | | | `the requests are not available\n` for tools 2 and 3, else `the server could not store the change; nothing was changed\n` | 1 |

Refusal texts, as `reqtool_refuse.c` (the codes are the old ones, `FEEDBACK_REJECT_*`): 1, 2 and 3 name the full list, the
full comments and the full history with their counts; 12 `only the author of R-<n>, <name>, can edit or withdraw it; you
can comment on it instead.`; 13 `R-<n> is <status>; it can be edited or withdrawn only while it is open.`; 14 `R-<n> was
withdrawn by its author, <name>; only the author can reopen it.`; 15 `R-<n> is already <status>.`; 16 `R-<d> is itself a
duplicate of R-<e>; name R-<e> as duplicate_of instead.` (`d` is `answered.duplicate_of`, `e` the duplicate of that
request); 5 `you are not signed in as a person; nothing was changed.` (the old `reqtool_signed_in` text, with no request
line); every other reason `the server refused the command (reason <n>); nothing was changed. This is a fault of the
server: report it with report_bug.` and the same when 12 to 15 name a request the book does not hold. Reason 0 with a
tail is the module's internal-failure text, shown as the tail; with no tail it is broken.

A request line is `R-<id> <kind> <status>[ of R-<d>] since <date>[ (was <prev>)][ NEW][ MOVED][ INCOMPLETE]: <title> | by
<author> on <date> | <no comments | 1 comment, last <date> | n comments, last <date>>\n`. Status words depend on the kind
(`idea`/`reported`, `accepted`/`confirmed`, `planned`, `in_progress`, `implemented`/`fixed`, `declined`, `duplicate`,
`withdrawn`; a status above 8 reads `unknown`). Dates are local (`VENUE_CALENDAR_UTC_OFFSET_S`, `lib/fmt/eutime`) and
clamped to the years the library knows (stored times may be anything, ruling T1). `NEW` and `MOVED` hold when the time
is at most 7 days (inclusive) before the step's time, which is the call's admission time (the head's, in whole seconds);
a step of unknown time marks nothing (4.2, `a_step_of_unknown_time_decides_nothing_that_needs_it`). An incomplete title
reads `(title not fully received)`, an incomplete body `not fully received` and an incomplete comment `(comment text not
fully received)`; a partial text is never shown. A person without a name reads `person <id>`.

User texts (titles, bodies, comments, notes, names) are written with `rows_text` (D43: `reqtool` copied them as they
are); a body and a comment write each line feed followed by two spaces (layout literals around the text cells).

Stored values may be anything (ruling T1): every id and count read from the book goes through `requests_get`,
`requests_changes` and `requests_comments_of`, which clamp to the arrays; a stored `answered.word` above 12, `kind` above
2, `mine` above 1 or `mine` with person 0 is broken; a stored offset past the list is the old argument error `offset must
be an integer from 0 to <n>`, a stored `comments_from` past the comments is `comments_from must be an integer from 1 to
<n>`.

What is broken: a `text_bytes` unlike the tail's length; a tool above 7; an outcome the tool cannot give (`READ` for a
writing tool, anything but `READ` and `BAD_ARGUMENTS` for tools 2 and 3, `CHANGED` for a request the book does not hold,
an edit with no edit among the request's changes, a list shape no tool gives, a get of a request the book does not hold);
a missing selector. These can come only from a stored record (ruling T3); a reply is still given so the call ends. The
two texts are the old tool's "could not store" text and `the requests are not available` (accepted differences 1 and 2 of
`port.md` 6.4; the old tool had no "not available" text, the module follows `people_view` and `reservations_view`).

## Where the design was silent, and what was chosen

- The not-signed-in text is the view's answer to `REFUSED` reason `NOBODY` (the old tool refused before it submitted;
  `feedback_ask` may instead answer `BAD_ARGUMENTS` with the text, which this view also shows).
- An argument error text (and an internal-failure text) gets a `\n` unless it already ends with one, so `feedback_ask` may
  carry the old `reqtool_fail` text with or without it.
- `answered.missing` (not 0) is what turns an `Added`, `Comment added` or `Edited` reply into the "not fully stored"
  reply and an error; the `INCOMPLETE` marks of the request line follow the book's own `missing` marks. `requests` always
  answers with `missing` 0 (its handlers check the pools before anything is emitted), so these replies come only from a
  stored answer.
- The edited fields of an `Edited` reply are the `edits` bits of the newest change of the request in the book.
- The old 64-byte cut of a name (`REQTOOL_NAME_SHOWN`) cannot cut: a stored name is at most `PEOPLE_NAME_MAX` (64) bytes.
- The old `reqtool_put_not_stored` text is shown for every broken write and every refusal with reason 0 and no tail.

## Old tests

Each old reply case keeps its name where its text survives (D24; BB1 settles by the view test of the same name). The old
files `reqtool_create_test`, `_get_test`, `_list_test`, `_write_test` and `_status_test` are ported to `feedback_view_add_test`,
`_get_test`, `_list_test`, `_write_test` and `_status_test`; `reqtool_args_test`, `reqtool_table_test`, `reqtool_args_fuzz` and
the argument cases of the others are `feedback_ask`'s (T615b), the limits and part cases are `requests`'s.

| Old case | New |
|---|---|
| `the_record_reaches_the_log_before_the_title_and_body_parts`, `a_failed_body_part_stops_the_sending`, `a_multi_part_cyrillic_text_round_trips`, `a_too_small_answer_buffer_fails_the_call`, the title and body limit cases (`a_title_of_exactly_the_limit_is_accepted` and its seven neighbours) | none here: parts and buffers are gone (D10), the limits are `requests`'s and `feedback_ask`'s |
| `a_failed_part_answers_not_fully_stored_with_an_incomplete_line`, `a_failed_comment_part_answers_not_fully_stored` (text 2), `a_failed_edit_part_answers_not_fully_stored` | same names: the stored answer with `missing` |
| `a_failed_record_submit_changes_nothing`, `a_failed_comment_record_changes_nothing`, `a_failed_status_submit_changes_nothing` | same names: reason 0 with no tail |
| `a_caller_without_a_person_is_refused_and_nothing_is_submitted` | same name: reason `NOBODY` |
| `a_full_list_refuses_a_new_request`, `no_room_for_comments_is_refused_with_the_line`, `a_full_history_refuses_edits_but_not_comments`, `a_full_history_refuses_status_changes` | same names: the reasons `FULL`, `COMMENTS_FULL`, `CHANGES_FULL` (the second half of the third is a comment reply) |
| `the_author_edits_the_title_and_the_log_gets_record_then_parts`, `editing_both_sends_the_title_parts_then_the_body_parts` | `the_author_edits_the_title`, `editing_both_names_the_title_and_the_body` (the log part is `requests`'s) |
| `a_comment_of_exactly_the_limit_is_accepted_and_one_more_is_not`, `edited_text_at_the_limits`, `a_note_of_exactly_the_limit_is_stored_and_one_more_byte_is_not` (the refusal half) | `requests`'s and `feedback_ask`'s; the 48-byte note shown in the history keeps its name here |
| `every_status_may_follow_every_other_by_anyone` | same name for features and `..._in_the_words_of_a_bug` for bugs (two tests, each under the 5 second limit) |
| `an_offset_past_the_matches_names_the_range`, `comments_from_counts_back_from_the_given_comment` (the error half) | same names: the stored offset and `comments_from` past the list |
| every other case of the five files | same name, same expected strings |

New: `a_server_side_refusal_without_its_own_text_names_the_reason` (kept), `every_refusal_reason_has_its_text_and_the_line`,
`the_refusal_of_every_tool_reads_the_same`, `a_refusal_for_a_request_the_book_lacks_is_a_fault_no_line`,
`a_full_list_names_no_request_line_for_request_zero`, `a_refusal_with_the_internal_failure_text_shows_it_as_given`,
`an_added_request_not_in_the_book_is_not_recorded`, the broken cases (`feedback_view_broken_test`), the time cases
(`a_step_older_than_the_last_is_handled`, `a_step_of_unknown_time_decides_nothing_that_needs_it`,
`a_step_a_week_later_clears_the_marks`, `the_extreme_step_times_keep_every_mark_decided`),
`user_texts_are_written_as_reqtool_wrote_them` (every byte value 0 to 255 in a title, a body, a comment, a note and a
name), `a_body_and_a_comment_break_lines_with_two_spaces`, `an_argument_error_is_shown_as_given_with_one_line_end`, the
reply cases (`every_answer_gets_one_reply_for_its_conn`, `every_refusal_reason_gets_one_reply`, the descriptor) and
`the_largest_request_fits_the_text_budget_and_names_the_rest` (kept, with `the_largest_page_stays_within_the_text_budget`).

## Files

| File | Content |
|---|---|
| `feedback_view.h` | shapes, keys, limits, the descriptor |
| `src/feedback_view_on.c`, `src/feedback_view_plan.c` | the handler and the plan (which text, error or not) |
| `src/feedback_view_put.c`, `src/feedback_view_line.c` | dates, times, names, status words, indented text; the request line, the marks |
| `src/feedback_view_list.c` | the list, its filter, first and more lines |
| `src/feedback_view_get.c`, `src/feedback_view_history.c`, `src/feedback_view_comments.c` | the request, its history and its comments under the budget |
| `src/feedback_view_change.c`, `src/feedback_view_refusal.c`, `src/feedback_view_text.c` | the changed replies, the refusal texts, the argument, offset and broken texts |
| `src/feedback_view_glue.h`, `src/feedback_view_glue.c` | the glue of `runtime.md` 5.2: thunk, emit row, handler row, read rows, descriptor, emit function |
| `tests/feedback_view_bench.c`, `.h` | the bench: `requests` and this module on the kit with a stand-in of `venue.people`, seeding by folding stored records, and a direct harness |
| `tests/feedback_view_add_test.c`, `_write_test.c`, `_get_test.c`, `_list_test.c`, `_status_test.c` | the cases of the old create, write, get, list and status tests |
| `tests/feedback_view_refusal_test.c`, `_broken_test.c`, `_text_test.c`, `_time_test.c`, `_reply_test.c`, `_budget_test.c` | refusal texts, stored answers no tool gives, user texts, step times, one reply per answer, the budget |
| `tests/feedback_view_model*.c`, `.h`, `tests/feedback_view_fuzz.c` | a model of the replies in standard C written from `reqtool`, and the fuzz target: `feedback.answered` with extreme fields over a seeded book (30 long comments, 22 changes, partial texts, extreme times and ids), compared byte for byte |

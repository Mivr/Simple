# feedback.ask

The argument module of Venue's feedback tools (`plan/wave5/port.md` 4.1, 4.5 (feedback row), D8, D24, D28 and the T615b
row of 11.2; `plan/wave5/host.md` 5.1 its shape; `plan/wave5/arguments.md` "feedback" its order and texts; rulings BB1
and BF1). It reads the raw arguments of a `call.asked` with `lib/view/args` and `lib/view/argtext` in the order and with
the texts of the old `reqtool` (`systems/club/feedback/reqtool`), looks up what the old tool looked up before it
submitted (that a request exists, the number of requests a list filter matches, the comments of a request, the
caller's person), and turns the call into one typed request of `feedback.requests` (T615a) or the closing
`feedback.answered`.

| Part | Content |
|---|---|
| module name | `feedback.ask`; descriptor `feedback_ask_module` (`src/feedback_ask_glue.c`) |
| handles | `call.asked` (`FEEDBACK_CALL_ASKED`, with its tail: the arguments object) |
| emits | `feedback.open`, `feedback.edit`, `feedback.set_status`, `feedback.comment`, `feedback.answered` (each at most 1, one record per call) |
| reads | `feedback.book` (`requests_book`: `requests_get`, `requests_list`, `requests_comments_of`) |
| state | none; scratch `feedback_ask_scratch` (arena 262,144 and text 4,096 bytes, 266,240, Venue's scratch) |
| tool index | `call.ticket.tool` is the row of `feedback_table`: 0 `request_feature`, 1 `report_bug`, 2 `list_requests`, 3 `get_request`, 4 `comment_on_request`, 5 `edit_request`, 6 `withdraw_request`, 7 `set_request_status` (`FEEDBACK_TOOL_*`) |

## Order of checks

1. A `call.asked` whose fixed part is outside the ranges `feedback.answered` accepts (`ticket.tool` above 159, a caller
   outside 1..3, a non-zero reserved byte, a system outside 1..16, a slot outside 1..5, `args_bytes` above 65,472) is
   dropped without an answer (ruling AQ1, AF2, as `people.ask`). Only a stored record can carry one.
2. No `feedback.book` selector, no scratch or a smaller one, a tool of 8 or more, a tail not as long as `args_bytes`, or
   arguments that are not a JSON object (not JSON, a duplicate key, invalid UTF-8, another JSON type):
   `feedback.answered {REFUSED, reason 0}` with the internal-failure text `the requests are not available` as
   its tail (host 5.1; the catalog's reason 0), the wording `feedback_view` uses for its own broken answers (accepted
   differences 1 and 2 of `port.md` 6.4), so a client sees one text. Front sends only objects, so this is a defect path.
3. The unknown-key check over the whole object, the first unknown key in source order echoed as `reqtool` did
   (`ARGS_ECHO_MARK_CUT`: cut to 64 bytes at a UTF-8 boundary, bytes below 0x20 and 0x7F as `?`, `...` when cut):
   `unknown argument <key>; the arguments are <list>` with the lists `title and body`, `status, kind, mine and
   offset`, `id and comments_from`, `id and text`, `id, title and body`, `id and note`, `id, status, duplicate_of and
   note`.
4. The arguments in `reqtool`'s order; the first failure is `feedback.answered {BAD_ARGUMENTS}` with the text as its
   tail and no newline (the view adds one unless the text ends with it, as every old failure ended with `\n`).
5. For the five writing tools, when every argument holds and the ticket's `person` is 0:
   `feedback.answered {REFUSED, reason NOBODY (5), request, duplicate_of}` with no tail, `request` the given id (0 for
   `request_feature` and `report_bug`) and `duplicate_of` the given original (0 unless `set_request_status` with
   `duplicate`), as `feedback.requests` answers a person 0. The view shows the old text `Refused: you are not signed
   in as a person; nothing was changed.` (`feedback_view` README, "Where the design was silent").

| Tool | Order and texts |
|---|---|
| `request_feature`, `report_bug` | `title` (`argtext_feedback_line`, required, 1..160), `body` (`argtext_feedback_lines`, 0..4,096), signed in |
| `list_requests` | `status` (a string: `open` or a status word, else `status must be open or one of idea, ..., withdrawn`), `kind` (`feature` or `bug`, else `kind must be feature or bug`), `mine` (`mine must be true or false`; true with person 0: `mine needs a signed-in person`), `offset` (`args_i64` 0 to the matches less one, 0 when none: `offset must be an integer from 0 to <n>`) |
| `get_request` | `id` (with its existence), `comments_from` (1 to the request's comments, 1 when none: `comments_from must be an integer from 1 to <n>`) |
| `comment_on_request` | `id`, `text` (lines, required, 1..1,024), signed in |
| `edit_request` | `id`, `title` (line, optional, 1..160), `body` (lines, 0..4,096), `give title, body or both`, signed in |
| `withdraw_request` | `id`, `note` (line, 0..48), signed in |
| `set_request_status` | `id`, `status` (`status is required`; `open`, another type or an unknown word: `status must be one of idea, ..., duplicate`; `status withdrawn is set with withdraw_request`), `duplicate_of` against the status (`duplicate_of is required when status is duplicate`, `duplicate_of is allowed only with status duplicate`), then as an id with its existence, then `duplicate_of must name another request, not R-<id> itself`; `note`, signed in |

- Texts (`argtext_feedback_line`, `_lines`): `<name> is required`, `<name> must be a string`, the control text
  (`<name> must be one line without control characters`, or for body and text `<name> may contain line breaks and tabs
  but no other control characters`), `<name> must not be empty`, `<name> is too long: ...`; trimmed, every `\r` dropped
  and not counted.
- Ids (`argtext_request_id`): `<name> is required`, `<name> must be a request id such as R-12` (a wrong type or a bad
  value), then the lookup `<name>: there is no request R-<id>` (`requests_get` on the book, ids above
  `min(n_requests, 1,024)` unknown).
- Status and kind words fold ASCII upper case and read space and `-` as `_`, no trim; either word of a pair is taken
  whatever the request's kind.
- Signed in: the check comes after the arguments, as `reqtool_signed_in` did, so an argument error wins over person
  0; `list_requests` and `get_request` need no person (only `mine` true does: `mine needs a signed-in person` is an
  argument text, as it was).
- `answered.missing` is 0 in every answer this module gives (it never stores a text); `CHANGED` answers, and so
  `missing`, are `feedback.requests`'s.

## Outputs (the contract `feedback_view` and `feedback.requests` read)

Every record starts with the `call.asked` fixed part copied whole; reserved bytes are zero.

| Tool | Record |
|---|---|
| `request_feature`, `report_bug` | `feedback.open {kind 1 or 2, title_bytes, body_bytes}`, tail title then body (trimmed, without `\r`) |
| `list_requests` | `feedback.answered {READ, word, kind, mine, position = offset}`: `word` is the given word's number in the catalog's table (0 any, 1 open, 2 idea ... 12 withdrawn), `kind` 0 any, `mine` 0 or 1; no tail |
| `get_request` | `feedback.answered {READ, request, position = comments_from}`: absent, `position` is the request's comment count (0 when it has none), as the old `newest` |
| `comment_on_request` | `feedback.comment {request, text_bytes}`, tail the text |
| `edit_request` | `feedback.edit {request, edits, title_bytes, body_bytes}`: `edits` bit 1 for a given title, bit 2 for a given body (an empty body is given, length 0); tail title then body |
| `withdraw_request` | `feedback.set_status {request, status 8, duplicate_of 0, note_bytes}`, tail the note |
| `set_request_status` | `feedback.set_status {request, status 1..7, duplicate_of (0 unless duplicate), note_bytes}`, tail the note |

Who may change what, whether a request is open, a status already set, a duplicate of a duplicate and every capacity
are the handler's (`feedback.requests`), as they were the old reactor's. So is a text that does not fit the pools
(ruling BF1): the ask sends it and `requests` refuses it `FULL`, `COMMENTS_FULL` or `CHANGES_FULL`.

## Values from state (T1, D41)

The module reads the book only through `requests_get`, `requests_list` and `requests_comments_of`, which clamp every
stored count to its array; it never indexes the book itself. The counts it gets back are at most 1,024 and 4,096 and
are only compared and printed; the offset bound subtracts 1 from a count above 0. No stored value is used as an index,
a size or in other arithmetic.

## Files

| File | Content |
|---|---|
| `feedback_ask.h` | `feedback_ask_scratch` and the descriptor |
| `src/feedback_ask_glue.h`, `src/feedback_ask_glue.c` | the glue of `runtime.md` 5.2 |
| `src/feedback_ask_on.c` | the handler: envelope, selector, scratch, tool and tail checks, the reader, the answers, the signed-in check |
| `src/feedback_ask_shared.c` | the id with its lookup, the built range text, status and kind words |
| `src/feedback_ask_texts.c` | `request_feature`, `report_bug`, `comment_on_request`, `edit_request` |
| `src/feedback_ask_reads.c` | `list_requests`, `get_request` |
| `src/feedback_ask_status.c` | `withdraw_request`, `set_request_status` |
| `tests/feedback_ask_bench.c`, `_seed.c`, `.h` | the bench (the feedback catalog with `feedback.requests` and this instance, on the kit; stored facts folded to seed) and a direct harness for what the kit cannot deliver |
| `tests/feedback_ask_args_test.c`, `_ids_test.c` | every case of the old `reqtool_args_test.c`; `a_comment_text_that_is_not_a_string_is_named` (text 591 of `port.md` 6.3, the conformance script's only), every id lookup, stored counts past the arrays |
| `tests/feedback_ask_create_test.c`, `_list_test.c`, `_get_test.c`, `_write_test.c`, `_status_test.c` | the argument parts of the old create, list, get, write and status cases, by name |
| `tests/feedback_ask_call_test.c` | broken and dropped calls, the call prefix, one record per call |
| `tests/feedback_ask_view_test.c` | end to end through `feedback.view` (with `feedback.requests` and a stand-in `venue.people`): the NOBODY refusal, an argument error without its newline and a new request (its answer's `missing` 0) read as the old replies |
| `tests/feedback_ask_model*.c`, `.h`, `tests/feedback_ask_fuzz.c` | the fuzz target: up to 12 stored `feedback` facts with extreme fields (ids, authors, kinds, statuses, times) folded first, a book preset with stored counts past the arrays in one input of eight, then one call: structured arguments compared byte for byte with a model in standard C, or an arbitrary fixed part and tail; one input in sixteen (by a hash of the whole input, so a mutant of a kit input is not a kit input more often than any other) through the kit (its book compared with the directly folded one), the rest straight to the handler |

## Old cases (D24, BB1)

Every argument case of `reqtool`'s tests keeps its name here with its expected strings (without the final `\n`, which
the view adds). Where an old case went on to check the reply, this module pins the record the handler and the view
work from: the typed request with its texts, or the `READ` fields. The reply texts are `feedback_view`'s (T615c) and
the parity cases' (T618d).

- `arguments_must_be_an_object_when_a_tool_needs_one` keeps its name and now answers the internal-failure text, not
  `arguments must be an object` (host 4.9: `args_open` refuses a non-object, Front never sends one; as `people.ask`,
  `calendar.ask` and `reservations.ask`). Calls the old tests made with no arguments send `{}`.
- Ported with the record they produce: `the_record_reaches_the_log_before_the_title_and_body_parts` (one request
  carries title and body, D10), `someone_else_cannot_edit_and_is_told_to_comment`, `a_finished_request_cannot_be_edited`,
  `a_withdrawn_request_cannot_be_edited`, `only_the_author_can_withdraw`, `a_finished_request_cannot_be_withdrawn`,
  `withdrawing_twice_is_already_withdrawn`, `only_the_author_reopens_a_withdrawn_request`,
  `the_same_status_again_is_refused`, `a_duplicate_of_a_duplicate_names_the_original`,
  `anyone_may_comment_on_a_finished_or_withdrawn_request` (the refusal is the handler's), and the list, get and write
  cases whose first part is an argument.
- No counterpart here: the reply cases of `reqtool_list_test.c` (`the_latest_status_change_comes_first_then_the_higher_id`,
  `comments_do_not_reorder_and_are_counted_with_the_last_date`, `new_and_moved_hold_for_exactly_seven_days`,
  `dates_are_local_dates`, `one_more_request_is_named_in_the_singular`,
  `a_request_with_incomplete_text_is_marked_and_its_title_not_shown`, `an_unnamed_person_is_shown_by_number`,
  `the_largest_page_stays_within_the_text_budget`) and of `reqtool_get_test.c` (the history, body, incomplete, summer
  time and budget cases: `a_feature_from_idea_to_implemented_shows_its_whole_history`,
  `a_bug_from_reported_to_fixed_speaks_the_words_of_a_bug`, `a_duplicate_shows_the_status_of_its_original`,
  `the_history_shows_the_creation_and_the_latest_twenty_changes`, `a_request_whose_text_never_arrived_is_marked_incomplete`,
  `a_missing_title_alone_is_named_alone`, `a_missing_body_alone_is_named_alone_and_never_shown_as_empty`,
  `an_incomplete_comment_is_shown_as_not_received`, `sending_the_text_again_completes_the_request`, `times_follow_summer_time`,
  `the_largest_request_fits_the_text_budget_and_names_the_rest`) and `an_edit_changes_neither_status_nor_order` (a list
  reply after an edit whose arguments `edit_request`'s cases cover) are the view's; `a_full_list_refuses_a_new_request`, `no_room_for_comments_is_refused_with_the_line`,
  `a_full_history_refuses_edits_but_not_comments`, `every_status_set_again_is_refused`,
  `withdrawing_from_each_open_status_works_and_each_closed_not`, `a_server_side_refusal_without_its_own_text_names_the_reason`
  and `a_full_history_refuses_status_changes` are the handler's and the view's; the failed-submit and failed-part cases
  (`a_failed_part_answers_not_fully_stored_with_an_incomplete_line`, `a_failed_body_part_stops_the_sending`,
  `a_failed_record_submit_changes_nothing`, `a_failed_comment_part_answers_not_fully_stored`,
  `a_failed_comment_record_changes_nothing`, `a_failed_edit_part_answers_not_fully_stored`,
  `a_failed_status_submit_changes_nothing`) have none (texts arrive whole, D10; the host stores before any reply,
  accepted difference 1 of `port.md` 6.4); `a_too_small_answer_buffer_fails_the_call` has none (the text goes into the
  answer's tail); the table cases of `reqtool_table_test.c` (`the_toolset_has_eight_tools_in_their_fixed_order`,
  `descriptions_and_schemas_are_whole_texts_and_schemas_parse`, `descriptions_say_times_are_local`,
  `descriptions_state_the_limits_of_the_constants`, `schemas_state_the_limits_of_the_constants`,
  `the_mcp_layer_lists_the_tools_with_their_annotations`) are the catalog's rows (T610b, tool rows equal golden); the
  binding cases (`bind_reads_the_four_request_slices_and_the_people_slice`, `bind_fails_for_each_missing_slice`,
  `bind_fails_without_a_context_an_environment_or_a_caller`) have none (the host hands the book to the handler).

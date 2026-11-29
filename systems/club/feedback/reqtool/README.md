# reqtool: the tools of the feedback subsystem

The tool module of `feedback`: eight MCP tools over the `requests` state module that let the people who use the server
ask for features, report bugs, follow them, comment, edit, withdraw and move them between statuses. The contract is
`plan/wave2/feedback.md` sections 7 and 8 with the rulings of `plan/wave2.md` section 11 (4, 5, 12, 13 and 16 change
it); this file records the result and what was decided where the plan is silent.

## Toolset

`reqtool_toolset` = `"reqtool"`, the tools in this fixed order (`REQTOOL_*`; the index is in `CLUB_CALLED`, so new
tools are appended), `sizeof(reqtool_ctx_t)`, `bind`.

| # | tool | title | flags |
|---|---|---|---|
| 0 | `request_feature` | Request a feature | 0 |
| 1 | `report_bug` | Report a bug | 0 |
| 2 | `list_requests` | List requests | `MCP_TOOL_READ_ONLY` |
| 3 | `get_request` | Show a request | `MCP_TOOL_READ_ONLY` |
| 4 | `comment_on_request` | Comment on a request | 0 |
| 5 | `edit_request` | Edit a request | 0 |
| 6 | `withdraw_request` | Withdraw a request | `MCP_TOOL_DESTRUCTIVE` |
| 7 | `set_request_status` | Set the status of a request | 0 |

`bind(ctx, env)` copies `*env` and takes the four `requests` slices and `CLUB_SLICE_PEOPLE` with `club_slice`. It is
false for a NULL `ctx` or `env`, a NULL `env->call`, and any missing slice. Every change is immediate: nothing waits
for an outside system.

## Limits

| what | value |
|---|---|
| title, body, comment, note | `REQUESTS_TITLE_MAX` 160, `REQUESTS_BODY_MAX` 4,096, `REQUESTS_COMMENT_MAX` 1,024, `REQUESTS_NOTE_MAX` 48 bytes of UTF-8, after dropping CR and trimming ASCII whitespace |
| text of one answer | at most 24,000 bytes (ruling 16) |
| requests per `list_requests` call | `REQTOOL_PAGE` 20, then a line naming the next `offset` |
| changes in `get_request` | the creation and the latest `REQTOOL_CHANGES_SHOWN` 20 |
| comments in `get_request` | the newest that fit the budget, at most `REQTOOL_COMMENTS_PAGE` 20, then a line naming `comments_from` |
| a name | `people_name`, cut to `REQTOOL_NAME_SHOWN` 64 bytes at a character boundary; empty is `person <id>` |
| NEW, MOVED | within `REQTOOL_RECENT_S` (7 days), both ends included |

Every limit in a description, a schema or a message comes from the constants. Descriptions and schemas are `static
const` structs whose number fields are digit characters computed from the constants (`src/reqtool_table.c`, with a
`_Static_assert` on each number's width), so the table stays constant data and no number is copied into prose.

## Text

Plain text, every line ends with LF. Times are local (`lib/fmt/eutime`, `CLUB_UTC_OFFSET_S`): a date is
`YYYY-MM-DD`, a time `YYYY-MM-DD HH:MM`. Ids are `R-<n>`. Line breaks inside a body or comment are written as LF and
two spaces.

- The request line: `R-<id> <kind> <status>[ of R-<d>] since <date>[ (was <prev>)][ NEW][ MOVED][ INCOMPLETE]:
  <title> | by <author> on <date> | <no comments | 1 comment, last <date> | n comments, last <date>>`.
- `list_requests`: `<n> request(s) match status=<word|any> kind=<feature|bug|any> author=<you|anyone>; showing
  <a>-<b>, latest status change first.` (or `0 requests match ... .`), the lines, then, when more match, `<k> more
  request(s) not shown; call list_requests with offset <b> and the same filters to see them.` (`it` for one).
- `get_request`: title line, `Status:`, `Author:`, the `INCOMPLETE:` line when text is missing, `Body:`, `History
  (<n>):`, then `Comments <a>-<b> of <total>, oldest first:` or `Comments: none`, then, when `a > 1`, `<a-1> earlier
  comment(s) not shown; call get_request with comments_from <a-1> to see them.`
- Writes answer with the outcome (`Added R-n.`, `Comment added to R-n.`, `Edited R-n (the title).`, `Withdrawn
  R-n.`, `Status of R-n: <from> -> <to>.`) and then the request line.

A request whose title or body is not complete is marked `INCOMPLETE`, its title is `(title not fully received)`, its
body `not fully received`, an incomplete comment `(comment text not fully received)`. A partial text is never shown.

## Arguments and outcomes

Checked in this order before any command: arguments are an object (absent only for `list_requests`), no unknown key
(shown on one line, control bytes as `?`, cut at 64 bytes with `...`), each argument in schema order, then for write
tools a signed-in caller. Each failure is one line with `is_error` true.

- Ids: `R-<digits>`, `r-<digits>` or `<digits>` with surrounding whitespace, or a JSON integer, 1..4294967295; an id
  that does not exist is an argument error.
- Status words are ASCII case-insensitive; space and `-` read as `_`; words at one stage are synonyms. `list_requests`
  accepts `open`; `set_request_status` refuses `open` and `withdrawn`.
- `offset` is 0 to `max(0, matches - 1)`; `comments_from` is 1 to `max(1, comments)`, default the newest.
- A refusal (a `requests.rejected` fact, or a caller with person 0) is `is_error` true with a text starting
  `Refused: `, followed by the request line when the request exists. A reason without its own text names its code.
- A record command whose submit fails or yields neither fact: `the server could not store the change; nothing was
  changed`. A failed part stops the sending; the answer is the tool's "not fully stored" outcome, `is_error` true.

## Decisions where the plan is silent or the rulings changed it

- `list_requests` takes `offset` instead of `page`, and `get_request` takes `comments_from` (the number of the newest
  comment to show, counting from 1 = the oldest) instead of `comment_page` (ruling 16).
- The not-signed-in answer starts with `Refused: ` (ruling 13); the other argument errors do not.
- The UTF-8 check of `feedback.md` 8.1 has no message here: jdom yields only valid UTF-8, and trimming and dropping CR
  keep it valid.
- Commands go through `club_submit` with room for 2 facts (`requests_react` answers each command with exactly one),
  not 16: 16 events would not fit the 512-byte stack frame the gate allows.
- Texts are staged without CR in the answer buffer, before the record command, then cut into parts with
  `textparts_make`; the buffer is emptied before the answer is written. A buffer too small for the staged text makes
  the tool return false before anything is submitted. `reqtool_ctx_t` holds no scratch, so nothing is kept between
  calls.

## Layout

- `reqtool.h`: the public header. `src/reqtool_internal.h`: what the sources share.
- `src/reqtool_table.c`: descriptions, schemas, the tool table, `bind` and the toolset.
- `src/reqtool_args.c` (object, keys, texts, staging), `src/reqtool_args_id.c` (ids, integers, booleans),
  `src/reqtool_words.c` (kinds and status words), `src/reqtool_out.c` (writers, local time, names),
  `src/reqtool_line.c` (the request line), `src/reqtool_submit.c` (commands and text parts),
  `src/reqtool_refuse.c` (refusal texts).
- Tools: `src/reqtool_create.c`, `src/reqtool_list.c`, `src/reqtool_get.c` with `src/reqtool_history.c` (history and
  comments under the budget), `src/reqtool_change.c` (comment, edit), `src/reqtool_status.c` (withdraw, set status).
- `tests/rtfx.h`, `tests/rtfx.c`: a hub of `people_module` and `requests_module`, invented people, the bound toolset, a
  sink that can fail the n-th submit, the facts that reached the log, a JSON argument builder.
- Tests: `reqtool_table_test` (toolset, flags, limits in the texts, `tools/list` through `lib/fmt/mcp`, bind),
  `reqtool_create_test`, `reqtool_list_test`, `reqtool_get_test`, `reqtool_write_test` (comment, edit),
  `reqtool_status_test` (withdraw, set status, every transition), `reqtool_args_test` (every argument error).
  `reqtool_args_fuzz` (`c_fuzz`): input bytes as the arguments of all eight tools, raw or as the value of one known
  key, over a seeded store; every answer is non-empty, at most 24,000 bytes, valid UTF-8 and ends with LF.

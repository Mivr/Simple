# Wave 5: how the club tools read and check their arguments today

*2026-12-02 · inventory for the generic argument checker (`lib/fmt/argtab`, host.md section 4.9; rulings.md M10). Facts only: nothing here is a design.*

Scope: `systems/club`, 15 families, 99 actions, 15 tool modules (`root/app/src/registry.c`). Every rule below was read in
the source named next to it. Texts are byte-exact; `<x>` marks a variable part, `...` a part not copied. A text "ends
with `\n`" when its module appends a line feed (stated per module; the tables leave the `\n` out).

How to read a per-action table: rows are in the order the tool checks them; "where" is `tool` (argument code),
`state` (a lookup in a slice), `clock` (the call time), or `module` (an event module's reject, with its text).
"Order" lines give the exact check sequence when it differs from the row order.

Sections: 1 dispatcher and admission; 2 per family and action; 3 formats and helpers; 4 error-text catalogue;
5 what a plain field table can and cannot express; 6 argument values echoed in replies; 7 code, schema and test
disagreements; 8 re-verified rows and unfinished work.

## 1. Before any tool runs: dispatcher and admission

`lib/fmt/mcp/src/call.c` `mcpi_tools_call`, `lib/fmt/mcp/src/famcall.c` `mcpi_family_call`, `run_action`,
`strip_action`, `mcpi_admit_and_run`; `systems/club/root/app/src/caller.c` (admit). In this order:

| # | condition | answer | kind |
|---|---|---|---|
| 1 | body is not JSON, or any object in it repeats a key (`jdom` refuses duplicate keys, `JSON_E_SYNTAX`) | `Parse error` (`lib/fmt/mcp/src/mcp.c`) | JSON-RPC error, HTTP 400 |
| 2 | `params.name` missing or not a string | `Invalid params: name must be a string` | JSON-RPC error INVALID_PARAMS |
| 3 | `name` is not a family, but is the tool name of an action (old name) | `Unknown tool <name>: it is now the tool <family> with action <action>.` (`refuse_old_name`) | tool result, `isError` true |
| 4 | `name` is neither | `Unknown tool` | JSON-RPC error INVALID_PARAMS |
| 5 | `arguments` present and not an object (`null`, array, string, number, bool) | `Invalid params: arguments must be an object` | JSON-RPC error INVALID_PARAMS |
| 6 | `arguments` missing, or `action` missing | `action: required; give one of <a1>, <a2>, ..., <an>.` (the family's action names in registry order, `put_action_names`) | tool result, `isError` true |
| 7 | `action` not a string, or not an action name of the family (exact bytes) | `action: give one of <a1>, ..., <an>.` | tool result, `isError` true |
| 8 | always | `action` is removed and the object re-serialised and re-parsed (`strip_action`; numbers keep their exact text, `emit.c` `emit_number`; strings keep their bytes); the tool always gets a non-NULL object, possibly `{}` | - |
| 9 | caller admission (`app_admit`) | `Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in proxy.`; `Refused: this server has no people list.`; `Refused: the sign-in email cannot be used here.`; `Refused: the caller could not be added to the people list, because it is full.`; `Refused: the caller could not be added to the people list.` | tool result, `isError` true; before ANY argument check |
| 10 | the tool's own checks (section 2) | | |

Consequences for every tool: `arguments` is never NULL and never a non-object when a tool runs, so every module's
"arguments must be an object" / "arguments: give a JSON object." text and every "args == NULL" default path are
unreachable through the families; no tool ever sees an `action` key; duplicate keys never reach a tool; every JSON
string is valid UTF-8 (the parser checks it); `json_get_i64`/`json_get_u64` accept integer literals only (no fraction,
no exponent). A tool's "not available" text is unreachable in production: `app_bind_toolsets`
(`root/app/src/bind.c`) stops the server at start when a slice is missing.

Tests pinning this layer: `lib/fmt/mcp/tests` (family call, old names, action texts) and
`systems/club/root/app/tests/app_families_test.c` (registry and action names).

## 2. Per family and action

Module traits at a glance (details in each module's "Common" block):

| family | module | failure ends with `\n` | unknown-key text | key echo rule | availability checked |
|---|---|---|---|---|---|
| people | `people/peopletool` | no (refusals yes) | constant per action, names listed (`unknown argument; the arguments are name and email`) | no echo | before args |
| calendar | `calendar/caltool` | no | constant per action, names listed (`unknown argument; the arguments are limit and brand`); series: `list_series takes no arguments` | no echo | before args |
| sync | `root/synctool` | no | `Bad argument <key>: get_sync_status takes no arguments.` / `Bad argument <key>: sync_now takes only system.` | raw bytes, cut to 64 at UTF-8 boundary | status: after args; run: after args |
| feedback | `feedback/reqtool` | yes | `unknown argument <key>; the arguments are <list with "and">` | cut to 64, `?` for control, `...` when cut | bind only |
| money | `money/moneytool` | yes | `unknown argument: <key>.` | cut to 64, control NOT replaced | before args |
| notifications | `notify/alerttool` | yes | `unknown argument: <key>.` | cut to 64, `?` for control | AFTER args |
| pos | `pos/postool` | no | `unknown argument; the arguments are <a>, <b> and <c>` / `unknown argument; this tool takes no arguments` | no echo | before args |
| reservations | `reservations/resvtool` | yes | `unknown argument <key>` | cut to 64 + `...`, control as space, empty key as `-` | before args |
| shifts | `staff/shifttool` | yes | `unknown argument <key>; the arguments are <a>, <b>, <c>` / `unknown argument <key>; the tool takes no arguments` | cut to 64, `?` for control | before args |
| cash | `money/ledgertool` | yes | `unknown argument: <key>.` | cut to 64, control NOT replaced | before args |
| bank | `bank/banktool` | yes | `unknown argument: <key>.` | cut to 64, `?` for control | before args |
| invoices | `invoices/invtool` | yes | `unknown argument: <key>.` | cut to 64, `?` for control | AFTER args |
| books | `books/booktool` | yes | `unknown argument: <prefix><key>.` (prefix `lines[<i>].` inside submit_lines items) | cut to 64, `?` for control | before args (matching: before args) |
| monthend | `books/closetool` | yes | `unknown argument: <key>.` | cut to 64, `?` for control | before args (fiscal: after) |
| labour | `staff/labourtool` | yes | `unknown argument: <key>.` | cut to 64, `?` for control | before args |

In every module the first unknown key in SOURCE order answers, and the whole key list is checked before any value
(except sync.run, which walks keys and values together). The rest of section 2 is per module.

### people (tool module `systems/club/people/peopletool`)

Common to the four actions (`peopletool_open`, `peopletool_args.c`), in this order:
1. people slice missing: `the list of people is not available` (is_error).
2. `args == NULL`: accepted (no further key check). Not reachable through a family (see 0).
3. `args` not an object: `arguments must be an object`. Not reachable through a family.
4. any key not in the action's list: the action's unknown text (whole object scanned before any value is read; the first unknown key is not named).
Then the arguments in the order below; the first failure answers, nothing is submitted.

Formats (all in `peopletool_args.c`):
- `name`: JSON string, else `name must be a string`. `core_str_trim` (bytes space, \t \n \v \f \r at both ends). Then length 1..`PEOPLE_NAME_BYTES` (64) of the trimmed value, else `name must be 1 to 64 bytes (about 32 Cyrillic letters)` (built by `fail_name_length` from `PEOPLE_NAME_BYTES` and `PEOPLE_NAME_BYTES / 2`). Then `people_name_ok` (people/people/src/people_value.c: valid UTF-8, no byte < 0x20, no 0x7F, no leading or trailing space), else `name must be valid UTF-8 without control characters`. No case folding.
- `email`: JSON string, else `email must be a string`. Trimmed as above. Trimmed length > `PEOPLE_EMAIL_BYTES` (64): `email must be at most 64 bytes` (`fail_email_length`). Empty after trim is accepted (means "no email" / "clear"). Non-empty must pass `people_email_ok` (3..64 bytes, every byte 0x21..0x7E, exactly one `@`, not first, not last), else `email must look like name@example.com: printable ASCII, no spaces, exactly one @`. Case kept as given (the module compares emails case-insensitively, `people_email_equal`).
- `person`: missing: `person is required`. `json_get_u64` (integer literal only: no fraction, no exponent, no minus sign), value 1..`UINT32_MAX`; any other type or value: `person must be an integer from 1 to 4294967295` (`fail_person`, number written from `UINT32_MAX`).
- `include_removed`: JSON boolean, else `include_removed must be true or false`; default false.

#### people.list (`list_people`) — `peopletool_list_people`, `peopletool_tools.c`
Unknown text: `unknown argument; the argument is include_removed`.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | include_removed | boolean | optional, false | boolean | - | `include_removed must be true or false` | tool |

Reply: no argument echoed except that `include_removed` picks the head line (`Active people: N.` or `People: N (A active, R removed).`).

#### people.add (`add_person`) — `peopletool_add_person`
Unknown text: `unknown argument; the arguments are name and email`.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | name | string | required | UTF-8 line, trimmed | 1..64 bytes (`PEOPLE_NAME_BYTES`) | `name is required`; `name must be a string`; `name must be 1 to 64 bytes (about 32 Cyrillic letters)`; `name must be valid UTF-8 without control characters` | tool |
| 2 | email | string | optional, "" | email or empty, trimmed | 0..64 bytes (`PEOPLE_EMAIL_BYTES`) | `email must be a string`; `email must be at most 64 bytes`; `email must look like name@example.com: printable ASCII, no spaces, exactly one @` | tool |

Module rejects (`PEOPLE_REJECTED`, text by `peopletool_put_refusal`, `peopletool_text.c`):
- `PEOPLE_REJECT_EMAIL_TAKEN` (state: another person has this email, case-insensitive): `Refused: the email <email> already belongs to person <holder>.\n` followed by the holder's person line. `<email>` is the trimmed argument.
- `PEOPLE_REJECT_FULL` (state: 128 people): `Refused: the list of people is full (128 people, removed ones included).\n` (number from `PEOPLE_CAP`).
- `PEOPLE_REJECT_BAD_NAME`: `Refused: the name is not valid.\n`; `PEOPLE_REJECT_BAD_EMAIL`: `Refused: the email is not valid.\n`; other: `Refused: the change was not understood.\n` (not reachable after the tool's own checks, as far as read).
- Submit failure: `the change could not be recorded`.
Cross-field (not an error): `people_make_add` (people/people/src/people_make.c) stores an empty name when the name equals the email's local part, and builds no command when the stored name plus the email exceed `PEOPLE_ADD_TEXT_BYTES` (68 bytes); the tool then adds by email alone and renames in a second command (`add_by_email_then_rename`).
Reply: `Added.\n` + person line (`person <id>: <name>; email <email>` or `; no email`, then `; active` / `; removed`), read from state, not from the arguments.

#### people.update (`update_person`) — `peopletool_update_person`, `read_update`
Unknown text: `unknown argument; the arguments are person, name and email`.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | person | integer | required | id | 1..4294967295 | `person is required`; `person must be an integer from 1 to 4294967295` | tool |
| 2 | name | string | optional (absent = no rename) | as add | 1..64 | `name must be a string`; `name must be 1 to 64 bytes (about 32 Cyrillic letters)`; `name must be valid UTF-8 without control characters` | tool |
| 3 | email | string | optional (absent = keep; "" = clear) | as add | 0..64 | as add | tool |
| x | (name, email) | - | one of | - | - | `give name, email or both` (after all three read) | tool |

Module rejects: `NO_PERSON` (state): `Refused: there is no person <person>.\n`; `REMOVED` (state): `Refused: person <person> is removed and cannot be changed.\n` + person line; `EMAIL_TAKEN`: as add (`<email>` = trimmed argument); `BAD_NAME`/`BAD_EMAIL`/other as add. Email is submitted first (`PEOPLE_SET_EMAIL`), then name (`PEOPLE_RENAME`); a refusal of the email stops the rename (`submit_update`).
Reply: `Updated.\n` or `No change.\n` + person line of `person`.

#### people.remove (`remove_person`) — `peopletool_remove_person`
Unknown text: `unknown argument; the argument is person`.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | person | integer | required | id | 1..4294967295 | `person is required`; `person must be an integer from 1 to 4294967295` | tool |

Module rejects: `NO_PERSON` (state): `Refused: there is no person <person>.\n`. Removing a removed person is not a reject: `Already removed.\n` + person line.
Reply: `Removed.\n` / `Already removed.\n` + person line of `person`.

### calendar (tool module `systems/club/calendar/caltool`)

#### calendar.upcoming (`list_upcoming_events`) — `bound_upcoming_events` -> `caltool_list_upcoming_events` (`caltool.c`) -> `caltool_parse_query` (`caltool_args.c`)
Order: no calendar: `the calendar is not available`; `args == NULL`: defaults; not object: `arguments must be an object`; unknown key: `unknown argument; the arguments are limit and brand`; then limit, brand.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | limit | integer | optional, 20 (`CALTOOL_LIMIT_DEFAULT`) | `json_get_i64` | 1..50 (`CALTOOL_LIMIT_MIN`, `CALTOOL_LIMIT_MAX`) | `limit must be an integer from 1 to 50` (wrong type and out of range alike) | tool |
| 2 | brand | string | optional, all | brand name, ASCII case-insensitive (`caltool_lower_equal`), no trim | - | `brand must be a string`; `unknown brand` (state: no brand of that name in the calendar slice, `caltool_brand_by_name`) | tool, state |

Reply: no argument echoed.

#### calendar.find (`find_events`) — `caltool_find_events` (`caltool_find.c`) -> `caltool_parse_find` (`caltool_find_args.c`)
Order: no bound context: `the calendar is not available` (`caltool_tool_unavailable`, `caltool_plain.c`); `args == NULL`: `give date, or from_date and to_date`; not object: `arguments must be an object`; unknown key: `unknown argument; the arguments are date, from_date, to_date, brand, series_id and offset`; then `parse_nights`, `parse_brand`, `parse_series`, `parse_offset`.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1a | date | string | one of date / range | date `eutime_day_from_text` | 1970-01-01..2199-12-31 | `date must be a date as YYYY-MM-DD` (wrong type too) | tool |
| 1b | from_date | string | with to_date | date | as date | `from_date must be a date as YYYY-MM-DD` | tool |
| 1c | to_date | string | with from_date | date | as date | `to_date must be a date as YYYY-MM-DD` | tool |
| 2 | brand | string | optional | as upcoming | - | `brand must be a string`; `unknown brand` | tool, state |
| 3 | series_id | string | optional | UUID text (`club_id_from_uuid_text`) or else series name, ASCII case-insensitive; empty name never matches | - | `series_id must be a string`; `unknown series`; `more than one series has that name; give its id` | tool, state |
| 4 | offset | integer | optional, 0 | `json_get_i64` | >= 0 | `offset must be an integer, 0 or more` | tool |

Cross-field, in this order (`parse_nights`): date with from_date or to_date: `give either date or from_date and to_date, not both`; none of the three: `give date, or from_date and to_date`; only one of from/to: `from_date and to_date go together`; then (range) from_date format, to_date format, `to_date must not be before from_date`, length > 62 nights (`CALTOOL_FIND_NIGHTS_MAX`): `the range is at most 62 nights` (`range_too_long`). The presence checks run before any format check, so `{date:1, from_date:"x"}` answers the "not both" text.
A UUID-shaped series_id that names no series is not refused here (it then finds no events). unknown: what the reply says for it; not traced.
Reply: the night(s) and offset shape the list; the "more not shown" line names the next offset (not traced byte for byte).

#### calendar.series (`list_series`) — `caltool_list_series` (`caltool_series.c`)
Order: no context: `the calendar is not available`; not object: `arguments must be an object`; any member at all: `list_series takes no arguments`.
No arguments. Reply echoes nothing.

### sync (tool module `systems/club/root/synctool`)

Common: `synctool_arguments_are_an_object` (`synctool_text.c`): `args` neither NULL nor an object makes the tool return false (internal failure, JSON-RPC "Internal error"); not reachable through a family. Texts with a key echo it through `synctool_put_echo`: at most 64 bytes (`SYNCTOOL_ECHO_BYTES`), cut back to a UTF-8 boundary.

#### sync.status (`get_sync_status`) — `synctool_get_sync_status` -> `show_status` (`synctool_tools.c`)
Order: any member: `Bad argument <first key>: get_sync_status takes no arguments.` (first key in source order, echoed); then not bound: `Failed: the sync status is not available.` Note: the argument check runs BEFORE the availability check (the reverse of most modules).
Test: `synctool_status_test.c` line 191 (`Bad argument system: get_sync_status takes no arguments.`), line 202 (64-byte echo cut).
No arguments. Reply echoes nothing.

#### sync.run (`sync_now`) — `synctool_sync_now` -> `sync_chosen` -> `read_arguments`, `choose` (`synctool_tools.c`)
Order: members are walked in SOURCE ORDER and each is checked fully before the next (`read_arguments`): a key other than `system`: `Bad argument <key>: sync_now takes only system.`; `system` not a string (null included): `Bad argument system: it must be a string.` So `{"x":1,"system":2}` answers the unknown key and `{"system":2,"x":1}` the type. Then not bound: `Failed: the sync status is not available.`; then no adapters: `Refused: no outside systems are connected.`; then name lookup.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | system | string | optional, all systems | choice from the connected adapters' names (in production `pos`, `access`, `website`, `viva`, order of `app_adapters`), ASCII case-insensitive (`synctool_same_name`), no trim | - | `Bad argument system: it must be a string.`; `Bad argument system: no outside system is named "<system>"; the names are <n1>, <n2>, ....` (`put_unknown_system`; `<system>` echoed, cut to 64 bytes; names from state) | tool, state (the adapter list) |

Submit failure: `Failed: the sync request for <name> could not be recorded; nothing more was requested.`
Tests: `synctool_now_test.c` lines 101-129 (`{"system":3}`, `{"system":null}`, unknown name, empty name, 64-byte echo, `"till "` not trimmed, `{"systems":"till"}`).
Reply: `Requested a sync of <names>; it runs in the background.\n` + status lines; the names come from the adapter rows, not from the argument's spelling.

### feedback (tool module `systems/club/feedback/reqtool`)

Common (`reqtool_args.c`, `reqtool_args_id.c`, `reqtool_out.c`):
- Every failure text is followed by `\n` (`reqtool_fail` appends it; `reqtool_fail_arg` = name + rest + `\n`). The texts below are given without that `\n`.
- No slice-availability text: the slices are checked in `reqtool_bind` (`reqtool_table.c`), and a failed bind stops the server at start (`app_bind_toolsets`, `root/app/src/bind.c`).
- `reqtool_args_object(run, args, has_required)`: `args == NULL` accepted only for `list` (has_required false); NULL for the others or a non-object: `arguments must be an object`. NULL is not reachable through a family.
- `reqtool_args_known`: walks the keys in source order; the first unknown key answers `unknown argument <key>; the arguments are <list>`. `<key>` is cut to 64 bytes (`REQTOOL_KEY_SHOWN`) at a UTF-8 boundary, bytes < 0x20 and 0x7F shown as `?`, and `...` appended when cut (`put_key`).
- Text rule (`reqtool_arg_text`, `judge_text`), with `reqtool_text_rule_t {name, max, multiline, needs_text}`:
  missing and required: `<name> is required`; not a string: `<name> must be a string`; value trimmed (`core_str_trim`); `\r` bytes allowed anywhere, not counted and dropped before storing (`without_cr`, `reqtool_stage`, `reqtool_copy_text`); a control byte (< 0x20 or 0x7F; for multiline rules `\t` and `\n` allowed): multiline `<name> may contain line breaks and tabs but no other control characters`, one-line `<name> must be one line without control characters`; empty after trim and needs_text: `<name> must not be empty`; longer than max (bytes, without `\r`): `<name> is too long: <len> bytes, the limit is <max> bytes of UTF-8 (a Latin letter, digit or space is 1 byte, a Cyrillic letter 2, most emoji 4); shorten it by at least <len-max> bytes` (`too_long`). Order: control, empty, length.
  Rules: `title` (`REQUESTS_TITLE_MAX` 160, one line, needs text); `body` (`REQUESTS_BODY_MAX` 4096, multiline, may be empty); `text` (comment, `REQUESTS_COMMENT_MAX` 1024, multiline, needs text); `note` (`REQUESTS_NOTE_MAX` 48, one line, may be empty).
- Request id (`reqtool_arg_request`): missing and required: `<name> is required`; a JSON string (trimmed, optional prefix `R-` or `r-`, then 1+ ASCII digits, value 1..4294967295, no sign) or a JSON integer 1..4294967295 (`json_get_u64`); else `<name> must be a request id such as R-12`; then STATE: no such request: `<name>: there is no request R-<id>`.
- `reqtool_arg_range`: integer (`json_get_i64`) in [lowest, highest] else `<name> must be an integer from <lowest> to <highest>` (bounds computed from state for both users, see list and get).
- `reqtool_arg_bool`: `<name> must be true or false`.
- Signed-in check (`reqtool_signed_in`), last in every write: caller person 0: `Refused: you are not signed in as a person; nothing was changed.` (In production the admit step always sets a person, `root/app/src/caller.c`, so this is not reachable there.)
- Status and kind words (`reqtool_words.c`, `same_word`): ASCII upper case folded to lower, and space and `-` read as `_`; no trim. Status words: `open` (list only), `idea`/`reported` (new), `accepted`/`confirmed`, `planned`, `in_progress`, `implemented`/`fixed`, `declined`, `duplicate`, `withdrawn`. Either word of a pair is accepted whatever the request's kind. Kind words: `feature`, `bug`.
- Module rejects (`REQUESTS_REJECTED`, text `reqtool_put_refusal`, `reqtool_refuse.c`): `Refused: ` + reason text + `\n` + the request's line. Reasons: FULL `the list of requests is full (1024 requests); nothing was added. Tell the operator.`; COMMENTS_FULL `there is no room for more comments (4096 in all); the comment was not added. Tell the operator.`; CHANGES_FULL `there is no room for more status changes and edits (4096 in all); nothing was changed. Tell the operator.`; NOT_AUTHOR `only the author of R-<id>, <author name>, can edit or withdraw it; you can comment on it instead.`; CLOSED `R-<id> is <status>; it can be edited or withdrawn only while it is open.`; WITHDRAWN `R-<id> was withdrawn by its author, <author name>; only the author can reopen it.`; SAME_STATUS `R-<id> is already <status>.`; BAD_DUPLICATE `R-<duplicate_of> is itself a duplicate of R-<n>; name R-<n> as duplicate_of instead.`; anything else `the server refused the command (reason <n>); nothing was changed. This is a fault of the server: report it with report_bug.` Not stored: `the server could not store the change; nothing was changed`.

#### feedback.request (`request_feature`) and feedback.report (`report_bug`) — `reqtool_request_feature` / `reqtool_report_bug` -> `create`, `read_create` (`reqtool_create.c`)
Order: object; keys (`title and body`); title; body; signed in.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | title | string | required | one-line text, trimmed, `\r` dropped | 1..160 bytes (`REQUESTS_TITLE_MAX`) | `title is required`; `title must be a string`; `title must be one line without control characters`; `title must not be empty`; `title is too long: ...` | tool |
| 2 | body | string | optional, "" | multiline text | 0..4096 (`REQUESTS_BODY_MAX`) | `body must be a string`; `body may contain line breaks and tabs but no other control characters`; `body is too long: ...` | tool |

Module rejects reachable: FULL (state). Reply: `Added R-<id>.\n` + line; partial text store: `Added R-<id>, but its text was not fully stored; call edit_request with id R-<id> and the same title and body to send it again.\n`. The title appears in the request line read back from state.

#### feedback.list (`list_requests`) — `reqtool_list_requests`, `read_list` (`reqtool_list.c`)
Order: object (NULL allowed); keys (`status, kind, mine and offset`); status; kind; mine; offset.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | status | string | optional, any | choice: `open` or any status word | - | `status must be open or one of idea, reported, accepted, confirmed, planned, in_progress, implemented, fixed, declined, duplicate, withdrawn` (wrong type too) | tool |
| 2 | kind | string | optional, any | choice `feature`, `bug` | - | `kind must be feature or bug` | tool |
| 3 | mine | boolean | optional, false | - | - | `mine must be true or false`; `mine needs a signed-in person` (mine true and caller 0) | tool, caller |
| 4 | offset | integer | optional, 0 | - | 0..(matches - 1), or 0..0 when none match | `offset must be an integer from 0 to <highest>` | tool, STATE (the count of requests matching the other three filters) |

Reply: first line `<n> request(s) match(es) status=<word> kind=<word> author=you|anyone` + `; showing <offset+1>-<offset+shown>, latest status change first.`; `<word>` is the table's spelling of the matched word (for example `in_progress` for `In Progress`), `any` when absent; last line names the next offset.

#### feedback.get (`get_request`) — `reqtool_get_request`, `read_get` (`reqtool_get.c`)
Order: object; keys (`id and comments_from`); id (incl. existence); comments_from.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | id | string or integer | required | request id | 1..4294967295, must exist | `id is required`; `id must be a request id such as R-12`; `id: there is no request R-<id>` | tool, state |
| 2 | comments_from | integer | optional, the comment count | - | 1..comments of this request (1..1 when none) | `comments_from must be an integer from 1 to <total or 1>` | tool, STATE (comment count of `id`) |

Reply: whole request read from state; comments_from picks the newest comment shown.

#### feedback.comment (`comment_on_request`) — `reqtool_comment_on_request`, `read_comment` (`reqtool_change.c`)
Order: object; keys (`id and text`); id; text; signed in.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | id | string or integer | required | request id | must exist | as get | tool, state |
| 2 | text | string | required | multiline text | 1..1024 (`REQUESTS_COMMENT_MAX`) | `text is required`; `text must be a string`; `text may contain line breaks and tabs but no other control characters`; `text must not be empty`; `text is too long: ...` | tool |

Module rejects: COMMENTS_FULL (state). Reply: `Comment added to R-<id>.\n` (+ partial-store variant `..., but its text was not fully stored; add it again with comment_on_request.\n`).

#### feedback.edit (`edit_request`) — `reqtool_edit_request`, `read_edit` (`reqtool_change.c`)
Order: object; keys (`id, title and body`); id; title; body; `give title, body or both` (neither given); signed in.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | id | string or integer | required | request id | must exist | as get | tool, state |
| 2 | title | string | optional | one-line text | 1..160 | as request (no `is required`) | tool |
| 3 | body | string | optional | multiline text | 0..4096 | as request | tool |

Module rejects: NOT_AUTHOR, CLOSED (state: caller is the author; request open), CHANGES_FULL. Reply: `Edited R-<id> (the title|the body|the title and the body).\n` (which fields were GIVEN), or `Edited R-<id>, but the new text was not fully stored; call edit_request again with the same text.\n`.

#### feedback.withdraw (`withdraw_request`) — `reqtool_withdraw_request`, `read_withdraw` (`reqtool_status.c`)
Order: object; keys (`id and note`); id; note; signed in.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | id | string or integer | required | request id | must exist | as get | tool, state |
| 2 | note | string | optional, "" | one-line text | 0..48 (`REQUESTS_NOTE_MAX`) | `note must be a string`; `note must be one line without control characters`; `note is too long: ...` | tool |

Module rejects (`withdrawal_problem`, `requests_react_status.c`): SAME_STATUS (already withdrawn), WITHDRAWN, NOT_AUTHOR, CLOSED, CHANGES_FULL. Reply: `Withdrawn R-<id>.\n` + line.

#### feedback.set_status (`set_request_status`) — `reqtool_set_request_status`, `read_set`, `read_status_word`, `read_duplicate` (`reqtool_status.c`)
Order: object; keys (`id, status, duplicate_of and note`); id; status; duplicate_of rules; note; signed in.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | id | string or integer | required | request id | must exist | as get | tool, state |
| 2 | status | string | required | choice: any status word except `open` | - | `status is required`; `status must be one of idea, reported, accepted, confirmed, planned, in_progress, implemented, fixed, declined, duplicate` (wrong type, unknown word and `open`); `status withdrawn is set with withdraw_request` | tool |
| 3 | duplicate_of | string or integer | required iff status is duplicate | request id | must exist; not `id` | `duplicate_of is required when status is duplicate`; `duplicate_of is allowed only with status duplicate`; `duplicate_of must be a request id such as R-12`; `duplicate_of: there is no request R-<n>`; `duplicate_of must name another request, not R-<id> itself` | tool, state |
| 4 | note | string | optional | one-line text | 0..48 | as withdraw | tool |

Cross-field: duplicate_of presence against status (checked before duplicate_of's own type); duplicate_of != id. Module rejects: SAME_STATUS (state), WITHDRAWN (request withdrawn and caller not author), BAD_DUPLICATE (state: the original is itself a duplicate; text names `<duplicate_of>` from the argument), CHANGES_FULL. Reply: `Status of R-<id>: <old> -> <new>.\n` (words from state, by kind).

### money (tool module `systems/club/money/moneytool`)

Common (`moneytool_args.c`):
- Every failure text ends with `\n` (`moneytool_fail` -> `moneytool_put_line`); texts below omit it. `is_error` is set true at entry and cleared only on success.
- Context missing: `the money data is not available.` (not reachable in production: bind).
- `moneytool_args_object`: NULL accepted; non-object `arguments: give a JSON object.` (not reachable through a family).
- `moneytool_args_known`: first unknown key in source order: `unknown argument: <key>.`; `<key>` cut to 64 bytes (`MONEYTOOL_ARG_NAME_SHOWN`) at a UTF-8 boundary, control bytes NOT replaced (`moneytool_put_arg_name`, `moneytool_text.c`).
- `moneytool_required`: absent: `<name>: required.`; bad: the format's own text.
- Night (`moneytool_arg_night`): JSON string, `eutime_day_from_text` (exactly `YYYY-MM-DD`), then `moneytool_night_valid` (`SALES_NIGHT_MIN`..`SALES_NIGHT_MAX` = 2000-01-01..2099-12-31); any failure (type too): `<name>: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` (dates written from the constants).
- Euro amount (`moneytool_arg_cents`, `cents_from_number`): JSON NUMBER only (a string fails), its verbatim text must be 1..7 digits, optionally `.` and 1..2 digits; no sign, no exponent; value <= `MONEYTOOL_EURO_MAX` (1000000) euro; one decimal is tenths (`1.5` = 150 cents). Any failure: `<name>: give euro as a number from 0 to 1000000 with at most two decimals.`

#### money.get (`get_night_income`) — `moneytool_get_night_income`, `night_from_args`, `event_night` (`moneytool_get.c`)
Order: object; keys (`date`, `event_id`); exactly one of date / event_id (before any format check); then the given one.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1a | date | string | one of | night | 2000-01-01..2099-12-31 | `date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` | tool |
| 1b | event_id | string | one of | UUID (`club_id_from_uuid_text`), no trim | - | `event_id: not a UUID.` (wrong type too); `event_id: no event with this id in the calendar.` (state: `cal_event` NULL or brand 0); `event_id: the event's night is not between 2000-01-01 and 2099-12-31.` (state: the event's night) | tool, state |

Cross-field: both or neither: `give either date or event_id.`
Reply: the night's date and weekday (from the night, whichever argument gave it).

#### money.list (`list_income`) — `moneytool_list_income`, `range_from_args`, `offset_from_args` (`moneytool_range.c`)
Order: object; keys (`from_date`, `to_date`, `offset`); from_date (required); to_date (required); order; length; offset.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | from_date | string | required | night | 2000..2099 | `from_date: required.`; `from_date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` | tool |
| 2 | to_date | string | required | night | 2000..2099 | `to_date: required.`; `to_date: give a night as ...` | tool |
| 3 | offset | integer | optional, 0 | `json_get_i64` | 0..62 (`MONEYTOOL_RANGE_MAX_NIGHTS`) | `offset: give a whole number from 0 to 62.` | tool |

Cross-field: `to_date: must not be before from_date.`; `from_date, to_date: the range holds <n> nights; at most 62.` (`too_many_nights`). Both run before offset is read.
Reply: the range's nights; the "not shown" line names the next offset.

#### money.set_forecast (`set_night_forecast`) — `moneytool_set_night_forecast`, `forecast_from_args`, `read_part`, `parts_consistent` (`moneytool_set.c`)
Order: object; keys (`date, expected, low, high, bar, door`); date; expected; low; high; bar; door; cross checks.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | date | string | required | night | 2000..2099 | `date: required.`; `date: give a night as ...` | tool |
| 2 | expected | number | required | euro amount | 0..1000000.00 | `expected: required.`; `expected: give euro as a number from 0 to 1000000 with at most two decimals.` | tool |
| 3 | low | number | optional | euro amount | same | `low: give euro as ...` | tool |
| 4 | high | number | optional | euro amount | same | `high: give euro as ...` | tool |
| 5 | bar | number | optional (0 when absent) | euro amount | same | `bar: give euro as ...` | tool |
| 6 | door | number | optional (0 when absent) | euro amount | same | `door: give euro as ...` | tool |

Cross-field, in this order: `low: must not be above expected.`; `high: must not be below expected.`; `bar, door: together must not be above expected.`
Module rejects (`FORECAST_REJECTED`, `put_refused`): OLDER (state: the stored forecast was made later than this call): `Refused: the stored forecast of <date> was made later (<local time>) than this call; nothing changed.`; FULL (state): `Refused: the forecast table is full (<FORECAST_NIGHTS_CAP> nights); nothing changed.`; other: `Refused: the forecast is not valid (reason <n>); nothing changed.` Each followed by the stored-forecast line. Not recorded: `Not set: the change could not be recorded.` (is_error false).
Reply: `Forecast for night <date> (<weekday>): ...` (date from the argument); `Set; it replaces the forecast made ... (expected <x> EUR).` from the earlier state.

### notifications (tool module `systems/club/notify/alerttool`)

Common (`alerttool_args.c`, `alerttool_put.c`):
- Failure texts end with `\n` (`alerttool_fail` -> `alerttool_put_line`); omitted below. `is_error` true at entry.
- `alerttool_args_object`: NULL accepted; non-object `arguments: give a JSON object.` (not reachable through a family).
- `alerttool_args_known`: first unknown key in source order: `unknown argument: <key>.`; `<key>` cut to 64 bytes (`ALERTTOOL_ARG_NAME_SHOWN`) at a UTF-8 boundary, bytes < 0x20 and 0x7F shown as `?`, no `...` (`alerttool_put_arg_name`).
- Whole number (`alerttool_whole_number`): JSON NUMBER whose verbatim text is 1..9 ASCII digits (so no sign, fraction or exponent; leading zeros cannot occur in JSON), value <= max. A string fails.
- Date (`alerttool_arg_date`, `day_from`): JSON string, `eutime_day_from_text`, day within `ALERTTOOL_FIRST_DATE_DAY`..`ALERTTOOL_LAST_DATE_DAY` (2000-01-01..2099-12-31); failure (type too): `<name>: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.`
- Note (`alerttool_arg_note`): JSON string, NOT trimmed, 1..`NOTIFY_NOTE_MAX` (160) bytes, every character valid UTF-8 (`json_utf8_seq_len`) and no byte < 0x20 or 0x7F (tabs and line breaks refused); any failure (type too): `note: give 1 to 160 bytes of text without line breaks.`
- Not available: `notifications are not available.` — checked AFTER the arguments in both actions (`alerttool_list_notifications`, `mark_args`); not reachable in production.

#### notifications.list (`list_notifications`) — `alerttool_list_notifications`, `list_args`, `status_arg`, `dates_arg`, `offset_arg` (`alerttool_list.c`)
Order: object; keys (`status`, `from_date`, `to_date`, `offset`); status; from_date; to_date; from/to order; offset.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | status | string | optional, `open` | choice `open`, `done`, `all`; exact bytes (case-sensitive, no trim) | - | `status: give open, done or all.` (wrong type too) | tool |
| 2 | from_date | string | optional, no lower bound | date | 2000..2099 | `from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` | tool |
| 3 | to_date | string | optional, no upper bound | date | 2000..2099 | `to_date: give a date as ...` | tool |
| 4 | offset | integer | optional, 0 | whole number | 0..2048 (`NOTIFY_CAP`) | `offset: give a whole number from 0 to 2048.` | tool |

Cross-field: `to_date: must not be before from_date.` (only bites when both are given; the defaults are 0 and `INT32_MAX`).
Reply: head line names the dates given (` raised <from> to <to>`, ` raised from <from>`, ` raised up to <to>`) and the status noun; the "not shown" line names the next offset.

#### notifications.mark_done (`mark_notification_done`) — `alerttool_mark_notification_done`, `mark_args`, `id_arg` (`alerttool_mark.c`)
Order: object; keys (`notification_id`, `note`); notification_id (type, range, then existence); note; availability.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | notification_id | integer | required | whole number | 1..2048 (`NOTIFY_CAP`) | `notification_id: required.`; `notification_id: give a whole number from 1 to 2048.`; `notification_id: no notification <n>.` (state: `notify_get`) | tool, state |
| 2 | note | string | optional | note | 1..160 bytes | `note: give 1 to 160 bytes of text without line breaks.` | tool |

Module rejects (`put_failure`): NOTES_FULL (state): `Refused: there is no room left for notes (<free> bytes free); mark it done without a note or with a shorter one. Nothing changed.`; other: `Refused: the change is not valid (reason <n>); nothing changed.`; not recorded: `Not marked: the change could not be recorded.`
State-dependent non-error: already done -> `Unchanged: notification <n> was already done by <person> <time>.` (+ `The note was not saved: a done notification keeps what it has.` when a note was given).
Reply: `Done: notification <n>.` / `Done: notification <n>; the note was not saved completely.` (`<n>` from the argument).

### pos (tool module `systems/club/pos/postool`)

This module is already table-driven: each tool has a `postool_spec_t` of `{name, parse function, required}` rows (`postool_tools.c`), run by `postool_parse` (`postool_args.c`), then a run function that does the cross-field and state checks.
Common (`postool_run`, `postool_call.c`; `postool_parse`, `postool_args.c`):
1. catalog slice missing: `the catalog is not available` (not reachable in production).
2. `args` not NULL and not an object: `arguments must be an object` (not reachable through a family).
3. any unknown key (whole object scanned first): `unknown argument; the arguments are <a>, <b> and <c>` built from the spec rows in spec order (`put_names`: `, ` between, ` and ` before the last; one row gives `unknown argument; the arguments are product_id`, plural kept); a spec with no rows: `unknown argument; this tool takes no arguments`.
4. rows in SPEC ORDER (not source order): absent and required: `<name> is required`; present: the row's parse function.
5. the run function's cross-field and state checks.
No failure text ends with `\n`. Failures set `is_error`.

Parse functions (`postool_args.c`, `postool_numbers.c`):
- `product_id` (`postool_parse_product_id`, `product_text`): a JSON string: optional prefix `new-` (case-sensitive; marks a local key), then no leading `0` unless the text is one byte, 1..10 ASCII digits (`postool_digits`), value 1..4294967295; no trim. Or a JSON integer 1..4294967295 (`json_get_u64`; never a key). Failure: `product_id must be an id from list_products, for example 17 or new-231`.
- `name` (`postool_parse_name`, `name_text_ok`): JSON string, trimmed, 1..`POS_NAME_BYTES` (56) bytes, no byte < 0x20 or 0x7F (no further UTF-8 check beyond the JSON parser's). Failure (type too): `name must be 1 to 56 bytes of text (about 28 Cyrillic or 56 Latin letters) without control characters` (`refuse_name`, numbers from `POS_NAME_BYTES`).
- `category` (`postool_parse_category`): any JSON string, even empty, not trimmed: else `category must be a string`. Resolved later by `postool_find_category` (`postool_lookup.c`, STATE): first a category NAME, compared with `pos_fold_equal` (catalog/src/catalog_text.c: same byte length, ASCII A-Z and Cyrillic А-Я/Ѐ-Џ folded to lower case, length <= 56), gone categories skipped, lowest group id wins; then `new-<digits>` (no leading 0) as a local category key; then `<digits>` as a POS group id (not a local one) that exists. None: `unknown category; list_categories shows them`.
- `search` (`postool_parse_search`): JSON string, trimmed, 1..56 bytes; failure (type too): `search must be 1 to 56 bytes of text`.
- `include_retired`: boolean, else `include_retired must be true or false`.
- `offset` (`offset_up_to`): `json_get_u64` <= most; else `offset must be a whole number from 0 to <most>`; most = `POS_ITEMS_CAP` (512) for list_products, `POS_CHANGES_CAP` (256) for check_changes.
- `price_eur` (`postool_parse_price_eur`, `euro_to_cents`): a JSON string OR a JSON number (its verbatim text); 1..4 digits, optionally `.` and 1..2 digits, nothing else (no sign, exponent, spaces; leading zeros allowed in a string), value <= `POS_PRICE_MAX_CENTS` (100000 cents = 1000 EUR); one decimal = tenths. Failure: `price_eur must be euro with at most two decimals, from 0 to 1000, for example 6.50`.
- `price_cents` (`postool_parse_price_cents`): JSON number whose text is 1..6 digits, value <= 100000. Failure: `price_cents must be whole cents from 0 to 100000, for example 650 for 6.50 EUR`.
- `tax_group`, `unit` (`positive`): `json_get_u64` 1..4294967295; else `tax_group must be a positive integer` / `unit must be a positive integer`.
- `order` (`postool_parse_order`): JSON number whose text is 1..4 digits, value <= `POS_CATEGORY_ORDER_MAX` (9999); else `order must be a whole number from 0 to 9999`.
- Product lookup (`postool_find_product`, STATE): a key (`new-`) must name a product; a number is a POS id mapped by `pos_key_of_pos_id`; then `pos_view` must succeed; else `unknown product_id; list_products shows the ids`.

Module rejects for product requests (`postool_refuse`, `postool_refuse.c`), all `Refused: ` + : ITEMS_FULL `the catalog holds 512 products, the most it can.`; CHANGES_FULL `256 changes are waiting or failed, the most the catalog holds; get_product_change lists them.`; BAD_NAME `the name is not valid text.`; BAD_PRICE `the price must be from <0 amount> to <max price>.`; UNKNOWN_ITEM `unknown product.`; UNKNOWN_GROUP `unknown category.`; UNKNOWN_TAX_GROUP `no product on the POS uses tax group <tax_group>; list_categories shows the values in use.`; UNKNOWN_UNIT `no product on the POS uses unit <unit>; list_categories shows the values in use.`; NO_DEFAULTS `no product of <category> is on the POS to copy the tax group and unit from; give tax_group and unit (list_categories shows the values in use).`; DUPLICATE_NAME `<id> in <category> already has that name.\n<product line>` (or `another product of that category already has that name.`); NOT_ON_POS `<id> is gone from the POS and cannot be changed here.` / `<id> is deleted on the POS and cannot be changed here.` / `the product is not on the POS and cannot be changed here.`; CATEGORY_GONE `category <id> is gone from the POS.`; other `the catalog did not accept the request (reason <n>).`. NO_CHANGE is not an error: `Unchanged; the product already reads so.` Other outcomes: `the catalog did not answer the request`, `the catalog could not record the request`.
Category rejects (`postool_refuse_category`, `postool_category_refuse.c`): DUPLICATE_NAME `category <id> already has that name.\n<line>`; GROUPS_FULL `the catalog holds <POS_GROUPS_CAP> categories, the most it can.`; CATEGORY_LOCKED `category <id> has settings on the POS that a change sent from here would erase (a remark, a picture, accounting codes or a stand); change it in the POS back office.`; CATEGORY_NAME_CUT `the POS name of category <id> is longer than 56 bytes and a change sent from here would cut it; give a new name as well, or change it in the POS back office.`; CATEGORY_GONE `category <id> is gone from the POS.`; BAD_NAME `the name is not valid text.`; BAD_ORDER `the order must be a whole number from 0 to 9999.`; UNKNOWN_GROUP `unknown category.`; other as above.

#### pos.list_products (`list_products`) — `postool_tool_list_products`; spec `products_args`; run `postool_list_products`, `query_of` (`postool_list.c`)

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | category | string | optional | category reference | - | `category must be a string`; `unknown category; list_categories shows them` (run) | tool; state |
| 2 | search | string | optional | text, trimmed, folded match | 1..56 | `search must be 1 to 56 bytes of text` | tool |
| 3 | include_retired | boolean | optional, false | - | - | `include_retired must be true or false` | tool |
| 4 | offset | integer | optional, 0 | - | 0..512 | `offset must be a whole number from 0 to 512` | tool |

Order: unknown keys; category type; search; include_retired; offset; category lookup. Reply: the closing line names the next offset.

#### pos.list_categories (`list_categories`) — spec empty; run `postool_list_categories`
Any member: `unknown argument; this tool takes no arguments`.

#### pos.add_product (`add_product`) — spec `add_args`; run `postool_add_product`, `add_cross_rules` (`postool_write.c`)

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | name | string | required | name | 1..56, trimmed | `name is required`; name text | tool |
| 2 | category | string | required | category reference | - | `category is required`; `category must be a string`; `unknown category; list_categories shows them` (run, after the price rules) | tool, state |
| 3 | price_eur | string or number | one of price_eur / price_cents | euro | 0..1000.00 | price_eur text | tool |
| 4 | price_cents | number | one of | cents | 0..100000 | price_cents text | tool |
| 5 | tax_group | integer | optional (0 = copy from the category) | - | 1..4294967295 | `tax_group must be a positive integer` | tool; module (UNKNOWN_TAX_GROUP) |
| 6 | unit | integer | optional (0 = copy) | - | 1..4294967295 | `unit must be a positive integer` | tool; module (UNKNOWN_UNIT) |

Cross-field (run, in order): both prices: `give the price as price_eur or as price_cents, not both`; neither: `give the price as price_eur or as price_cents`; then category lookup.
Module rejects reachable: ITEMS_FULL, CHANGES_FULL, BAD_NAME, BAD_PRICE, UNKNOWN_GROUP, UNKNOWN_TAX_GROUP, UNKNOWN_UNIT, NO_DEFAULTS (tax_group/unit absent and no product of the category on the POS), DUPLICATE_NAME, CATEGORY_GONE. The refusal texts echo `tax_group`, `unit` and the resolved category.
Reply: `Requested; not yet on the POS.\n` + product line from state.

#### pos.update_product (`update_product`) — spec `update_args`; run `postool_update_product`, `update_cross_rules`

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | product_id | string or integer | required | product id | - | `product_id is required`; product_id text; `unknown product_id; list_products shows the ids` (run) | tool, state |
| 2 | name | string | optional | name | 1..56 | name text | tool |
| 3 | category | string | optional | category reference | - | `category must be a string`; unknown category (run) | tool, state |
| 4 | price_eur | string or number | optional, not with price_cents | euro | | price_eur text | tool |
| 5 | price_cents | number | optional | cents | | price_cents text | tool |

Cross-field (run, in order): `give the price as price_eur or as price_cents, not both`; none of name, category, price: `give at least one of name, category, price_eur and price_cents`; then product lookup; then category lookup.
Module rejects: NOT_ON_POS, DUPLICATE_NAME, BAD_PRICE, CHANGES_FULL, UNKNOWN_ITEM, CATEGORY_GONE...; NO_CHANGE -> `Unchanged; the product already reads so.`

#### pos.remove_product (`remove_product`) and pos.restore_product (`restore_product`) — spec `product_args`; run `change_sales`

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | product_id | string or integer | required | product id | - | `product_id is required`; product_id text; `unknown product_id; list_products shows the ids` | tool, state |

Unknown text: `unknown argument; the arguments are product_id`. Module rejects: NOT_ON_POS, CHANGES_FULL; NO_CHANGE -> `Unchanged; ...`; a dropped local product -> `Removed; the POS had refused to add it, so it never reached the POS.`

#### pos.check_changes (`get_product_change`) — spec `change_args`; run `postool_get_product_change` (`postool_changes.c`)

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | product_id | string or integer | optional | product id | - | product_id text; `unknown product_id; list_products shows the ids` | tool, state |
| 2 | offset | integer | optional, 0 | - | 0..256 | `offset must be a whole number from 0 to 256` | tool |

Cross-field (silent): with product_id the offset is parsed but ignored.

#### pos.add_category (`add_category`) — spec `add_category_args`; run `postool_add_category` (`postool_category_write.c`)

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | name | string | required | name | 1..56 | `name is required`; name text | tool |
| 2 | order | number | optional | whole number | 0..9999 | `order must be a whole number from 0 to 9999` | tool |

Module rejects: DUPLICATE_NAME, GROUPS_FULL, BAD_NAME, BAD_ORDER.

#### pos.update_category (`update_category`) — spec `update_category_args`; run `postool_update_category`

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | category | string | required | category reference | - | `category is required`; `category must be a string`; `unknown category; list_categories shows them` (run, after the next rule) | tool, state |
| 2 | name | string | optional | name | 1..56 | name text | tool |
| 3 | order | number | optional | whole number | 0..9999 | order text | tool |

Cross-field: neither name nor order: `give at least one of name and order` (checked BEFORE the category lookup). Module rejects: DUPLICATE_NAME, LOCKED, NAME_CUT, GONE, BAD_NAME, BAD_ORDER, UNKNOWN_GROUP.

#### pos.remove_category (`remove_category`) — spec `category_args`; run `postool_remove_category`

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | category | string | required | category reference | - | `category is required`; `category must be a string`; `unknown category; list_categories shows them` | tool, state |

Then STATE decides the whole answer in the tool: `pos_category` fails: `unknown category; list_categories shows them`; gone: `Refused: category <id> is gone from the POS.`; local with a failed add: a discard command is submitted; local otherwise: `Refused: <label> is still waiting to be added to the POS and cannot be withdrawn now; once it is on the POS, a person can delete it in the POS back office (Стоки, Артикулни групи).\n<line>`; empty: `Refused: the POS does not let this server delete categories; <label> holds no products, so a person can delete it ...`; holding products: `Refused: ... still holds <n> product(s). Move them to another category with update_product, then ...` + product lines.

### reservations (tool module `systems/club/reservations/resvtool`)

Common (`resvtool_args.c`, `resvtool_out.c`, `resvtool_answer.c`):
- Every failure ends with `\n` (`resvtool_fail`); `resvtool_fail_arg` = name + rest + `\n`; `resvtool_refusal` = `Refused: ` + line + `\n`. Texts below omit the `\n`.
- Slices missing: `the reservations are not available` (`resvtool_start`; not reachable in production).
- `resvtool_args_known`: non-object: `arguments must be an object` (not reachable through a family); first unknown key in source order: `unknown argument <key>` with NO list of names; `<key>` cut to 64 bytes (`RESVTOOL_KEY_SHOWN`) at a UTF-8 boundary + `...` when cut; bytes < 0x20 shown as a space; an empty key shown as `-` (`put_key`, `resvtool_put_value`).
- UUID (`resvtool_arg_uuid`): JSON string, `club_id_from_uuid_text`, no trim; missing, wrong type or bad: `<name>: expected a UUID such as <example>`; examples: reservation_id `2b7e1516-28ae-4d2a-9f15-88094f3c4a01`, event_id `6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f`.
- Reservation (`resvtool_arg_reservation`): UUID then STATE `resv_view`: `reservation_id: no reservation with this id`.
- Date (`resvtool_arg_date`): JSON string, `eutime_day_from_text` (1970..2199); failure: `date: expected YYYY-MM-DD`.
- Bool (`resvtool_arg_bool`): `<name>: expected true or false`.
- Offset (`resvtool_arg_offset`): `json_get_i64` >= 0: else `offset: expected an integer of 0 or more`; then (list) a STATE bound `offset: expected an integer from 0 to <total-1 or 0>` (`offset_fits`, `resvtool_list.c`).
- Text (`resvtool_arg_text`, rule `{name, min, max}`): JSON string, NOT trimmed, byte length min..max, no character check in the tool; missing-and-required, wrong type and bad length all give `<name>: 1 to <max> bytes` (min 1) or `<name>: at most <max> bytes` (min 0) (`put_text_rule`). Rules: `table` 1..16 (`RESV_TABLE_BYTES`), `notes` 0..1024 (`RESV_NOTES_MAX`), `reason` 1..128 (`RESV_CANCEL_REASON_MAX`), `guest_name` 1..128 (`RESV_NAME_MAX`), `phone` 0..32 (`RESV_PHONE_MAX`), `email` 0..128 (`RESV_EMAIL_MAX`; no email syntax check).
- party_size (`resvtool_arg_party`): `json_get_i64` (any 64-bit integer); missing-and-required or not an integer: `party_size: an integer from 2 to 6`. The RANGE is checked later by `resvtool_values_allowed`: `Refused: party size must be 2 to 6.` (`resvtool_refuse_party`; numbers from `RESV_PARTY_MIN`, `RESV_PARTY_MAX`).
- arrival (`resvtool_arg_arrival`, `clock_minutes`): JSON string of exactly 5 bytes `DD:DD` with minute tens 0..5; hours 00..99 pass; failure: `arrival: expected HH:MM from 00:00 to 23:59`. Then `resvtool_values_allowed`: minutes > `RESV_ARRIVAL_LOCAL_MAX` (1439, i.e. hour >= 24): `Refused: arrival must be between 00:00 and 23:59.`
- language (`resvtool_arg_language`): absent = `en`; JSON string of exactly two ASCII lower-case letters; failure (type too): `language: two lowercase letters such as en`.
- Module rejects (`RESV_REJECTED`, `resvtool_put_refusal_line`): TABLE_TAKEN (state: another active reservation of the event has this table): `Refused: table <table> is taken at this event.` (`<table>` = the argument, or the reservation's current table when not given); UNKNOWN: `Refused: the reservation is not booked.` / `Refused: no such reservation.`; BAD_PARTY: party text; then `k_refusal_lines`: NOT_ACTIVE `Refused: the reservation is cancelled.`; NOT_CANCELLED `Refused: the reservation is not cancelled.`; NO_EVENT `Refused: the event is not in the calendar.`; EVENT_ENDED `Refused: the event has ended.`; FULL `Refused: the reservation store is full.`; CHANGES_FULL `Refused: too many changes are waiting for the website.`; TEXTS_FULL `Refused: no room left for texts.`; BAD_TABLE (`resv_padded_text_ok`: one valid text part, no NUL) `Refused: the table id is not valid.`; BAD_ARRIVAL `Refused: arrival must be between 00:00 and 23:59.`; other `Refused: the change is not valid (code <n>).` For update/cancel/reinstate the reservation block follows. Text parts refused: `Refused: the <guest name|phone|email|notes|reason> could not be stored (code <n>); the change will not be sent.`; lost: `the <...> could not be stored; the change will not be sent.`; not recorded: `the change could not be recorded`.

#### reservations.list (`list_reservations`) — `resvtool_list_reservations`, `list_target`, `offset_fits` (`resvtool_list.c`)
Order: keys (`event_id`, `date`, `include_cancelled`, `offset`); event_id format (if given); date format (if given); both: `give event_id or date, not both`; neither: `give event_id or date`; include_cancelled; offset type; then (run) offset bound from state.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1a | event_id | string | one of | UUID | - | `event_id: expected a UUID such as 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f` | tool |
| 1b | date | string | one of | date | 1970..2199 | `date: expected YYYY-MM-DD` | tool |
| 2 | include_cancelled | boolean | optional, false | - | - | `include_cancelled: expected true or false` | tool |
| 3 | offset | integer | optional, 0 | - | 0..(matching reservations - 1), 0 when none | `offset: expected an integer of 0 or more`; `offset: expected an integer from 0 to <n>` | tool, STATE |

A UUID that names no event is not refused (lists nothing). Reply: `No events on <date>.` / `<n> reservations on <date> in <m> events.` (date from the argument); closing line names the next offset.

#### reservations.get (`get_reservation`) — `resvtool_get_reservation` (`resvtool_change.c`)

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | reservation_id | string | required | UUID | must exist | `reservation_id: expected a UUID such as 2b7e1516-28ae-4d2a-9f15-88094f3c4a01`; `reservation_id: no reservation with this id` | tool, state |

Unknown key: `unknown argument <key>`.

#### reservations.update (`update_reservation`) — `resvtool_update_reservation`, `update_args`, `something_given` (`resvtool_change.c`)
Order: keys (`reservation_id, table, party_size, arrival, notes`); reservation_id; table; party_size type; arrival format; notes; `give at least one of table, party_size, arrival, notes`; then party range, arrival hour (`resvtool_values_allowed`, followed by the reservation block).

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | reservation_id | string | required | UUID | must exist | as get | tool, state |
| 2 | table | string | optional | text, untrimmed | 1..16 | `table: 1 to 16 bytes` | tool; module (BAD_TABLE, TABLE_TAKEN) |
| 3 | party_size | integer | optional | integer | 2..6 (late) | `party_size: an integer from 2 to 6`; `Refused: party size must be 2 to 6.` | tool |
| 4 | arrival | string | optional | HH:MM | 00:00..23:59 (hour checked late) | `arrival: expected HH:MM from 00:00 to 23:59`; `Refused: arrival must be between 00:00 and 23:59.` | tool |
| 5 | notes | string | optional ("" clears) | text | 0..1024 | `notes: at most 1024 bytes` | tool |

Module rejects (order in `request_problem`: state, values, event, table, room): UNKNOWN, NOT_ACTIVE, BAD_PARTY/BAD_ARRIVAL (not reachable after the tool), BAD_TABLE, NO_EVENT, TABLE_TAKEN, CHANGES_FULL; then texts: TEXTS_FULL, text refusals.

#### reservations.cancel (`cancel_reservation`) — `resvtool_cancel_reservation` (`resvtool_change.c`)

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | reservation_id | string | required | UUID | must exist | as get | tool, state |
| 2 | reason | string | required | text, untrimmed | 1..128 | `reason: 1 to 128 bytes` | tool |

Module rejects: NOT_ACTIVE, UNKNOWN, CHANGES_FULL, TEXTS_FULL, text refusal of `reason`.

#### reservations.reinstate (`reinstate_reservation`) — `resvtool_reinstate_reservation` (`resvtool_change.c`)

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | reservation_id | string | required | UUID | must exist | as get | tool, state |

Uses the same key list as get (`k_get_args`). Module rejects (`request_problem`, `resv/src/resv_react_request.c`, order: state, values, event, table, room): UNKNOWN, NOT_CANCELLED, NO_EVENT, TABLE_TAKEN (another active reservation holds its table now), CHANGES_FULL. EVENT_ENDED applies to book only.

#### reservations.book (`book_reservation`) — `resvtool_book_reservation`, `book_args`, `book_event`, `event_by_id`, `event_by_date` (`resvtool_book.c`)
Order: keys (`event_id, date, table, party_size, arrival, guest_name, phone, email, notes, language`); event_id format; date format; both: `give event_id or date, not both`; neither: `give event_id or date`; event lookup (state); table; party_size type; arrival format; guest_name; phone; email; notes; language; then party range, arrival hour.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1a | event_id | string | one of | UUID | must name a known event (brand != 0) | `event_id: expected a UUID such as 6f1c2d3e-...`; `event_id: no event with this id` | tool, state |
| 1b | date | string | one of | date | exactly one known event that night | `date: expected YYYY-MM-DD`; `date: no event on <date>`; `date: <date> has <n> events; give event_id` | tool, state |
| 2 | table | string | required | text | 1..16 | `table: 1 to 16 bytes` | tool; module |
| 3 | party_size | integer | required | integer | 2..6 (late) | `party_size: an integer from 2 to 6`; `Refused: party size must be 2 to 6.` | tool |
| 4 | arrival | string | required | HH:MM | 00:00..23:59 | as update | tool |
| 5 | guest_name | string | required | text | 1..128 | `guest_name: 1 to 128 bytes` | tool |
| 6 | phone | string | optional | text | 0..32 | `phone: at most 32 bytes` | tool |
| 7 | email | string | optional | text (no syntax check) | 0..128 | `email: at most 128 bytes` | tool |
| 8 | notes | string | optional | text | 0..1024 | `notes: at most 1024 bytes` | tool |
| 9 | language | string | optional, `en` | two ASCII lower-case letters | 2 bytes | `language: two lowercase letters such as en` | tool |

Module rejects: NO_EVENT, EVENT_ENDED (state: event end <= now), TABLE_TAKEN, BAD_TABLE, FULL, CHANGES_FULL, TEXTS_FULL, text refusals. Empty phone/email/notes are not sent (`add_text`).
Reply: `Requested; not yet on the website.\n` + block from state; refusal texts echo `<table>` and `<date>`.

### shifts (tool module `systems/club/staff/shifttool`)

Common (`shifttool_args.c`, `shifttool_values.c`, `shifttool_text.c`, `shifttool_submit.c`):
- Every failure ends with `\n` (`shifttool_fail` -> `shifttool_line`); texts below omit it. Echoed values go through `shifttool_put_shown`: cut to 64 bytes (`SHIFTTOOL_ARG_SHOWN`) at a UTF-8 boundary, no `...`, bytes < 0x20 and 0x7F shown as `?`.
- `shifttool_begin`: slices missing: `the staff data is not available` (not reachable in production); `args` NULL accepted; non-object `arguments must be an object` (not reachable through a family); first unknown key in source order: `unknown argument <key>; the arguments are <n1>, <n2>, ..., <nk>` (all names joined by `, `, no `and`), or `unknown argument <key>; the tool takes no arguments` for an empty list.
- Date (`shifttool_read_date`): optional; JSON string, `eutime_day_from_text` (1970..2199); failure: `<name> must be a date YYYY-MM-DD`.
- Offset (`shifttool_read_offset`): `json_get_u64` (any non-negative integer, capped to `UINT32_MAX` silently); failure: `offset must be an integer, 0 or more`.
- Event by id (`shifttool_read_event_id`): JSON string UUID (no trim): else `event_id must be a UUID such as 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33`; STATE `shifts_event`: `event_id: no such event in the calendar or in the shifts`.
- Event (`shifttool_read_event`), order: both event_id and date: `give event_id or date, not both` (BEFORE any format check); event_id path as above; neither: `give event_id or date`; date format; STATE (`shifttool_event_on_night`): none: `no event on <YYYY-MM-DD>`; several: `<n> events on <YYYY-MM-DD>; give event_id: <uuid> <name>; <uuid> <name>...`.
- Series (`shifttool_read_series`): JSON string UUID; failure (missing too): `series_id must be a UUID`. No existence check in the tool.
- Position (`shifttool_read_position`): absent and optional: none; absent and required, not a string, or empty: `position must be a position name; list_positions shows them`; STATE lookup `shifts_position_by_name` (ASCII case-insensitive, same length, no trim): `unknown position <name>; list_positions shows them` (name echoed).
- Slot (`shifttool_read_slot`): optional; `json_get_u64` 1..255 (`SHIFTTOOL_SLOT_MAX`): else `slot must be an integer from 1 to 255`.
- Person (`shifttool_read_person`): an integer 1..4294967295 (`json_get_u64`; existence NOT checked here) or a JSON string containing `@` looked up with `people_by_email` (STATE; emails compare ASCII case-insensitively; no trim); absent-and-required, other types, strings without `@`: `person must be a person id or an email`; email not found: `person: no person with the email <email>` (echoed).
- Pay (`shifttool_read_pay`): optional; JSON null = "no pay" (`SHIFTS_NO_PAY`, given); `json_get_i64` 0..1000000 (`SHIFTS_PAY_MAX_CENTS`); else `pay_cents must be an integer from 0 to 1000000, or null`.
- Times (`read_time`, `hm_of`): optional; JSON string exactly `HH:MM`, hour 00..23, minute 00..59; failure: `<name> must be a local time HH:MM` (`start_time`, `end_time`). Converted later (`shifttool_offsets`, after an event is known) to an offset from the event start/end; a time is placed on the event's night if >= 12:00, else on the next day; offset beyond +-1440 minutes: `<name> must lie within a day of the event` (STATE: the event's times; skipped for an orphan event).
- Note (`read_note`): optional; JSON string, NOT trimmed, 0..52 bytes (`SHIFTS_NOTE_BYTES`), no byte < 0x20 or 0x7F; "" clears; failure: `note must be text of at most 52 bytes without control characters`. Before submitting (`shifttool_note_room`, `shifttool_shared.c`, STATE): a non-empty note when the store holds 512 notes and the shift has none: `Refused: the note store is full (512 notes); clear notes with an empty note.`
- Extras order (`shifttool_read_extras`): start_time, end_time, pay_cents, note.
- Module rejects (`SHIFTS_REJECTED`, `put_reason`, `shifttool_put_refusal`; prefix `Refused: `): NO_POSITION `position <n> does not exist.`; NO_SHIFT `this event has no <position> <slot>.`; NO_PERSON `person #<n> is unknown or not active.`; TWICE `<who> is already on <position> <slot> of this event.`; TAKEN `<position> <slot> is taken by <who>; unassign it first.` (remove: `<who> is on <position> <slot>; unassign it first.`); plain: FULL_POSITIONS `there are 32 positions already; change one with set_position and its id.`; FULL_SERIES `64 series have default shifts already; clear one with an empty list.`; FULL_EVENTS `the shift store is full (704 events).`; FULL_EVENT `this event has 16 shifts already.`; FULL_NOTES `the note store is full (512 notes); clear notes with an empty note.`; NO_EVENT `the event is not in the calendar.`; NO_SERIES `the series is not in the calendar.`; BAD_TIME `the shift must end after it starts and lie within a day of the event.`; BAD_PAY `pay must be from 0 to 1000000 cents.`; BAD_TEXT `the text is not allowed.`; NAME_TAKEN `a position with that name exists already.`; BAD_DEFAULTS `a default set holds at most 12 shifts in 12 lines.`; other `the command was malformed.`. Not recorded: `the change could not be recorded`. A note refused after the main change: `Note refused: <reason>`; `Note not set: the change could not be recorded.`

#### shifts.list (`list_shifts`) — `shifttool_list_shifts`, `read_forms`, `read_combination` (`shifttool_list.c`)
Names: `event_id, date, from_date, to_date, person, offset`. Order: date format; from_date format; to_date format; person (incl. email lookup); offset; then combinations; then event_id (format and existence).

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | date | string | optional | date | | `date must be a date YYYY-MM-DD` | tool |
| 2 | from_date | string | with to_date | date | | `from_date must be a date YYYY-MM-DD` | tool |
| 3 | to_date | string | with from_date | date | | `to_date must be a date YYYY-MM-DD` | tool |
| 4 | person | integer or string | optional | id or email | | `person must be a person id or an email`; `person: no person with the email <email>` | tool, state |
| 5 | offset | integer | optional, 0 | | >= 0 | `offset must be an integer, 0 or more` | tool |
| 6 | event_id | string | optional | UUID | must exist | `event_id must be a UUID such as 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33`; `event_id: no such event in the calendar or in the shifts` | tool, state |

Cross-field (`read_combination`, in order): `from_date and to_date must be given together`; event_id with date, a range or person, or date with a range: `use event_id, date, or from_date and to_date, each alone or (date or from_date and to_date) with person`; `to_date must not be before from_date`; range of 32+ nights: `a range holds at most 31 nights` (`SHIFTTOOL_RANGE_NIGHTS`). Default (nothing given): 7 nights from tonight.
Reply: head line echoes the date or range (`<n> events on <date>` / `from <a> to <b>`), or person title `... of <who> on/from ...`; the more-line names the next offset.

#### shifts.mine (`my_shifts`) — `shifttool_my_shifts` (`shifttool_person.c`)

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | offset | integer | optional, 0 | | >= 0 | `offset must be an integer, 0 or more` | tool |

Unknown: `unknown argument <key>; the arguments are offset`. Then caller 0: `you are not signed in as a person` (not reachable in production).

#### shifts.assign (`assign_shift`) — `shifttool_assign_shift`, `read_assign`, `default_slot`, `build_assign` (`shifttool_assign.c`)
Names: `event_id, date, position, slot, person, start_time, end_time, pay_cents, note`. Order: event (as above); position (required); slot; person (required); extras; slot default (STATE); time offsets (STATE); note room (STATE); submit.

| # | arg | type | req / default | format | error texts | where |
|---|---|---|---|---|---|---|
| 1 | event_id / date | string | one of | UUID / date | event texts | tool, state |
| 2 | position | string | required | position name | position texts | tool, state |
| 3 | slot | integer | optional | 1..255 | `slot must be an integer from 1 to 255` | tool |
| 4 | person | integer or string | required | id or email | person texts | tool, state; module NO_PERSON |
| 5 | start_time | string | optional | HH:MM | `start_time must be a local time HH:MM`; `start_time must lie within a day of the event` | tool, state |
| 6 | end_time | string | optional | HH:MM | `end_time must be a local time HH:MM`; `end_time must lie within a day of the event` | tool, state |
| 7 | pay_cents | integer or null | optional | 0..1000000 | pay text | tool |
| 8 | note | string | optional | text 0..52 | note text; note store full | tool, state |

Slot default (`default_slot`, STATE): no slot given: the person's own slot of that position, else the first open slot of the position; else if the person holds another shift: `Refused: <who> is already on <position> <slot> of this event.` (`shifttool_refuse_twice`); else `no open <position> shift on this event; give slot, or use add_shift` (`shifttool_no_open`).
Module rejects: NO_SHIFT, NO_PERSON, TWICE, TAKEN, BAD_TIME, BAD_PAY, NO_EVENT, FULL_*.
Reply: `Assigned <who> to <position> <slot>.` / `Unchanged: <who> is already on <position> <slot>.` (+ note line, event block).

#### shifts.unassign (`unassign_shift`) — `shifttool_unassign_shift`, `read_unassign`, `person_key`
Names: `event_id, date, person, position, slot`. Order: event; person (optional); position (optional); slot; then the combination.

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | event_id / date | | one of | | event texts | tool, state |
| 2 | person | integer or string | optional | id or email | person texts | tool, state |
| 3 | position | string | optional | name | position texts | tool, state |
| 4 | slot | integer | optional | 1..255 | slot text | tool |

Cross-field (in order): person given and neither position nor slot given: the person's shift on the event (STATE), else `<who> has no shift on this event`; person given together with position or slot, or no position: `give person, or position and slot`; position without slot: `give slot with position`.
Module rejects: NO_SHIFT, NO_EVENT. Reply: `Unassigned <who> from <position> <slot>.` / `Unchanged: <position> <slot> was already open.`

#### shifts.add (`add_shift`) — `shifttool_add_shift`, `read_add`, `build_add` (`shifttool_add.c`)
Names: `event_id, date, position, person, start_time, end_time, pay_cents, note`. Order: event; position (required); person (optional); extras; offsets (STATE: defaults of the series when the event is planned and started after the defaults' `since_utc`); note room; submit.
Arguments as assign without slot; person optional (0 = open shift). Module rejects: FULL_EVENT, FULL_EVENTS, NO_PERSON, TWICE, BAD_TIME, BAD_PAY, NO_EVENT, NO_POSITION. Reply: `Added <position> <slot>.` (slot from the fact).

#### shifts.remove (`remove_shift`) — `shifttool_remove_shift`, `read_remove` (`shifttool_add.c`)
Names: `event_id, date, position, slot`. Order: event; position (required); slot; no slot: the highest open slot of the position (STATE), else `no open <position> shift on this event; give slot, or use add_shift`.
Module rejects: TAKEN (`<who> is on <position> <slot>; unassign it first.`), NO_SHIFT. Reply: `Removed <position> <slot>.`

#### shifts.list_defaults (`list_default_shifts`) — `shifttool_list_default_shifts`, `shifttool_read_selector` (`shifttool_defaults.c`)
Names: `series_id, event_id, date, offset`. Order: count of series_id/event_id/date > 1: `give only one of series_id, event_id and date` (before formats); series_id format, or event (as above, incl. state); event without series: `the event has no series` (STATE); offset.

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | series_id | string | one of three, optional | UUID | `series_id must be a UUID` | tool |
| 2 | event_id / date | string | one of three | | event texts; `the event has no series` | tool, state |
| 3 | offset | integer | optional | >= 0 | offset text | tool |

Silent: offset is ignored when one series is chosen. Reply: `0 series with default shifts: <series> has none.` / list; more-line names the next offset.

#### shifts.set_defaults (`set_default_shifts`) — `shifttool_set_default_shifts`, `shifttool_read_selector`, `shifttool_read_lines` (`shifttool_lines_arg.c`)
Names: `series_id, event_id, date, shifts`. Order: selector (as list_defaults); none chosen: `give series_id, event_id or date`; shifts.

| # | arg | type | req | format | error texts | where |
|---|---|---|---|---|---|---|
| 1 | series_id / event_id / date | string | exactly one | as list_defaults | as list_defaults; `give series_id, event_id or date` | tool, state |
| 2 | shifts | array | required (missing = not an array) | list of 0..12 records | `shifts must be a list of at most 12 lines`; per record below; `shifts: at most 12 shifts in all` (sum of counts > 12) | tool |

Record fields (`read_line`, per index i in array order; first failing record wins): not an object, or a key other than `position`, `count`, `start_offset_min`, `end_offset_min`, or `position` missing / not a string: `shifts[<i>] must be an object with position, count, start_offset_min and end_offset_min`; `position` (string, STATE lookup as above): `shifts[<i>].position: unknown position <name>`; `count` (integer, default 1, 1..12): `shifts[<i>].count must be an integer from 1 to 12`; `start_offset_min` (integer, default 0, -1440..1440): `shifts[<i>].start_offset_min must be minutes from -1440 to 1440`; `end_offset_min` likewise `shifts[<i>].end_offset_min must be minutes from -1440 to 1440`. An empty list clears.
Module rejects: FULL_SERIES, NO_SERIES (series id not in the calendar), BAD_DEFAULTS, BAD_TIME. Reply: `Set the default shifts of <series>.` / `Cleared ...` / `Unchanged: ...`.

#### shifts.list_positions (`list_positions`) — `shifttool_list_positions` (`shifttool_position.c`)
No arguments: `unknown argument <key>; the tool takes no arguments`.

#### shifts.set_position (`set_position`) — `shifttool_set_position`, `build`, `read_id`, `read_name` (`shifttool_position.c`)
Names: `id, name, pay_cents`. Order: id; name; pay_cents; cross rules.

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | id | integer | optional | 1..32 (`SHIFTS_POSITIONS_CAP`), must exist | `id must be an integer from 1 to 32`; `id: no position with that id` | tool, state |
| 2 | name | string | optional | 1..24 bytes (`SHIFTS_NAME_BYTES`), no control byte, no `|`, no space at either end, not trimmed | `name must be 1 to 24 bytes of text without control characters or a bar, and no space at either end` | tool |
| 3 | pay_cents | integer or null | optional | 0..1000000 | pay text | tool |

Cross-field (in order): neither id nor name: `give name, or id`; id without name and without pay_cents: `give name or pay_cents to change`. Without id the name is looked up (STATE, case-insensitive): an existing position is changed (only when pay_cents given; else nothing is sent and the answer is `Unchanged: position ...`), else a new one is added.
Module rejects: FULL_POSITIONS, NAME_TAKEN, BAD_TEXT, BAD_PAY, NO_POSITION. Reply: `Added position <name> (id <n>).` / `Changed position ...` / `Unchanged: position ...` (name from state).

### cash (tool module `systems/club/money/ledgertool`)

Common (`ledgertool_args.c`, `ledgertool_names.c`, `ledgertool_range.c`, `ledgertool_put.c`):
- Every failure ends with `\n` (`ledgertool_fail` -> `ledgertool_put_line`); texts below omit it. `is_error` true at entry.
- Context missing: `the cash ledger is not available.` (not reachable in production).
- `ledgertool_args_object`: NULL accepted; non-object `arguments: give a JSON object.` (not reachable through a family).
- `ledgertool_args_known`: first unknown key in source order: `unknown argument: <key>.`; `<key>` cut to 64 bytes (`LEDGERTOOL_ARG_NAME_SHOWN`) at a UTF-8 boundary, control bytes NOT replaced, no `...` (`ledgertool_put_arg_name`).
- `ledgertool_required`: absent: `<name>: required.`
- Whole number (`ledgertool_whole_number`): JSON NUMBER whose verbatim text is 1..9 digits only, value <= max (a string fails).
- Euro (`ledgertool_arg_euro`, `cents_from_number`): JSON NUMBER only; text 1..7 digits (`LEDGERTOOL_EURO_DIGITS_MAX`), optional `.` + 1..2 digits; one decimal = tenths; value <= max cents. (Same rule as moneytool's `cents_from_number`; a separate copy, see the format catalogue.)
- Count euro (`ledgertool_arg_count_euro`): euro with max `LEDGER_COUNT_MAX_CENTS` (10000000 = 100000 EUR); failure: `<name>: give euro as a number from 0 to 100000 with at most two decimals.`
- Text (`ledgertool_arg_text`, `text_bytes_ok`): JSON string, NOT trimmed, byte length min..max, no byte < 0x20 or 0x7F; each caller has its own failure text.
- Word choices (`ledgertool_names.c`): first the text rule 1..32 bytes (`NAME_BYTES_MAX`), then an exact, case-sensitive match. `direction`: `in`, `out` -> `direction: give in or out.`; `kind` (`ledger_kind_from_name`, `money/ledger/src/ledger_names.c`): `income, expense, refund, transfer, correction, opening` -> `kind: give one of income, expense, refund, transfer, correction, opening.`; `category` (`ledger_category_from_name`): `operations, supplies, materials, delivery_handling, supplier_delivery, transport_waste, staff_advance, owner_transfer, pass_through, count_reconciliation` -> `category: give one of operations, supplies, materials, delivery_handling, supplier_delivery, transport_waste, staff_advance, owner_transfer, pass_through, count_reconciliation.`; `till`: `door`, `bar` -> `till: give door or bar.` The same text covers wrong type, length and unknown word.
- Bool (`ledgertool_arg_bool`): `<name>: give true or false.`
- Offset (`ledgertool_arg_offset`): whole number 0..max: `offset: give a whole number from 0 to <max>.`
- Entry id (`ledgertool_arg_entry_id`): whole number 1..`LEDGER_ENTRIES_CAP` (6144): `<name>: give a whole number from 1 to 6144.`; STATE `ledger_entry`: `<name>: no entry <n> in the cash ledger.`
- Listing night (`ledgertool_arg_listing_night`, `night_from`): JSON string date, 2000-01-01..2099-12-31 (`LEDGER_NIGHT_MIN`, `LEDGER_NIGHT_MAX`): `<name>: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.`
- Write night (`ledgertool_arg_write_night` for format, `ledgertool_write_night_ok` for the bound): the same date rule, and then (CLOCK: `ledgertool_current_night` = the night of the call time) not after the current night; both failures: `date: give a night as YYYY-MM-DD between 2000-01-01 and the current night, <current night>.`
- Range (`ledgertool_range`, optional from/to with defaults; `ledgertool_range_required`): from_date, then to_date; `to_date: must not be before from_date.`; more than 366 nights (`LEDGERTOOL_RANGE_MAX_NIGHTS`): `from_date, to_date: the range holds <n> nights; at most 366.` Defaults (`ledgertool_range`): to = current night (CLOCK) clamped to 2000..2099; from = to - span, clamped.
- Module texts shared by add and book_till (`ledgertool_put_entry_refusal`, `ledgertool_add.c`): BEFORE_COUNT `Refused: an entry for night <date> would come before count <n> of <date> and change its difference; give before_count true if that is intended. Nothing changed.`; NOT_VOIDED `Refused: entry <n> is not voided; void it first with void_cash_entry. Nothing changed.`; ALREADY_REPLACED `Refused: entry <n> was already replaced by entry <m>. Nothing changed.`; NOT_EMPTY `Refused: an opening balance can only be the first line of an empty cash ledger. Nothing changed.`; FULL `Refused: the cash ledger is full (6144 entries); nothing changed.`; TEXTS_FULL `Refused: the cash ledger's text space is full; give a shorter note or counterparty. Nothing changed.`; other `Refused: the entry is not valid (reason <n>); nothing changed.`; not recorded `Not added: the change could not be recorded.`

#### cash.list (`list_cash_ledger`) — `ledgertool_list_cash_ledger` (`ledgertool_list.c`)
Names: `from_date, to_date, kind, category, direction, offset`. Order: range (from, to, order, length; default span 6 nights back from to); kind; category; direction; offset.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | from_date | string | optional, to - 6 | listing night | 2000..2099 | listing night text | tool |
| 2 | to_date | string | optional, current night | listing night | | listing night text | tool, clock |
| 3 | kind | string | optional | kind word | | kind text | tool |
| 4 | category | string | optional | category word | | category text | tool |
| 5 | direction | string | optional | in/out | | direction text | tool |
| 6 | offset | integer | optional, 0 | whole number | 0..6656 (`LEDGER_LINES_CAP`) | `offset: give a whole number from 0 to 6656.` | tool |

Cross-field: range order and length texts. Reply: range dates and the next offset.

#### cash.balance (`get_cash_balance`) — `ledgertool_get_cash_balance` (`ledgertool_balance.c`)

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | date | string | optional (now) | listing night | 2000..2099 | `date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` | tool |

Reply: balance after the given night or now.

#### cash.summary (`get_cash_summary`) — `ledgertool_get_cash_summary`, `summary_args` (`ledgertool_summary.c`)
Names: `from_date, to_date, offset`. Order: range REQUIRED (`ledgertool_range_required`: `from_date: required.`, `to_date: required.`, format texts, order, length); offset 0..366: `offset: give a whole number from 0 to 366.`

#### cash.counts (`list_cash_counts`) — `ledgertool_list_cash_counts` (`ledgertool_counts.c`)
Names: `from_date, to_date, offset`. Order: range optional (default span 365 nights back from to); offset 0..512 (`LEDGER_COUNTS_CAP`): `offset: give a whole number from 0 to 512.`

#### cash.add (`add_cash_entry`) — `ledgertool_add_cash_entry`, `ledgertool_entry_args` (`ledgertool_entry_args.c`)
Names: `direction, amount, counterparty, note, date, kind, category, till, replaces_entry_id, before_count`. Order: object; keys; replaces_entry_id FIRST (when given, the replaced entry's values become the defaults and direction, amount, counterparty and note stop being required); direction; amount; counterparty; note; date (format only); kind; category; till; before_count; `combination_fits`.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | replaces_entry_id | integer | optional | entry id | 1..6144, must exist | `replaces_entry_id: give a whole number from 1 to 6144.`; `replaces_entry_id: no entry <n> in the cash ledger.` | tool, state |
| 2 | direction | string | required unless replacing | in/out | | `direction: required.`; `direction: give in or out.` | tool |
| 3 | amount | number | required unless replacing | euro | 0.01..20000.00 (`LEDGER_ENTRY_MAX_CENTS`) | `amount: required.`; `amount: give euro as a number from 0.01 to 20000 with at most two decimals, for example 45.50.` | tool |
| 4 | counterparty | string | required unless replacing | text, untrimmed | 1..32 (`LEDGER_COUNTERPARTY_MAX`) | `counterparty: required.`; `counterparty: give 1 to 32 bytes of text without line breaks (about 16 Cyrillic or 32 Latin letters).` | tool |
| 5 | note | string | required unless replacing | text | 1..768 (`LEDGER_NOTE_MAX`) | `note: required.`; `note: give 1 to 768 bytes of text without line breaks.` | tool |
| 6 | date | string | optional, current night (or the replaced entry's) | write night | 2000-01-01..current night | `date: give a night as YYYY-MM-DD between 2000-01-01 and the current night, <date>.` (format here; the bound only at the end) | tool, clock |
| 7 | kind | string | optional: `expense` for out, `income` for in | kind word | | kind text | tool |
| 8 | category | string | optional: kind's default | category word | | category text | tool |
| 9 | till | string | optional | door/bar | | till text | tool |
| 10 | before_count | boolean | optional, false | | | `before_count: give true or false.` | tool; module (BEFORE_COUNT) |

Cross-field (`combination_fits`, in order, after all fields): kind slot out of range: `kind: not a known kind.` (not reachable by name); direction against kind (`direction_fits`): `direction: an entry of kind <kind> is always <in|out>.`; kind transfer without category: `category: required for kind transfer: owner_transfer, staff_advance or pass_through.`; category against kind (`category_fits`, `ledger_combination_ok`): `category: an entry of kind <kind> takes <c1>, <c2> or <c3>.`; till with a kind other than income: `till: only an income entry comes from a till.`; date after the current night: the write-night text (CLOCK).
Kind rules (`kind_rules`): income: in, operations; expense: out, operations/supplies/materials/delivery_handling/supplier_delivery/transport_waste; refund: out, operations; transfer: either, owner_transfer/staff_advance/pass_through; correction: either, count_reconciliation; opening: in, operations.
Module rejects: BEFORE_COUNT (state: a later count), NOT_VOIDED / ALREADY_REPLACED (state of replaces_entry_id), NOT_EMPTY (opening on a non-empty ledger), FULL, TEXTS_FULL. Reply: `Added entry <n>.` / `Added entry <n>; it replaces voided entry <m>.` + entry line.

#### cash.void (`void_cash_entry`) — `ledgertool_void_cash_entry`, `void_args` (`ledgertool_void.c`)
Names: `entry_id, reason, before_count`. Order: entry_id; reason; before_count.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | entry_id | integer | required | entry id | 1..6144, exists | `entry_id: required.`; `entry_id: give a whole number from 1 to 6144.`; `entry_id: no entry <n> in the cash ledger.` | tool, state |
| 2 | reason | string | required | text, untrimmed | 1..52 (`LEDGER_REASON_MAX`) | `reason: required.`; `reason: give 1 to 52 bytes of text without line breaks (about 26 Cyrillic or 52 Latin letters).` | tool |
| 3 | before_count | boolean | optional, false | | | `before_count: give true or false.` | tool |

Module rejects: ALREADY_VOIDED `Refused: entry <n> is already voided (by <person> <time>: <reason>); nothing changed.`; BEFORE_COUNT `Refused: entry <n> lies before count <c> of <date>; voiding it changes that count's difference. Give before_count true if that is intended. Nothing changed.`; FULL `Refused: the list of voided entries is full (512); nothing changed.`; TEXTS_FULL `Refused: the cash ledger's text space is full; give a shorter reason. Nothing changed.`; other `Refused: the void is not valid (reason <n>); nothing changed.`; `Not voided: the change could not be recorded.` Reply: `Voided entry <n>.` and a hint naming `<n>` or the night.

#### cash.count (`record_cash_count`) — `ledgertool_record_cash_count`, `count_args`, `settle_counted` (`ledgertool_count.c`)
Names: `date, pieces, coins, total, book_difference, note`. Order: date format; date bound (CLOCK; default current night); pieces; coins; total; book_difference; note; cross rules.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | date | string | optional, current night | write night | 2000-01-01..current | write-night text | tool, clock |
| 2 | pieces | object | optional | map denomination -> pieces: keys `500, 200, 100, 50, 20, 10, 5, 2, 1` (1..3 digits, no leading 0, must equal a denomination), values whole numbers 0..9999 (`LEDGER_PIECES_MAX`) | | `pieces: give an object from denomination (500, 200, 100, 50, 20, 10, 5, 2, 1) to a whole number of pieces from 0 to 9999.` (any failure, first bad member) | tool |
| 3 | coins | number | optional | count euro | 0..100000 | `coins: give euro as a number from 0 to 100000 with at most two decimals.` | tool |
| 4 | total | number | optional | count euro | 0..100000 | `total: give euro as ...` | tool |
| 5 | book_difference | boolean | optional, TRUE | | | `book_difference: give true or false.` | tool |
| 6 | note | string | optional | text | 0..768 | `note: give at most 768 bytes of text without line breaks.` | tool |

Cross-field (`settle_counted`, in order): none of pieces, coins, total: `give pieces, coins or total.`; pieces+coins sum > 100000.00: `pieces, coins: together above 100000.00.`; total given and not equal to the sum: `total: <total> does not match the pieces and coins, which make <sum>.`
Module rejects: COUNT_NOT_LAST `Refused: the cash ledger already has lines for a later night (up to <date>); a count can only go at the end. Nothing changed.`; FULL (counts or entries) texts; BAD_AMOUNT with settle and a difference above 20000: `Refused: the difference (<x>) is larger than one entry may be (<20000.00>); record the count with book_difference false. Nothing changed.`; TEXTS_FULL `... record the count without a note. Nothing changed.`; other `Refused: the count is not valid (reason <n>); nothing changed.`

#### cash.book_till (`book_till_cash`) — `ledgertool_book_till_cash`, `till_args` (`ledgertool_till.c`)
Names: `date, before_count`. Order: date required (format), date bound (CLOCK), before_count.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | date | string | required | write night | 2000-01-01..current | `date: required.`; write-night text | tool, clock |
| 2 | before_count | boolean | optional | | | `before_count: give true or false.` | tool |

STATE answers decided in the tool before any command: no POS receipts `Nothing booked: night <date> has no POS receipts.`; imported totals only `Refused: night <date> has only imported night totals (bar and door), no cash ...`; no cash `Nothing booked: the POS receipts of night <date> have no cash to book (cash ..., card ...`; already booked `Refused: the till cash of night <date> is already booked as entry <n> (in <x>); void that entry first to book it again. Nothing changed.`; too much `Refused: the POS cash of night <date> (<x>) is more than one entry may hold (<20000.00>); add it with add_cash_entry in parts. Nothing changed.` Then module rejects as add. Reply: `Booked entry <n>: in <x> from the POS cash of night <date> (<weekday>).`

### bank (tool module `systems/club/bank/banktool`)

Common (`banktool.c` `banktool_serve`, `banktool_args.c`, `banktool_text.c`):
- Every failure ends with `\n` (`banktool_fail` -> `banktool_put_line`); texts below omit it. `is_error` = the body's return negated.
- Slices missing: `the bank tools are not available.` (not reachable in production).
- `banktool_args_object`: NULL accepted; non-object: `arguments: give a JSON object.` (not reachable through a family).
- `banktool_args_known`: first unknown key in source order: `unknown argument: <key>.`; `<key>` cut to 64 bytes (`BANKTOOL_ARG_NAME_SHOWN`) at a UTF-8 boundary, bytes < 0x20 and 0x7F shown as `?` (`banktool_put_arg_name`).
- `banktool_required`: absent `<name>: required.`
- Whole number (`banktool_whole_number`): JSON NUMBER text 1..9 digits, value <= max. (Third copy; same accepted set as alerttool's and ledgertool's.)
- Euro (`banktool_cents_from_number`): JSON NUMBER text 1..9 euro digits (`EURO_DIGITS_MAX` 9, unlike 7 elsewhere), optional `.` + 1..2 digits, value <= max cents.
- Date (`banktool_arg_date`, `day_from`): JSON string, `eutime_day_from_text`, 2000-01-01..2099-12-31 (`BANKTOOL_FIRST_DAY`, `BANKTOOL_LAST_DAY`): `<name>: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.`
- Windows (CLOCK, `run->today` = local day of the call): due (`banktool_due_window`): today..today+366 (`BANKTOOL_DUE_DAYS_MAX`): `due_date: give a date from today to <today+366>.`; paid (`banktool_paid_window`): today-366..today (`BANKTOOL_PAID_DAYS_BACK`): `paid_date: give a date from <today-366> to today.`
- Offset (`banktool_arg_offset`): whole number 0..max: `offset: give a whole number from 0 to <max>.`
- Flag (`banktool_arg_flag`): `<name>: give true or false.`
- Request id (`banktool_arg_request`): absent and required: `request_id: required.`; whole number 1..2048 (`PAYREQ_CAP`): `request_id: give a whole number from 1 to 2048.`; STATE `payreq_get`: `request_id: no request <n>.`
- Printable text (`banktool_printable`): valid UTF-8 (`json_utf8_seq_len`), no byte < 0x20 or 0x7F.

#### bank.card_income (`get_card_income`) — `banktool_card_income`, `card_args`, `range_args`, `default_range` (`banktool_card.c`)
Names: `date, from_date, to_date, offset`. Order: date format; from_date format; to_date format; date with from/to; defaults; order; length; offset.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | date | string | optional (one night in detail) | date | 2000..2099 | `date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` | tool |
| 2 | from_date | string | optional | date | | `from_date: give a date as ...` | tool |
| 3 | to_date | string | optional | date | | `to_date: give a date as ...` | tool |
| 4 | offset | integer | optional, 0 | whole number | 0..1024 (`BANKTOOL_PAYMENTS_OFFSET_MAX`) | `offset: give a whole number from 0 to 1024.` | tool |

Cross-field: date with from_date or to_date: `date: give either date or from_date and to_date.`; defaults (CLOCK, `default_range`): only from: to = from+6, cut to tonight when the span crosses tonight; only to: from = to-6; neither: tonight-6..tonight; from clamped to 2000-01-01; `to_date: must not be before from_date.`; 63+ nights: `to_date: give at most 62 nights from from_date.` (`BANKTOOL_RANGE_MAX_NIGHTS`).

#### bank.wallet (`get_wallet`) — `banktool_wallet`, `wallet_args` (`banktool_wallet.c`)
Names: `include_archived, from_date, to_date`. Order: include_archived; from_date; to_date; order.

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | include_archived | boolean | optional, false | | `include_archived: give true or false.` | tool |
| 2 | from_date | string | optional, 2000-01-01 | date | date text | tool |
| 3 | to_date | string | optional, today (CLOCK) | date | date text | tool |

Cross-field: `to_date: must not be before from_date.` (with the defaults: a from_date after today and no to_date fails).

#### bank.request_payment (`request_payment`) — `banktool_request_payment`, `banktool_request_args` (`banktool_request_args.c`), `request_allowed` (`banktool_request.c`)
Names: `beneficiary_id, iban, amount, reason, due_date, invoice_ids`. Order: exactly one of beneficiary_id / iban (before either's format); that one; amount; reason; due_date (format, then window); invoice_ids (shape, then existence); then `request_allowed` (STATE): payee not gone; each invoice payable; each invoice's IBAN equal; list not full.

| # | arg | type | req / default | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1a | beneficiary_id | string | one of | account id (`wallet_id_from_text`, `bank/wallet/src/wallet_id.c`): 36-char UUID, 32 hex digits, or 1..19 decimal digits without leading 0; then STATE `wallet_payee` | must be a saved beneficiary | `beneficiary_id: give a beneficiary_id from get_wallet.` (any failure, wrong type too) | tool, state |
| 1b | iban | string | one of | IBAN: spaces (0x20 only) removed, a-z upper-cased (`iban_copied`), at most 34 kept, then `wallet_iban_ok`: 15..34 chars, 2 letters, 2 digits, then letters/digits, mod-97 = 1 | | `iban: give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.` | tool |
| 2 | amount | number | required | euro, >= 0.01 | 0.01..100000.00 (`PAYREQ_MAX_CENTS` 10000000) | `amount: required.`; `amount: give euro from 0.01 to 100000 with at most two decimals.` | tool |
| 3 | reason | string | required | printable UTF-8, untrimmed | 1..140 bytes (`PAYREQ_REASON_MAX`) | `reason: required.`; `reason: give 1 to 140 bytes of text without line breaks (about 70 Cyrillic or 140 Latin letters).` | tool |
| 4 | due_date | string | required | date, then window | today..today+366 | `due_date: required.`; `due_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.`; `due_date: give a date from today to <date>.` | tool, clock |
| 5 | invoice_ids | array | optional | 1..16 (`BANKTOOL_INVOICES_MAX`) distinct whole numbers 1..999999999 | | `invoice_ids: give 1 to 16 different invoice ids.` (not an array, empty, too long, bad element, duplicate); `invoice_ids: no invoice <n>.` (STATE, first missing in array order) | tool, state |

Cross-field: neither or both of beneficiary_id / iban: `give either beneficiary_id or iban.`; each invoice's IBAN must equal the request's IBAN (below).
STATE checks before submitting (`request_allowed`, in order): beneficiary gone: `Refused: beneficiary <account> is no longer saved in the Viva app; nothing changed.`; for each invoice: already paid `Refused: invoice <n> is already paid; nothing changed.`; in a request `Refused: invoice <n> is already in payment request <r>; nothing changed.`; not payable `Refused: invoice <n> is not a read invoice that can be paid (not read yet, not an invoice, or a credit note); nothing changed.`; then for each invoice: no IBAN `Refused: invoice <n> has no valid IBAN; correct it with correct_invoice first. Nothing changed.`; other IBAN `Refused: invoice <n> names IBAN <x>, not <iban>; nothing changed.`; then full `Refused: the list of payment requests is full (2048); nothing changed.`
Module rejects (`request_refused`): FULL as above; other `Refused: the request is not valid (reason <n>); nothing changed.`; `Not requested: the change could not be recorded.`
Reply: `Requested payment <r>; not paid yet. Pay it in the Viva app:` + pay block with the IBAN (normalised), amount and reason; `Due <due_date>.`; `Invoices: <ids> (together <sum>).` and a warning when the sum differs from `amount`; per-invoice link warnings.

#### bank.list_requests (`list_payment_requests`) — `banktool_list_requests`, `list_args` (`banktool_list.c`)
Names: `status, request_id, offset`. Order: status; request_id; offset.

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | status | string | optional, `open` | choice `open`, `paid`, `cancelled`, `all`; exact bytes | `status: give open, paid, cancelled or all.` | tool |
| 2 | request_id | integer | optional (one request in detail) | request id | request id texts | tool, state |
| 3 | offset | integer | optional, 0 | whole number 0..2048 | `offset: give a whole number from 0 to 2048.` | tool |

Silent: with request_id, status and offset are parsed (and can fail) but are then ignored (`banktool_list_requests` calls `write_one`).

#### bank.mark_paid (`mark_payment_paid`) — `banktool_mark_paid`, `mark_args`, `paid_day_arg`, `submit_close` (`banktool_close.c`)
Names: `request_id, paid_date`. Order: request_id (required, existence); paid_date (format, default today, window); STATE status check.

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | request_id | integer | required | request id | `request_id: required.`; `request_id: give a whole number from 1 to 2048.`; `request_id: no request <n>.` | tool, state |
| 2 | paid_date | string | optional, today | date, window today-366..today | date text; `paid_date: give a date from <date> to today.` | tool, clock |

STATE before submitting: request not open: `Refused: request <n> is already paid on <date>; nothing changed.` / `Refused: request <n> is already cancelled; nothing changed.` Module rejects: other `Refused: the change is not valid (reason <n>); nothing changed.`; not recorded `Not marked: the change could not be recorded.` (`mark_kind`). Reply: `Marked request <n> paid on <paid_date>.`

#### bank.cancel_request (`cancel_payment_request`) — `banktool_cancel_request`, `cancel_args` (`banktool_close.c`)
Names: `request_id`. 

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | request_id | integer | required | request id | as mark_paid | tool, state |

STATE: request not open: as mark_paid. Not recorded: `Not cancelled: the change could not be recorded.`

### invoices (tool module `systems/club/invoices/invtool`)

Common (`invtool_args.c`, `invtool_values.c`, `invtool_codes.c`, `invtool_submit.c`):
- Every failure ends with `\n` (`invtool_fail` -> `invtool_put_line`); texts below omit it.
- Context missing: `invtool_not_available` (not reachable in production); checked AFTER the arguments in every action.
- `invtool_args_object`: NULL accepted; non-object `arguments: give a JSON object.` (not reachable through a family).
- `invtool_args_known`: first unknown key in source order: `unknown argument: <key>.`; `<key>` cut to 64 bytes at a UTF-8 boundary, bytes < 0x20 and 0x7F as `?` (`put_arg_name`).
- `invtool_required`: `<name>: required.`
- Whole number (`invtool_whole`): JSON NUMBER text, 1..19 digits, value <= max (fourth copy, wider digit limit than alerttool/ledgertool/banktool's 9).
- Invoice (`invtool_arg_invoice`): whole number 1..8192 (`INVOICES_CAP`): `invoice_id: give a whole number from 1 to 8192.`; STATE `invoices_exists`: `invoice_id: no invoice <n>.`
- Text (`invtool_arg_text`): JSON string, untrimmed, 1..max bytes, `invtool_text_ok` (valid UTF-8, no byte < 0x20, no 0x7F): `<name>: give 1 to <max> bytes of text without line breaks.` (type, empty, long, control: one text).
- Offset (`invtool_arg_offset`): whole number 0..8192: `offset: give a whole number from 0 to 8192.`
- Date (`invtool_day_of`, `invtool_bad_date`): JSON string, `eutime_day_from_text`, 2000-01-01..2099-12-31 (`INVTOOL_FIRST_DAY` 10957, `INVTOOL_LAST_DAY` 47481); "" allowed only for correct (clears): `<name>: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.`
- MD5 (`invtool_md5_of`, `invtool_file.c`): JSON string of exactly 32 hex digits, either case.
- Module refusal fallback (`invtool_put_refusal`): not refused: `Not recorded: the change could not be recorded.`; TEXTS_FULL `Refused: the invoice text space is full; nothing changed.`; other `Refused: <what> is not valid (reason <n>); nothing changed.` (`<what>` = `the file`, `the reading`, `the correction`, `the link`, `the mark`).

Reading-field values (`invtool_values.c` `invtool_values_of`, field order 1..16; used by submit_reading (purpose reading) and correct (purpose correction)):

| # | field | type | format | error text (after `<field>: `) |
|---|---|---|---|---|
| 1 | supplier_name | string | text 1..120 (correction: "" clears) | `give 1 to 120 bytes of text without line breaks.` |
| 2 | supplier_eik | string | code: spaces removed, a-z upper, then 9 or 13 digits | `give 9 or 13 digits.` |
| 3 | supplier_vat_number | string | code, 4..14, two letters then letters/digits | `give 4 to 14 letters and digits starting with two letters, for example BG204123454.` |
| 4 | iban | string | code, 15..34, 2 letters + 2 digits + letters/digits; NO mod-97 here (invalid checksum flagged later as a problem) | `give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.` |
| 5 | bic | string | code, 8 or 11, starts with 4 letters | `give 8 or 11 letters and digits starting with four letters.` |
| 6 | invoice_number | string | text 1..32 (correction: "" clears) | `give 1 to 32 bytes of text without line breaks.` |
| 7-9 | issue_date, tax_event_date, due_date | string | date (correction: "" clears) | date text |
| 10-12 | net, vat, gross | number | `invtool_cents_of`: optional `-`, 1..12 unit digits, optional `.` + 1..2 digits; abs <= 1000000.00 | `give an amount from -1000000 to 1000000 with at most two decimals, for example 437.38.` |
| 13 | currency | string | exact one of EUR BGN USD GBP CHF RON PLN CZK HUF SEK DKK NOK TRY | `give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.` |
| 14 | payment_method | string | exact `bank_transfer`, `card`, `cash`, `other` | `give bank_transfer, card, cash or other.` |
| 15 | document_kind | string | exact `invoice`, `credit_note`, `debit_note`, `proforma` | `give invoice, credit_note, debit_note or proforma.` |
| 16 | paid_on_document | boolean | | `give true or false.` |

Codes (2..5): empty string clears for correction; wrong type gives the field's text.

#### invoices.submit_file (`submit_invoice_file`) — `invtool_submit_invoice_file`, `file_args` (`invtool_file.c`)
Names: `drive_file_id, path, md5, size_bytes, mime_type, modified_utc_s`. Order: keys; then the rows in order, each required check then format.

| # | arg | type | req | format | limits | error texts | where |
|---|---|---|---|---|---|---|---|
| 1 | drive_file_id | string | required | letters, digits, `-`, `_` | 1..64 | `drive_file_id: required.`; `drive_file_id: give the Drive file id: 1 to 64 letters, digits, - or _.` | tool |
| 2 | path | string | required | text | 1..255 | `path: required.`; `path: give 1 to 255 bytes of text without line breaks.` | tool |
| 3 | md5 | string | required | MD5 | 32 hex | `md5: required.`; `md5: give the file's MD5 checksum as 32 hexadecimal digits.` | tool |
| 4 | size_bytes | integer | required | whole number | 1..4294967295 | `size_bytes: required.`; `size_bytes: give a whole number from 1 to 4294967295.` | tool |
| 5 | mime_type | string | required | any string, no character check, "" accepted | 0..255 (`MIME_TYPE_MAX`) | `mime_type: required.`; `mime_type: give the MIME type as text, at most 255 bytes.` | tool |
| 6 | modified_utc_s | integer | optional | whole number | 0..4102444799 | `modified_utc_s: give Unix seconds from 0 to 4102444799.` | tool |

STATE after args: same checksum known -> answer `Already known: invoice <n> has the same content; nothing added.` (not an error). Module rejects: FULL `Refused: the invoice list is full (8192 files); nothing changed.`; others via fallback (`the file`).

#### invoices.list_files (`list_invoice_files_to_read`) — `invtool_list_invoice_files_to_read`, `waiting_args` (`invtool_waiting.c`)
Names: `include_unreadable, offset`.

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | include_unreadable | boolean | optional, false | | `include_unreadable: give true or false.` | tool |
| 2 | offset | integer | optional, 0 | 0..8192 | offset text | tool |

#### invoices.submit_reading (`submit_invoice_reading`) — `invtool_submit_invoice_reading`, `reading_args` (`invtool_reading.c`)
Names (22): invoice_id, outcome, reason, the 16 reading fields, confidence, needs_review, extractors. Order: keys; invoice_id (required, format, existence); outcome (required, choice); reason (format; required unless read); the 16 fields in field order (each: given with outcome != read -> `<field>: give reading fields only with outcome read.`, else format); confidence; needs_review; extractors.

| # | arg | type | req / default | format | error texts | where |
|---|---|---|---|---|---|---|
| 1 | invoice_id | integer | required | invoice | `invoice_id: required.`; invoice texts | tool, state |
| 2 | outcome | string | required | exact `read`, `unreadable`, `not_an_invoice`, `skipped` | `outcome: required.`; `outcome: give read, unreadable, not_an_invoice or skipped.` | tool |
| 3 | reason | string | required unless outcome read | text 1..160 | `reason: give 1 to 160 bytes of text without line breaks.`; `reason: required unless outcome is read.` | tool |
| 4-19 | reading fields | see table | optional, only with read | | `<field>: give reading fields only with outcome read.`; field texts | tool |
| 20 | confidence | object | optional, only with read | keys = reading field names, values whole numbers 0..100 | `confidence: give an object from reading field names to whole numbers from 0 to 100.`; `confidence: <key> is not a reading field.` | tool |
| 21 | needs_review | array | optional, only with read | strings naming reading fields | `needs_review: give an array of reading field names.`; `needs_review: <word> is not a reading field.` | tool |
| 22 | extractors | string | optional | exact `local`, `local_and_claude` | `extractors: give local or local_and_claude.` | tool |

Module rejects: PERSON_DECIDED `Refused: a person already corrected or marked invoice <n>; a reading is no longer taken. Nothing changed.`; ALREADY_READ `Refused: invoice <n> was already read (<state>); a different reading cannot replace it. A person can correct it with correct_invoice. Nothing changed.`; same reading again: `Already recorded; nothing changed.` (answer); fallback `the reading`.

#### invoices.list (`list_invoices`) — `invtool_list_invoices`, `list_args` (`invtool_list.c`)
Names: `status, from_date, to_date, supplier, offset`. Order: keys; status; from_date; to_date; order check; supplier; offset.

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | status | string | optional, `unpaid` | exact `unpaid`, `paid`, `all`, `problems` | `status: give unpaid, paid, all or problems.` | tool |
| 2 | from_date | string | optional | date | date text | tool |
| 3 | to_date | string | optional | date | date text | tool |
| 4 | supplier | string | optional | text 1..120, untrimmed | `supplier: give 1 to 120 bytes: the EIK, or part of the name.` | tool |
| 5 | offset | integer | optional | 0..8192 | offset text | tool |

Cross-field: both dates and to < from: `to_date: must not be before from_date.` (checked before supplier). Reply echoes filters: `No <noun> from <from> to <to> of supplier "<supplier>"`.

#### invoices.get (`get_invoice`) — `invtool_get_invoice`, `get_args` (`invtool_get.c`)
Names: `invoice_id, md5`. Order: keys; invoice_id (format, existence); md5 format; exactly one: `give either invoice_id or md5.` (formats BEFORE the one-of check).

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1a | invoice_id | integer | one of | invoice | invoice texts | tool, state |
| 1b | md5 | string | one of | MD5 | `md5: give the file's MD5 checksum as 32 hexadecimal digits.` | tool |

STATE: md5 unknown is an ANSWER, not an error: `No invoice has md5 <hex>.` (echo, lower-case hex from `invtool_put_hex`).

#### invoices.correct (`correct_invoice`) — `invtool_correct_invoice` (`invtool_correct.c`)
Names: invoice_id + the 16 reading fields. Order: keys; invoice_id required/format/existence; fields in field order (correction rules: "" clears text, codes and dates); none given: `give at least one field to correct.` Module reject REQUEST_ACTIVE (state: invoice in a standing payment request, and a protected field changes): `Refused: invoice <n> is in payment request <r> (<status>); its supplier EIK, IBAN, gross, currency and kind cannot change while it stands. Nothing changed.`; fallback `the correction`.

#### invoices.link_payment (`link_invoice_payment`) — `invtool_link_invoice_payment`, `link_args`, `entry_arg` (`invtool_link.c`)
Names: `invoice_id, cash_entry_id, paid_elsewhere`. Order: keys; invoice_id required/format/existence; cash_entry_id format/existence; paid_elsewhere format; exactly one of cash_entry_id / paid_elsewhere.

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | invoice_id | integer | required | invoice | invoice texts | tool, state |
| 2a | cash_entry_id | integer | one of | whole number 1..6144 (`LEDGER_ENTRIES_CAP`) | `cash_entry_id: give a whole number from 1 to 6144.`; STATE `cash_entry_id: no entry <n> in the cash ledger.` | tool, state |
| 2b | paid_elsewhere | string | one of | text 1..160 (`INVOICES_NOTE_MAX`) | `paid_elsewhere: give 1 to 160 bytes of text without line breaks.` | tool |

Cross: `give either cash_entry_id or paid_elsewhere.` Module rejects: NOT_PAYABLE `Refused: invoice <n> is not a read invoice that can be paid (<state words or "a credit note">); nothing changed.`; UNUSABLE `Refused: cash entry <e> is voided or is not cash taken out; nothing changed.`; ALREADY_LINKED `Refused: invoice <n> is already <pay>; unlink it first with unlink_invoice_payment. Nothing changed.`; fallback `the link`. Reply: `Linked invoice <n> to cash entry <e>` / `Marked invoice <n> ...` + amount warning.

#### invoices.unlink_payment (`unlink_invoice_payment`) — `invtool_unlink_invoice_payment`, `unlink_args` (`invtool_unlink.c`)

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | invoice_id | integer | required | invoice | `invoice_id: required.`; invoice texts | tool, state |

Module rejects: NOT_LINKED `Refused: invoice <n> has no payment link; nothing changed.`; REQUEST_ACTIVE `Refused: invoice <n> is in payment request <r>, which is <status>; cancel the request in the bank tools first. Nothing changed.`; fallback `the link`. Reply: `Unlinked invoice <n>; it was <pay>.`

#### invoices.mark_not_invoice (`mark_not_an_invoice`) — `invtool_mark_not_an_invoice`, `mark_args` (`invtool_mark.c`)
Order: keys; invoice_id required/format/existence; reason required; reason format.

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | invoice_id | integer | required | invoice | invoice texts | tool, state |
| 2 | reason | string | required | text 1..160 | `reason: required.`; `reason: give 1 to 160 bytes of text without line breaks.` | tool |

Module rejects: LINKED `Refused: invoice <n> has a payment link (<pay>); unlink it first. Nothing changed.`; ALREADY_MARKED `Refused: invoice <n> is already marked not an invoice (by <person> <time>: <note>); nothing changed.`; fallback `the mark`. Reply: `Marked invoice <n> as not an invoice.`

### books (tool module `systems/club/books/booktool`)

Common (`booktool_serve.c`, `booktool_args.c`, `booktool_lookup.c`, `booktool_range.c`, `booktool_words.c`, `booktool_text.c`):
- AVAILABILITY FIRST: `booktool_serve` opens the slices before the body; bank book slice missing: `the bank books are not available.` (not reachable in production). suggest, apply_suggestions, match, unmatch call `booktool_matching` BEFORE the arguments: recon slice missing `matching is not available yet.` (not reachable in production: recon is registered).
- Every failure ends with `\n` (`booktool_fail` -> `booktool_put_line`); texts below omit it. `is_error` = body result negated.
- `booktool_args_object`: NULL accepted; non-object `arguments: give a JSON object.` (not reachable through a family).
- `booktool_args_known(args, prefix, ...)`: first unknown key in source order: `unknown argument: <prefix><key>.`; prefix is "" at top level and `lines[<i>].` inside submit_lines items (0-based index); prefix+key first cut to 127 bytes, then shown cut to 64 bytes (`BOOKTOOL_ARG_NAME_SHOWN`) at a UTF-8 boundary, bytes < 0x20 and 0x7F as `?` (`booktool_put_arg_name`). Fifth copy of the unknown-key text; the only one with a nested prefix.
- `booktool_required(name)`: `<name>: required.`
- Whole number (`booktool_whole_number(value, min, max)`): JSON NUMBER text, 1..9 digits only, min..max; text (`booktool_put_bad_whole`): `<name>: give a whole number from <min> to <max>.` (sixth copy of the whole-number parser; this one takes a minimum).
- Cents (`booktool_cents`): JSON NUMBER text, optional `-`, 1..9 unit digits, optional `.` + 1..2 digits, abs <= max.
- Printable (`booktool_printable`): valid UTF-8, no byte < 0x20, no 0x7F.
- Day (`booktool_arg_day(args, key, name)`): JSON string, `eutime_day_from_text`, 2000-01-01..2099-12-31 (`BANKBOOK_DAY_MIN` 10957, `BANKBOOK_DAY_MAX` 47481): `<name>: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` (name may carry the `lines[<i>].` prefix).
- Month (`booktool_arg_month`): JSON string, `eutime_month_from_text` (YYYY-MM, 2000..2099), first day within the day range: `month: give a month as YYYY-MM.`
- Balance (`booktool_arg_balance`): cents with max 10000000000 cents: `<name>: give an amount with at most two decimals, at most 100000000 in size.`
- Account (`booktool_arg_account`): JSON string 1..20 bytes; all digits -> id 1..16 that exists; else exact label (STATE `bankbook_account_by_label`); any failure (wrong type too): `account: give an account label or id from accounts.`
- Statement (`booktool_arg_statement`): whole number 1..1024 `statement_id: give a whole number from 1 to 1024.`; STATE `statement_id: no statement <n>.`
- File (`booktool_arg_file`): whole number 1..8192 `<name>: give a whole number from 1 to 8192.`; STATE invoices `<name>: no file <n>.`
- Choice (`booktool_arg_choice`): JSON string, exact bytes.
- Range (`booktool_read_range`, used by lines, suggest, apply_suggestions): reads month, from_date, to_date, account, source (`bank`/`cash`: `source: give bank or cash.`), status (`unmatched`/`matched`/`all`: `status: give unmatched, matched or all.`), offset (0..16384: `offset: give a whole number from 0 to 16384.`) in that order — keys not in the action's name list are rejected earlier as unknown; then `combine`: month with from/to `month: give either month or from_date and to_date.`; `to_date: required with from_date.`; `from_date: required with to_date.`; `to_date: must not be before from_date.`; 63+ days `to_date: give at most 62 days from from_date.`; account with source cash `account: not with source cash.`; default month = previous month (CLOCK, `booktool_previous_month`).
- Refusal frame (`booktool_refuse`, `booktool_refuse_with`, `booktool_close_refusal`): `Refused: <words>` + `. Nothing changed.` when the words hold `;`, else `; nothing changed.`. Module words (`booktool_put_words`): BAD_FIELD `the <account|statement|line|text> is not valid (a field outside its limits)`; CHANGED (statement) `statement <n> differs; only file_id can be set`, (line) `a line with this bank_ref is held with other content`; FULL `the list of accounts is full (16)` / `the list of statements is full (1024)` / `the list of bank lines is full (16384)`; VOIDED `statement <n> is voided` (line) / `statement <n> is already voided`; NOT_ACTIVE `<label> was not active on <date>`; CLOSED `<YYYY-MM> is closed; reopen it first`; HAS_LINES `account <n> has lines or statements outside those days (first <date>)`; fixed words: bad date `a date is outside its limits (the days of the statement, at most 400 days, value_date within 7 days)`, bad amount `an amount is 0 or too large`, unknown `the account, statement or line is not known`, fixed fields `kind, currency and IBAN cannot change; add a new account instead`, texts full `the text store of the bank books is full`, `a text part came out of order`, `the text is already complete with other content`; other `the change is not valid (reason <n>)`. Not recorded: `Not <done>: the change could not be recorded.`

#### books.accounts (`list_bank_accounts`) — `booktool_list_accounts` (`booktool_accounts.c`)

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | month | string | optional (default: last three months to this month, CLOCK) | month | `month: give a month as YYYY-MM.` | tool |

#### books.set_account (`set_bank_account`) — `booktool_set_account` (`booktool_account.c`), `booktool_account_args` (`booktool_account_args.c`)
Order: keys; account (lookup); label; kind; currency; iban; opened_date; closed_date; then mode: no account = add (`label`, `kind`, `currency`, `opened_date` required in that order; iban optional in code); account = change (`account: give label, opened_date or closed_date to change.` when none; STATE fixed fields differ -> `Refused: kind, currency and IBAN cannot change; add a new account instead; nothing changed.`); then STATE label used by another account `Refused: <label> is already used by account <n>; nothing changed.`

| # | arg | type | req / default | format | error texts | where |
|---|---|---|---|---|---|---|
| 1 | account | string | optional (mode switch) | account | `account: give an account label or id from accounts.` | tool, state |
| 2 | label | string | required to add | 1..20 bytes: a-z first, then a-z 0-9 `-` | `label: give 1 to 20 lower-case letters, digits or '-', starting with a letter.`; `label: required.` | tool |
| 3 | kind | string | required to add | exact `bank`, `payment_institution`, `acquirer_wallet`, `other` | `kind: give bank, payment_institution, acquirer_wallet or other.`; `kind: required.` | tool |
| 4 | currency | string | required to add | `invoices_currency_from_code` (same 13 codes as invoices) | `currency: give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.`; `currency: required.` | tool |
| 5 | iban | string | optional | raw <= 42 bytes; `booktool_compact`: spaces dropped, a-z upper, only A-Z0-9 allowed, at most 34 kept; result >= 15; NO country/mod-97 check | `iban: give 15 to 34 letters and digits; spaces are removed.` | tool |
| 6 | opened_date | string | required to add | day | day text; `opened_date: required.` | tool |
| 7 | closed_date | string | optional; "" = open | day or "" | day text | tool |

Module rejects: BAD_DATE `Refused: closed_date is before opened_date; nothing changed.`; UNKNOWN `Refused: account <n> is not known; nothing changed.`; HAS_LINES, FULL, others via words. NO_FACT answer `Unchanged.` Reply: `Added account <n> <label>.` / `Changed account <n>.`
README/schema note: the description says "give label, kind, currency, iban and opened_date to add" but the code does not require iban.

#### books.submit_statement (`submit_bank_statement`) — `booktool_statement_args` (`booktool_statement_args.c`), `booktool_submit_statement` (`booktool_statement.c`)
Order: keys; account (required, lookup); statement_id (format, existence, and must belong to that account else `statement_id: no statement <n>.`); from_date; to_date; opening; closing; line_count; md5; file_id; entered; source_file_id; then mode: with statement_id -> file_id required (`file_id: required.`) and nothing else (`statement_id: give only account and file_id with statement_id.`); without -> from_date, to_date, opening, closing, line_count required in that order; order `to_date: must not be before from_date.`; 401+ days `to_date: give at most 400 days from from_date.`; entered default file when md5 given else typed; `md5: required with entered file.`; `md5: not with entered typed.`

| # | arg | type | req / default | format | error texts | where |
|---|---|---|---|---|---|---|
| 1 | account | string | required | account | `account: required.`; account text | tool, state |
| 2 | statement_id | integer | optional (mode) | 1..1024 + exists + same account | statement texts | tool, state |
| 3 | from_date | string | required without statement_id | day | | tool |
| 4 | to_date | string | same | day | | tool |
| 5 | opening | number | same | balance | `opening: give an amount with at most two decimals, at most 100000000 in size.` | tool |
| 6 | closing | number | same | balance | `closing: ...` | tool |
| 7 | line_count | integer | same | 0..8192 | `line_count: give a whole number from 0 to 8192.` | tool |
| 8 | md5 | string | with entered file | 32 hex either case | `md5: give 32 hex digits.` | tool |
| 9 | file_id | integer | required with statement_id | file | file texts | tool, state |
| 10 | entered | string | optional, derived | exact `file`, `typed` | `entered: give file or typed.` | tool |
| 11 | source_file_id | integer | optional | file | file texts | tool, state |

Module rejects (`booktool_statement.c` `refused`): BAD_DATE `Refused: the days are not valid (to_date before from_date, or more than 400 days); nothing changed.`; BAD_AMOUNT `Refused: a balance is above 100000000 in size; nothing changed.`; UNKNOWN `Refused: the account or statement is not known; nothing changed.`; others via words (NOT_ACTIVE, CLOSED, CHANGED, FULL, VOIDED).
Schema disagreement: the shared `to_date` description says "range at most 62 days"; the code allows 400 for a statement.

#### books.submit_lines (`submit_bank_lines`) — `booktool_submit_lines`, `read_batch`, `read_statement`, `read_lines` (`booktool_lines.c`), `booktool_read_line` (`booktool_line_args.c`), `booktool_line_texts` (`booktool_line_texts.c`)
Order: keys; account (format/lookup, optional); statement_id (required, format, existence); account vs statement: `account: statement <n> belongs to <label>.`; lines required (`lines: required.`), array of 1..50 (`lines: give 1 to 50 lines.`); then each item in index order: not an object `lines: give 1 to 50 lines.`; item keys (prefix `lines[<i>].`); booked_date (required); amount (required); bank_ref (required); seq (required); value_date; balance_after; kind; subtype; rows; night; name; reference; party_account; cross rules (value_date with night; night needed when rows > 1; value_date within 7 days; night within 7 days). First bad item stops the whole call; nothing is submitted.
Per item (names below as shown: `lines[<i>].<field>`):

| # | field | type | req / default | format | error text after `lines[<i>].<field>` | where |
|---|---|---|---|---|---|---|
| 1 | booked_date | string | required | day | `: required.`; `: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` | tool |
| 2 | amount | number | required | cents, abs <= 1000000.00, not 0 | `: required.`; `: give an amount with at most two decimals, not 0, at most 1000000 in size.` | tool |
| 3 | bank_ref | string | required | printable 1..36 bytes; UUID / 32 hex / decimal parsed by `bankbook_ref_from_text`, ANY other printable text hashed (SHA-256 first bytes, `booktool_ref_of`) | `: required.`; `: give a UUID, 32 hex digits or a decimal id of up to 19 digits.` | tool |
| 4 | seq | integer | required | 1..65535 | `: required.`; `: give a whole number from 1 to 65535.` | tool |
| 5 | value_date | string | optional | day, within 7 days of booked_date | day text; `: give a day at most 7 days from booked_date.` | tool |
| 6 | balance_after | number | optional | balance | `: give an amount with at most two decimals, at most 100000000 in size.` | tool |
| 7 | kind | string | optional | `bankbook_kind_from_name`: unknown, card_settlement, fee, transfer_in, transfer_out, own_transfer, payout, cash_deposit, cash_withdrawal, card_payment, tax, salary, interest, refund, other | `: give one of unknown, card_settlement, fee, transfer_in, transfer_out, own_transfer, payout, cash_deposit, cash_withdrawal, card_payment, tax, salary, interest, refund or other.` | tool |
| 8 | subtype | integer | optional | 0..65535 | `: give a whole number from 0 to 65535.` | tool |
| 9 | rows | integer | optional, 1 | 1..65535 | `: give a whole number from 1 to 65535.` | tool |
| 10 | night | string | required when rows > 1; not with value_date | day, within 7 days | `: give either value_date or night.`; `: required when rows is above 1.`; `: give a day at most 7 days from booked_date.` | tool |
| 11 | name | string | optional | printable; CUT (not refused) to 140 bytes at a UTF-8 boundary, flag kept | `: give text without control characters.` | tool |
| 12 | reference | string | optional | same, 140 | `: give text without control characters.` | tool |
| 13 | party_account | string | optional | raw <= 42 bytes, compact (spaces dropped, upper, A-Z0-9 only, <= 34), >= 1 | `: give 1 to 34 letters and digits; spaces are removed.` | tool |

Cross-rule order inside `days_fit`: value_date+night; rows>1 without night; value_date distance; night distance.
After parsing, each line is submitted alone; module refusals are reported per line inside a SUCCESS-or-ERROR answer: `- line <i> (<date> <money>): <words>` and text stops `- line <i>: its <field> was not recorded completely (<words>).`; is_error only when nothing was recorded or held and something was refused.
Disagreement: the bank_ref error text lists three formats, but any printable 1..36-byte text is accepted (hashed). Description says "Texts longer than 140 bytes are cut" — matches the code.

#### books.lines (`list_bank_lines`) — `booktool_list_lines` (`booktool_list.c`)
Names: month, from_date, to_date, account, source, status, offset. Range rules above. Reply echoes the range (`<YYYY-MM>` or `<from> to <to>`) and ` of <label>`.

#### books.suggest (`suggest_matches`) — `booktool_suggest` (`booktool_suggest.c`)
Names: month, account, source, offset. Availability (`matching is not available yet.`) before args; range rules (from/to are unknown keys here). Reply `Suggestions <YYYY-MM>[ of <label>]: ...`.

#### books.apply_suggestions (`apply_certain_matches`) — `booktool_apply`, `read_apply` (`booktool_apply.c`)
Names: month, account. Order: availability; keys; month required (`month: required.`) — presence checked BEFORE its format; range (month format, account); STATE month closed: `Refused: <YYYY-MM> is closed; reopen it first. Nothing changed.`

#### books.match (`match_money`) — `booktool_match` (`booktool_match.c`), `booktool_read_match` (`booktool_match_args.c`), `booktool_read_why`, `booktool_why_rules` (`booktool_why_args.c`)
Order: availability; keys; formats: id arrays in order line_ids, cash_ids, invoice_ids, request_ids; amounts (shape + key syntax + values); reason; class; night; payee; note; each; then `money_given`; `all_exist` (STATE, arrays in the same order, elements in order); `build_plan` (members, request invoices added after invoice_ids); `why_rules` (class, night, payee, note); `each_rule`; `keys_named` (amount keys must name plan items); then `booktool_check` (STATE refusals) and commit.

| # | arg | type | req | format | error texts | where |
|---|---|---|---|---|---|---|
| 1 | line_ids | array | one of line_ids/cash_ids non-empty | 0..16 distinct whole numbers 1..16384 | `line_ids: give at most 16 different ids.`; STATE `line_ids: no line <n>.` | tool, state |
| 2 | cash_ids | array | | 0..16 distinct 1..6144 | `cash_ids: give at most 16 different ids.`; `cash_ids: no cash entry <n>.` | tool, state |
| 3 | invoice_ids | array | optional | 0..16 distinct 1..8192 | `invoice_ids: give at most 16 different ids.`; `invoice_ids: no invoice <n>.` | tool, state |
| 4 | request_ids | array | optional | 0..4 distinct 1..2048 | `request_ids: give at most 4 different ids.`; `request_ids: no request <n>.` | tool, state |
| 5 | amounts | object | optional | keys `reason` or `line:`/`cash:`/`invoice:`/`request:` + 1..9 digits without leading 0; values cents > 0, <= 1000000.00 | `amounts: give euro above 0 with at most two decimals, at most 1000000, for keys line:<id>, cash:<id>, invoice:<id>, request:<id> or reason.`; later `amounts: <key> is not an item of this match.` (key echoed, 64-byte cut, `?` for control) | tool, state |
| 6 | reason | string | optional | `recon_reason_from_name`: fee, card_income, salary, contributions, owner, own_transfer, refund, undocumented, other, vat, other_tax, count_difference | `reason: give fee, card_income, salary, contributions, owner, own_transfer, refund, undocumented, other, vat, other_tax or count_difference.` | tool |
| 7 | class | string | required with undocumented, only with it | shift_pay, purchase, other | `class: give shift_pay, purchase or other.`; `class: only with reason undocumented.`; `class: required with reason undocumented.` | tool |
| 8 | night | string | only with card_income or undocumented+shift_pay | day | day text; `night: only with card_income or shift_pay.` | tool |
| 9 | payee | integer or string | only with salary or shift_pay | integer 1..1000000000 existing person, or non-empty string = exact email (`people_by_email`) | `payee: give a person id or email from people.`; `payee: only with shift_pay or salary.` | tool, state |
| 10 | note | string | allowed with other, owner, own_transfer, refund, undocumented | printable 1..160 | `note: give 1 to 160 bytes of text without line breaks.`; `note: not without a reason.`; `note: not with reason <reason>.` | tool |
| 11 | each | boolean | optional, false | | `each: give true or false.`; `each: give a reason and no invoice or request with each.` | tool |

Cross: `line_ids: give line_ids or cash_ids.` (after formats); plan over 32 members `line_ids: a match holds at most 32 items.`
STATE checks (`booktool_check.c`, words in `booktool_fail_words.c`): item cannot take money, month closed, item outside the match's month, item has only <x> open, not balancing (`Refused: the match does not balance: money <m>, explained <e>, difference <d>. Give amounts, add a reason, or add the missing item. Nothing changed.`), already matched, voided, cancelled, wrong sign, `Refused: reason <reason> needs night; nothing changed.` (card_income or undocumented+shift_pay without night), `... needs payee` (shift_pay without payee), `... needs note` (other without note), `... has nothing to balance` (`booktool_check.c` `needs`, checked in the STATE stage, after all argument checks); module RECON rejects (`the matches are full (16384 matches, 40960 items, or 255 matches on one item)` etc.).
Schema disagreement: the description says note is "Required with reason other"; the tool reports a missing note as a STATE-stage failure (`needs note`), not an argument error.

#### books.unmatch (`dissolve_match`) — `booktool_unmatch`, `read_dissolving` (`booktool_unmatch.c`)
Order: availability; keys; match_id required, 1..16384, exists; why required, printable 1..160; STATE dissolved `Refused: match <n> is already dissolved; nothing changed.`; closed month `Refused: <YYYY-MM> is closed; reopen it first. Nothing changed.`

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | match_id | integer | required | 1..16384 (`RECON_MATCHES_CAP`) | `match_id: required.`; `match_id: give a whole number from 1 to 16384.`; `match_id: no match <n>.` | tool, state |
| 2 | why | string | required | printable 1..160 | `why: required.`; `why: give 1 to 160 bytes of text without line breaks.` | tool |

#### books.void (`void_bank_entry`) — `booktool_void`, `read_voiding`, `held`, `refused_before` (`booktool_void.c`)
Order: keys; line_id format; statement_id format; void_reason (required, choice); exactly one of line_id/statement_id; existence (line, then statement); STATE line in a match `Refused: line <l> is in match <m>; dissolve it with unmatch first. Nothing changed.`; already voided `Refused: <line n|statement n> is already voided; nothing changed.`; module refusals via words.

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1a | line_id | integer | one of | 1..16384 | `line_id: give a whole number from 1 to 16384.`; `line_id: no line <n>.` | tool, state |
| 1b | statement_id | integer | one of | 1..1024 | `statement_id: give a whole number from 1 to 1024.`; `statement_id: no statement <n>.` | tool, state |
| 2 | void_reason | string | required | exact `duplicate`, `wrong_import`, `other` | `void_reason: required.`; `void_reason: give duplicate, wrong_import or other.` | tool |

Cross: `give either line_id or statement_id.` — checked AFTER void_reason and BEFORE existence.

### monthend (tool module `systems/club/books/closetool`)

Common (`closetool_serve.c`, `closetool_args.c`, `closetool_lookup.c`, `closetool_words.c`, `closetool_text.c`):
- AVAILABILITY FIRST: monthend slice missing: `the month-end tools are not available.` (not reachable in production). Fiscal slice missing (after args in devices, fiscal, set_device): `Not available: fiscal.` — in devices and fiscal this returns SUCCESS (`return !closetool_fail(...)`, is_error false); in set_device an error. Not reachable in production.
- Every failure ends with `\n` (`closetool_fail` -> `closetool_put_line`); texts below omit it.
- `closetool_args_known`: non-object `arguments: give a JSON object.` (checked here, not in a separate object helper; not reachable through a family); first unknown key in source order `unknown argument: <key>.` — 64-byte cut at a UTF-8 boundary, bytes < 0x20 and 0x7F as `?` (`closetool_put_arg_name`; same rule as books).
- `closetool_required`: `<name>: required.`
- Whole number (`closetool_whole(min,max)`): JSON NUMBER text, 1..10 digits (`WHOLE_DIGITS_MAX` 10, unlike 9 in books/bank and 19 in invoices), min..max; `<name>: give a whole number from <min> to <max>.`
- Cents (`closetool_cents`): optional `-`, 1..9 unit digits, optional `.` + 1..2 digits, abs <= max (copy of `booktool_cents`).
- Text (`closetool_arg_note`): JSON string, untrimmed, 1..max bytes, printable UTF-8: `<name>: give 1 to <max> bytes of text without line breaks.`
- Day (`closetool_arg_day(name, empty_ok)`): JSON string ("" allowed when empty_ok), 2000-01-01..2099-12-31 (`FISCAL_DAY_MIN/MAX`): `<name>: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.`
- Month (`closetool_arg_month`): JSON string `eutime_month_from_text`, 2000..2099: `month: give a month as YYYY-MM.`; then CLOCK: later than this month: `month: give a month that has started.` (`closetool_month_needed`: absent -> required (`month: required.`) or default previous month (CLOCK)).
- Device (`closetool_arg_device`): JSON string; 1..3 digits without value 0 -> id <= 8 that exists; else exact label (STATE); failure (type too): `device: give a device label or id from devices.`
- Word (`closetool_arg_word`): JSON string, exact bytes; wrong type = bad.
- Bool (`closetool_arg_bool`): `<name>: give true or false.`
- Offset (`closetool_arg_offset`): 0..65535: `offset: give a whole number from 0 to 65535.`
- Refusal frame (`closetool_refuse`, `refuse_start/end`): `Refused: <words>` + `. Nothing changed.` when the words hold `;`, else `; nothing changed.` Not recorded `Not <done>: the change could not be recorded.` Words in `closetool_words.c` (month not started, unknown account/device, closed, already closed, can be closed from, nothing to withdraw, store full, person-checked report, device/report fields, list full, device not in use, bad Z/dates, figure too large, fixed device fields).

#### monthend.status (`get_month_status`) — `closetool_status` (`closetool_status.c`)

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | month | string | optional, previous month (CLOCK) | month, started | `month: give a month as YYYY-MM.`; `month: give a month that has started.` | tool, clock |

After args: `Refused: the checklist could not be computed.` (not argument-driven).

#### monthend.confirm (`confirm_month_item`) — `closetool_confirm`, `read_confirm`, `read_choices`, `combination_fits`, `mark_fits` (`closetool_confirm.c`)
Order: keys; month; item (required, choice); mark; account; device; kind; note; then `mark_fits`, then account / device / kind / note combination rules.

| # | arg | type | req / default | format | error texts | where |
|---|---|---|---|---|---|---|
| 1 | month | string | optional, previous month | month | month texts | tool, clock |
| 2 | item | string | required | `monthend_item_from_name`: statements, fiscal, invoices, bank_matched, cash, shifts, paper_invoices_scanned, undocumented_reviewed, package_sent | `item: required.`; `item: give one of statements, fiscal, invoices, bank_matched, cash, shifts, paper_invoices_scanned, undocumented_reviewed or package_sent.` | tool |
| 3 | mark | string | optional, `confirm` | exact confirm, waive, withdraw | `mark: give confirm, waive or withdraw.` | tool |
| 4 | account | string | optional | `closetool_account_of`: 1..3 digits -> account id <= 16 existing, else exact label (STATE) | `account: give an account label or id from books accounts.` | tool, state |
| 5 | device | string | optional | device | `device: give a device label or id from devices.` | tool, state |
| 6 | kind | string | optional (both) | exact payments, vat | `kind: give payments or vat.` | tool |
| 7 | note | string | required to waive; not with withdraw | text 1..48 (`MONTHEND_NOTE_BYTES`) | `note: give 1 to 48 bytes of text without line breaks.`; `note: required to waive.`; `note: not with withdraw.` | tool |

Cross (order): confirm of a computed item (before paper_invoices_scanned) `mark: <item> is computed; waive it instead.`; waive of a person item `mark: <item> is confirmed by a person; it cannot be waived.`; `account: only to waive statements.` (account with item != statements, or with mark confirm); `device: only to waive fiscal.`; `kind: only with device.`; `note: required to waive.`; `note: not with withdraw.`
Module rejects via words. Reply echoes item, month, subject label and the note: `Waived <item> of <YYYY-MM> for <label> (<kind> report): <note>.`

#### monthend.devices (`list_fiscal_devices`) — `closetool_devices` (`closetool_devices.c`)

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | month | string | optional (default: this month and the 2 before, CLOCK) | month, started | month texts | tool, clock |

#### monthend.set_device (`set_fiscal_device`) — `closetool_set_device`, `add_complete`, `change_complete`, `clash_free` (`closetool_set_device.c`), `closetool_read_device_args` (`closetool_device_args.c`)
Order: keys; device (lookup); label; vendor; register; mirror; pos_register; serial; fiscal_memory; from_date; to_date; fiscal availability; mode: add -> label, vendor, register, mirror, serial, from_date required in that order, then `pos_register: required with mirror pos.`, `pos_register: not with mirror none.`, `mirror: pos only for register door or bar.`; change -> `device: give label, pos_register, from_date or to_date to change.`, fixed fields changed `Refused: serial, fiscal memory, vendor, mirror and register cannot change; add the device again from the first of a month. Nothing changed.`, `pos_register: not with mirror none.` (held mirror none); then STATE clashes: label used `Refused: <label> is already used by device <n>; nothing changed.`; serial overlapping days `Refused: serial <serial> is device <n> on those days; set to_date on device <n> first. Nothing changed.`

| # | arg | type | req / default | format | error texts | where |
|---|---|---|---|---|---|---|
| 1 | device | string | optional (mode) | device | device text | tool, state |
| 2 | label | string | required to add | 1..16 bytes, a-z first, then a-z 0-9 `-` | `label: give 1 to 16 lower-case letters, digits or '-', starting with a letter.` | tool |
| 3 | vendor | string | required to add | datecs, daisy, other | `vendor: give datecs, daisy or other.` | tool |
| 4 | register | string | required to add | door, bar, other | `register: give door, bar or other.` | tool |
| 5 | mirror | string | required to add | pos, none | `mirror: give pos or none.` | tool |
| 6 | pos_register | integer | required with mirror pos; not with none | 1..65535 | `pos_register: give a whole number from 1 to 65535.` | tool |
| 7 | serial | string | required to add | 1..16 ASCII letters/digits, upper-cased | `serial: give 1 to 16 letters and digits.` | tool |
| 8 | fiscal_memory | string | optional, "" allowed | 0..16 letters/digits, upper-cased | `fiscal_memory: give 1 to 16 letters and digits.` (text says 1 but 0 is accepted) | tool |
| 9 | from_date | string | required to add | day | day text | tool |
| 10 | to_date | string | optional, "" = open | day or "" | day text | tool |

Module rejects: BAD_DATE `Refused: to_date is before from_date; nothing changed.`; others via words.

#### monthend.submit_fiscal_report (`submit_fiscal_report`) — `closetool_submit_report` (`closetool_report.c`), `closetool_read_report_args` (`closetool_report_args.c`), `closetool_read_figures`, `closetool_read_review` (`closetool_figures.c`)
Order: keys; device (format/lookup, then required — format BEFORE presence: `closetool_arg_device` returns BAD first); month (default previous); kind (format, then required); source; currency; figures; other_groups (+ only with vat); first_z; last_z; last<first; z_count; z_count bound; file_id (format, existence, not with zsum); review; checked; then STATE: POS-mirrored device with source zsum `Refused: <label> is mirrored through the POS; its reports are printed, not summed. Nothing changed.`

| # | arg | type | req / default | format | error texts | where |
|---|---|---|---|---|---|---|
| 1 | device | string | required | device | device text; `device: required.` | tool, state |
| 2 | month | string | optional, previous | month | month texts | tool, clock |
| 3 | kind | string | required | payments, vat | `kind: give payments or vat.`; `kind: required.` | tool |
| 4 | source | string | optional, printed | printed, zsum | `source: give printed or zsum.` | tool |
| 5 | currency | string | optional, EUR | EUR, BGN | `currency: give EUR or BGN.` | tool |
| 6 | figures | object | optional | keys by kind: payments -> cash, card, other, total, storno; vat -> group_a, group_b, group_v, group_g, vat, and rate_a, rate_b, rate_v, rate_g; amount values cents abs <= 100000000.00; rate values STRINGS `D.DD` or `DD.DD`, <= 25.00 | `figures: give an object of the report's figures.`; `figures.<key>: not part of a <payments|vat> report.` (key echoed, 64-byte cut, `?`); `figures.<key>: give a percent from 0.00 to 25.00 with two decimals.`; `figures.<key>: give an amount with at most two decimals, at most 100000000 in size.` | tool |
| 7 | other_groups | boolean | optional, only with vat | | `other_groups: give true or false.`; `other_groups: only with kind vat.` | tool |
| 8 | first_z | integer | optional, 0 | 0..4294967295 | `first_z: give a whole number from 0 to 4294967295.` | tool |
| 9 | last_z | integer | optional, 0 | 0..4294967295 | `last_z: give a whole number from 0 to 4294967295.`; `last_z: must not be below first_z.` | tool |
| 10 | z_count | integer | optional, 0 | 0..255; when last_z > 0, <= last_z - first_z + 1 | `z_count: give a whole number from 0 to 255.`; `z_count: give at most last_z - first_z + 1.` | tool |
| 11 | file_id | integer | optional; not with zsum | 1..8192 + exists | `file_id: give a whole number from 1 to 8192.`; `file_id: no file <n>.`; `file_id: not with source zsum.` | tool, state |
| 12 | review | array | optional | 0..5 distinct figure names of the kind (not rates) | `review: give at most 5 different figure names of a <payments|vat> report.` | tool |
| 13 | checked | boolean | optional, false | | `checked: give true or false.` | tool |

Note: a `last_z` of 0 with a positive `first_z` fails `last_z: must not be below first_z.` (0 < first) — also when last_z is absent (absent reads as 0).
Module rejects via words (person-checked report: `a person already checked the <kind> report (<source>) of <label> for <month>; give checked true to replace it`, closed month, device not in use, bad dates/Z, full).

#### monthend.fiscal (`get_fiscal_month`) — `closetool_fiscal_month` (`closetool_fiscal.c`)

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | month | string | optional, previous | month | month texts | tool, clock |

#### monthend.set_supplier_class (`set_supplier_class`) — `closetool_set_class`, `read_class_args` (`closetool_class.c`)
Order: keys; eik required; eik format; class required; class choice.

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | eik | string | required | 9 or 13 digits AND check digits valid (`invoices_eik_valid`) — stricter than invoices' supplier_eik (shape only) | `eik: required.`; `eik: give 9 or 13 digits of a valid EIK.` | tool |
| 2 | class | string | required | `monthend_class_from_name`: stock, rent, utilities, security, services, marketing, equipment, fees, other, none | `class: required.`; `class: give one of stock, rent, utilities, security, services, marketing, equipment, fees, other or none.` | tool |

Reply echoes the EIK: `Set <eik> (<name>) to <class>.` / `Unchanged: <eik> (...) is already <class>.`

#### monthend.pnl (`get_month_pnl`) — `closetool_pnl` (`closetool_pnl.c`)

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | month | string | optional, previous | month | month texts | tool, clock |
| 2 | view | string | optional, `accounting` | accounting, real, both | `view: give accounting, real or both.` | tool |

After args: `Refused: the figures could not be computed.`

#### monthend.export (`export_month`) — `closetool_export`, `read_export` (`closetool_export.c`)
Order: keys; month (required: `month: required.`); part (format BEFORE presence); offset.

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | month | string | required | month | month texts | tool, clock |
| 2 | part | string | required | manifest, files, bank_lines, fiscal, purchases, cash | `part: give manifest, files, bank_lines, fiscal, purchases or cash.`; `part: required.` | tool |
| 3 | offset | integer | optional, 0 | 0..65535 | offset text | tool |

STATE: `Refused: <YYYY-MM> is not closed; close it first.` (no "nothing changed" tail).

#### monthend.close (`close_month`) — `closetool_close`, `close_allowed` (`closetool_close.c`)

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | month | string | required | month | `month: required.`; month texts | tool, clock |

STATE (in order): `Refused: the checklist could not be computed.`; `Refused: <YYYY-MM> is already closed; nothing changed.`; `Refused: <YYYY-MM> is before the books; nothing changed.`; `Refused: <YYYY-MM> is not ready: <items>. Nothing changed.`; CLOCK `Refused: <YYYY-MM> can be closed from <date>; nothing changed.`; `Refused: the figures could not be computed; nothing changed.`

#### monthend.reopen (`reopen_month`) — `closetool_reopen` (`closetool_close.c`)
Order: keys; month required; reason format; reason required (format before presence is moot: absent is not bad); STATE not closed `Refused: <YYYY-MM> is not closed; nothing changed.`

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | month | string | required | month | month texts | tool, clock |
| 2 | reason | string | required | text 1..56 (`MONTHEND_REOPEN_NOTE_BYTES`) | `reason: give 1 to 56 bytes of text without line breaks.`; `reason: required.` | tool |

Reply echoes the reason: `Reopened <YYYY-MM> (reopen <n>): <reason>.`

### labour (tool module `systems/club/staff/labourtool`)

Common (`labourtool_serve.c`, `labourtool_args.c`, `labourtool_text.c`, `labourtool_words.c`):
- AVAILABILITY FIRST: contracts, shifts or people slice missing: `the labour tools are not available.` (not reachable in production).
- Every failure ends with `\n` (`labourtool_fail` -> `labourtool_put_line`); texts below omit it.
- `labourtool_args_known`: non-object `arguments: give a JSON object.` (not reachable through a family); first unknown key in source order `unknown argument: <key>.` (64-byte cut at a UTF-8 boundary, `?` for bytes < 0x20 and 0x7F; same rule as books/monthend).
- `labourtool_required`: `<name>: required.`
- Whole number (`labourtool_whole_number(min,max)`): JSON NUMBER text, 1..9 characters all digits, min..max; `<name>: give a whole number from <min> to <max>.` (seventh copy; scans characters directly instead of a digit reader — same accepted set as books for valid JSON).
- Day (`labourtool_arg_day`): JSON string, 2000-01-01..2099-12-31 (`CONTRACTS_DAY_MIN/MAX`): `<name>: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.`
- Month (`labourtool_arg_month(name)`): JSON string YYYY-MM 2000..2099: `<name>: give a month as YYYY-MM.` (no "has started" check, unlike monthend).
- Person (`labourtool_arg_person`): JSON integer (`json_get_u64`) 1..4294967295 that exists, or a JSON string holding `@` looked up by `people_by_email`; anything else: `person: give a person id or email from people.` (STATE)
- Position (`labourtool_arg_position`): non-empty JSON string, `shifts_position_by_name` (STATE): `position: give a position name from shifts list_positions.`
- Bool: `<name>: give true or false.`; offset 0..8192: `offset: give a whole number from 0 to 8192.`; choice: exact bytes, wrong type = bad.
- Refusal frame (`labourtool_refuse`, `close_refusal`): `Refused: <words>` + `. Nothing <done>.` when the words hold `;`, else `; nothing <done>.` (`<done>` = changed / approved). Words: full lists (`the list of contracts is full (64)`, `the schedule store is full (240 approvals, 8192 rows)`), BAD_FIELD `the <contract|role|schedule> is not valid (a field outside its limits)`, BAD_DATE `the dates are not valid (end_date before start_date, or a day outside its range)`, UNKNOWN `the person, contract or position is not known`, person change, staging; other `the change is not valid (reason <n>)`. Not recorded `Not <done>: the change could not be recorded.`

#### labour.contracts (`list_contracts`) — `labourtool_list_contracts` (`labourtool_role.c`)
No arguments: every key gives `unknown argument: <key>.`

#### labour.set_contract (`set_contract`) — `labourtool_set_contract`, `labourtool_merge_contract`, `merged_ok`, `prechecked` (`labourtool_contract.c`), `labourtool_read_contract_args` (`labourtool_contract_args.c`)
Order: keys; contract (format, existence); person; kind; daily_hours; start_date; end_date; reference_months; period_start; break_minutes; register_date; medical_date; night_worker; position; then required (only when adding, i.e. no contract): person, kind, start_date, then daily_hours for part_time/full_time; then MERGE with the held contract (STATE) and `merged_ok`: daily hours fit the kind; reference_months 0 for owner/civil; period_start needed/forbidden by reference_months; then STATE prechecks: person change, overlap.

| # | arg | type | req / default | format | error texts | where |
|---|---|---|---|---|---|---|
| 1 | contract | integer | optional (mode: change) | 1..64 + exists | `contract: give a whole number from 1 to 64.`; `contract: no contract <n>.` | tool, state |
| 2 | person | integer or string | required to add | person | person text; `person: required.` | tool, state |
| 3 | kind | string | required to add | part_time, full_time, owner, civil | `kind: give part_time, full_time, owner or civil.`; `kind: required.` | tool |
| 4 | daily_hours | number | required to add part_time/full_time | JSON number text: one digit, optional `.` + 1..2 digits; 1.00..8.00 in quarter hours | `daily_hours: give hours from 1 to 8 in quarter hours.`; `daily_hours: required.` | tool |
| 5 | start_date | string | required to add | day | day text; `start_date: required.` | tool |
| 6 | end_date | string | optional, "" clears | day or "" | day text | tool |
| 7 | reference_months | integer | optional | 0..4 | `reference_months: give 0 to 4.` (own text, not the whole-number text) | tool |
| 8 | period_start | string | with reference_months > 0 | month | `period_start: give a month as YYYY-MM.` | tool |
| 9 | break_minutes | integer | optional | 0..60 | `break_minutes: give a whole number from 0 to 60.` | tool |
| 10 | register_date | string | optional, "" clears | day | day text | tool |
| 11 | medical_date | string | optional, "" clears | day | day text | tool |
| 12 | night_worker | boolean | optional | | `night_worker: give true or false.` | tool |
| 13 | position | string | optional | position | position text | tool, state |

Merged checks (on the merged record = held contract + given fields; kind given as owner/civil clears daily hours and reference months not given; reference_months 0 clears period_start not given): `daily_hours: give 1 to 7.75 for part_time, 8 for full_time, none for owner or civil.`; `reference_months: give 0 for owner or civil.`; `period_start: required with reference_months above 0.`; `period_start: only with reference_months above 0.`
STATE: `Refused: the person of a contract cannot change; add a new contract. Nothing changed.`; overlap (part_time/full_time/owner of the same person): `Refused: <person> already has contract <n> on <date>; end it first. Nothing changed.`
Reply: `Added contract <n> for <person>.` / `Changed contract <n>.` / `Unchanged.`

#### labour.set_role (`set_role`) — `labourtool_set_role`, `role_args` (`labourtool_role.c`)
Order: keys; position (format/lookup BEFORE presence); role (format BEFORE presence).

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | position | string | required | position | position text; `position: required.` | tool, state |
| 2 | role | string | required | exact none, bar, door | `role: give bar, door or none.`; `role: required.` | tool |

Reply echoes the position name: `Shifts of <position> now count as <role> staff.`

#### labour.report (`get_labour_report`) — `labourtool_report`, `report_args`, `months_ok` (`labourtool_report.c`)
Order: keys; month (default this month, CLOCK); to_month (default month); person; offset; then `to_month: must not be before month.`; 5+ months `to_month: give at most four months from month.`

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | month | string | optional, this month | month | `month: give a month as YYYY-MM.` | tool, clock |
| 2 | to_month | string | optional, = month | month | `to_month: give a month as YYYY-MM.` | tool |
| 3 | person | integer or string | optional | person | person text | tool, state |
| 4 | offset | integer | optional | 0..8192 | offset text | tool |

#### labour.coverage (`get_staff_coverage`) — `labourtool_coverage`, `read_args`, `combined_ok` (`labourtool_coverage.c`)
Order: keys; date; from_date; to_date; offset; then date with from/to `date: give either date or from_date and to_date.`; `to_date: required with from_date.`; `from_date: required with to_date.`; `to_date: must not be before from_date.`; 32+ nights `to_date: give at most 31 nights from from_date.`; default (CLOCK) the 7 nights before tonight.

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | date | string | optional | day | day text | tool |
| 2 | from_date | string | with to_date | day | day text | tool |
| 3 | to_date | string | with from_date | day | day text | tool |
| 4 | offset | integer | optional | 0..8192 | offset text | tool |

Same cross-text family as books range (`to_date: required with from_date.` etc.) and bank card_income (`date: give either date or from_date and to_date.`).

#### labour.approve_schedule (`approve_schedule`) — `labourtool_approve`, `month_arg` (`labourtool_approve.c`)

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | month | string | required | month | `month: give a month as YYYY-MM.`; `month: required.` | tool |

STATE after args: `Refused: <YYYY-MM> has no planned shift of a declared person; nothing approved.`; rule findings `Refused: the schedule of <YYYY-MM> breaks <n> rule(s); nothing approved.` + `- <RULE> <person> <when>` lines; `Not approved: the shifts changed while approving; call again.`; module refusals with `<done>` = approved. Reply notes `Approved after the month started.` (CLOCK).

#### labour.export (`export_schedule`) — `labourtool_export`, `export_args` (`labourtool_export.c`)
Order: keys; month (format, then required); part (format, then required); offset.

| # | arg | type | req / default | format and limits | error texts | where |
|---|---|---|---|---|---|---|
| 1 | month | string | required | month | `month: give a month as YYYY-MM.`; `month: required.` | tool |
| 2 | part | string | required | schedule, hours | `part: give schedule or hours.`; `part: required.` | tool |
| 3 | offset | integer | optional | 0..8192 | offset text | tool |

No state refusal: an unapproved month exports what is there.

## 3. Formats and helpers

Each row is one accepted-value rule. "Copies" names every function that implements the same idea; "differs" says
how the copies differ in what they ACCEPT (texts differ almost everywhere; see section 4).

### 3.1 Shared parsers (one implementation, several users)

| format | function (module) | users | exact rule |
|---|---|---|---|
| calendar day | `eutime_day_from_text` (`lib/fmt/eutime`) | every date argument | exactly 10 bytes `YYYY-MM-DD`, digits and dashes, year 1970..2199, a real calendar day (leap years) |
| month | `eutime_month_from_text` (`lib/fmt/eutime`) | books, monthend, labour | exactly 7 bytes `YYYY-MM`, year 2000..2099, month 01..12 (callers then bound it again) |
| UUID | `club_id_from_uuid_text` (`systems/club/base`) | calendar series_id, money event_id, reservations, shifts | 36 bytes, dashes at 8/13/18/23, hex digits either case; no trim |
| trim | `core_str_trim` (`lib/base/core`) | people name/email, feedback texts, pos name/search | drops bytes space and 0x09..0x0D at both ends |
| UTF-8 sequence | `json_utf8_seq_len` (`lib/fmt/jutf8`) | the "printable" checks below | valid UTF-8 sequence length, 0 when invalid |
| person by email | `people_by_email` (`people/people`) | shifts person, books payee, labour person | email compared ASCII case-insensitively; no trim |
| position by name | `shifts_position_by_name` (`staff/shifts`) | shifts position, labour position | ASCII case-insensitive, same length, no trim |
| account by label/id | `bankbook_account_by_label` + id path (`booktool_lookup.c` `account_named`; `closetool_lookup.c` `closetool_account_of`) | books account; monthend confirm account | books: 1..20 bytes, all digits = id 1..16 (any digit count up to 20, value accumulated in u32); monthend: 1..3 digits without value 0 = id <= 16; else exact label. The two id paths differ (books takes any all-digit text up to 20 bytes, so `0007` is account 7; monthend takes 1..3 digits, so `007` passes and `0007` is looked up as a label) |
| currency code | `invoices_currency_from_code` (`invoices/invoices`) | invoices currency, books set_account currency | exact upper-case code from EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY |
| EIK | shape in `invtool_codes.c`; `invoices_eik_valid` (`invoices/invoices/src/invoices_codes.c`) | invoices supplier_eik (shape only: 9 or 13 digits after compaction); monthend set_supplier_class (9 or 13 digits AND both check digits) | two different strictness levels |

### 3.2 Duplicated helpers (one idea, several copies)

| idea | copies (file, function) | differences in what is accepted |
|---|---|---|
| unknown-key check | `peopletool_args.c`, `caltool_args.c`/`caltool_find_args.c`, `synctool_tools.c` `read_arguments`, `reqtool_args.c` `reqtool_args_known`, `moneytool_args.c`, `alerttool_args.c`, `postool_args.c`, `resvtool_args.c`, `shifttool_args.c` `shifttool_begin`, `ledgertool_args.c`, `banktool_args.c`, `invtool_args.c`, `booktool_args.c` (with prefix), `closetool_args.c`, `labourtool_args.c` | all compare exact bytes; sync interleaves value checks; texts and echo rules differ (section 2 trait table) |
| required | `<module>_required` in money, alert, cash, bank, invoices, books, monthend, labour (`<name>: required.`); people/feedback/pos (`<name> is required`); reservations and shifts give the format's text for a missing value | none (presence) |
| whole number from number text | `alerttool_whole_number` (1..9 digits), `ledgertool_whole_number` (1..9), `banktool_whole_number` (1..9), `invtool_whole` (1..19), `booktool_whole_number` (1..9, with min), `closetool_whole` (1..10, with min), `labourtool_whole_number` (1..9 characters, scanned directly), `postool_parse_order` (1..4), `postool_parse_price_cents` (1..6) | accept the same values for valid JSON (JSON forbids leading zeros) and the digit caps never bind before the range; `-0`, `1.0`, `1e2` are refused by all |
| integer via `json_get_u64` | people person, pos product_id/tax_group/unit/offset, shifts slot/offset/person, feedback request id, labour person | integer literal, no sign; `-0` refused |
| integer via `json_get_i64` | calendar limit/offset, reservations party_size/offset, money offset, shifts pay_cents, feedback ranges | integer literal, sign allowed: `-0` reads as 0 and passes a 0..n range |
| euro amount from number text | `moneytool` `cents_from_number` (1..7 unit digits, no sign), `ledgertool` `cents_from_number` (1..7, no sign), `banktool_cents_from_number` (1..9, no sign), `invtool_cents_of` (optional `-`, 1..12), `booktool_cents` (optional `-`, 1..9), `closetool_cents` (optional `-`, 1..9), `postool_parse_price_eur` (1..4 digits, JSON string OR number, leading zeros allowed in a string) | all: optional `.` + 1..2 digits, one decimal = tenths, no exponent, no `+`; limits per caller |
| printable text | `alerttool_arg_note`, `ledgertool` `text_bytes_ok`, `banktool_printable`, `invtool_text_ok`, `booktool_printable`, `closetool_text_ok`; reservations has NO character check; pos name: control bytes only (no UTF-8 check beyond the parser) | the six copies are equal: valid UTF-8 (`json_utf8_seq_len`), no byte < 0x20, no 0x7F, untrimmed |
| one-line / multiline text | `reqtool_arg_text` `judge_text` | trimmed; `\r` dropped and not counted; multiline allows `\t` and `\n`; order control, empty, length |
| name line | `people_name_ok` (`people/people/src/people_value.c`) | valid UTF-8, no control byte, no leading or trailing space (after trim) |
| email | `people_email_ok` | 3..64 bytes, bytes 0x21..0x7E, exactly one `@`, not first or last |
| position name (set) | `shifttool_position.c` `read_name` | 1..24 bytes, no control byte, no `|`, no space at either end, untrimmed |
| date bounds | calendar, reservations, shifts: 1970..2199 (parser only); money, alert, cash, bank, invoices, books, monthend, labour: 2000-01-01..2099-12-31 (each module's own constants: `SALES_NIGHT_MIN/MAX`, `ALERTTOOL_FIRST/LAST_DATE_DAY`, `LEDGER_NIGHT_MIN/MAX`, `BANKTOOL_FIRST/LAST_DAY`, `INVTOOL_FIRST/LAST_DAY`, `BANKBOOK_DAY_MIN/MAX`, `FISCAL_DAY_MIN/MAX`, `CONTRACTS_DAY_MIN/MAX`, all 10957..47481) | two accepted sets |
| clock windows | cash write night (<= current night), bank due (today..today+366), bank paid (today-366..today), monthend month (<= this month), defaults of ranges (cash, bank, books, labour, shifts, monthend) | per caller |
| month | `booktool_arg_month`, `closetool_arg_month` (+ "has started", CLOCK), `labourtool_arg_month` | books and labour equal; monthend adds the clock bound |
| HH:MM | `shifttool` `hm_of` (hour 00..23, minute 00..59); `resvtool_arg_arrival` `clock_minutes` (any `DD:DD`, minute tens 0..5; hour 24..99 refused later with a different text) | different accepted sets at the format step |
| IBAN | `banktool` `iban_copied` + `wallet_iban_ok` (spaces 0x20 removed, a-z upper, 15..34, CC + 2 digits + alnum, mod-97 = 1); `invtool_codes.c` (spaces removed, upper, 15..34, CC + 2 digits + alnum, NO mod-97); `booktool_compact` (raw <= 42 bytes, spaces removed, upper, A-Z0-9 only, >= 15, no structure check) | three accepted sets |
| MD5 | `invtool_md5_of` (`invtool_file.c`), `booktool_statement_args.c` `md5_from` | equal (32 hex, either case) |
| code compaction | `invtool_codes.c` (spaces removed, a-z upper, <= 34), `booktool_compact`, `closetool_device_args.c` `read_code` (no space removal: letters/digits only, upper-cased, <= 16) | differ |
| label | `booktool_account_args.c` `label_ok` (1..20, a-z then a-z0-9-), `closetool_device_args.c` `label_ok` (1..16, same alphabet) | length only |
| person reference | shifts `shifttool_read_person` (u64 1..4294967295 NOT checked for existence, or string with `@` -> email lookup); labour `labourtool_arg_person` (u64 1..4294967295 that exists, or string with `@`); books `payee_of` (number text 1..1000000000 that exists, or ANY non-empty string -> email lookup) | three accepted sets |
| request id | `reqtool_arg_request` | trimmed string `R-`/`r-` + digits, or u64; 1..4294967295 |
| product id | `postool_parse_product_id` | string `new-`? + digits (no leading 0), or u64 |
| category reference | `postool_find_category` | name (Cyrillic/ASCII fold) or `new-<digits>` or POS group id |
| wallet account id | `wallet_id_from_text` (`bank/wallet/src/wallet_id.c`) | 36-char UUID, 32 hex, or 1..19 decimal digits without leading 0 |
| bank line ref | `booktool_ref_of` (`booktool_ref.c`) | printable 1..36 bytes; UUID / 32 hex / decimal parsed by `bankbook_ref_from_text`, anything else hashed (SHA-256) |
| word choice | exact bytes in most modules; feedback folds ASCII case and reads space and `-` as `_` with synonym pairs (`reqtool_words.c`); sync and calendar brand: ASCII case-insensitive; pos category: Cyrillic+ASCII fold | four matching rules |
| offsets | json_get_i64 >= 0 (calendar, reservations), json_get_u64 (shifts), fixed max (alert 2048, cash 6656/366/512, bank 1024/2048, invoices 8192, books 16384, monthend 65535, labour 8192, pos 512/256, money 62), STATE max (feedback list, reservations list) | per caller |

### 3.3 Distinct accepted-value rules, numbered

1 day 1970..2199 (calendar, reservations, shifts) · 2 day 2000-01-01..2099-12-31 (eight modules) · 3 month YYYY-MM 2000..2099 ·
4 month that has started (monthend, clock) · 5 UUID · 6 integer literal without sign (`json_get_u64` and number-text
whole numbers) · 7 integer literal with sign (`json_get_i64`) · 8 euro, unsigned, 1..7 unit digits (money, cash) ·
9 euro, unsigned, 1..9 (bank) · 10 signed amount, 1..12 (invoices) · 11 signed cents, 1..9 (books, monthend) ·
12 pos price, string or number, 1..4 digits · 13 printable text, untrimmed · 14 feedback one-line text · 15 feedback
multiline text · 16 raw byte length only (reservations) · 17 people name line · 18 people email · 19 position name
for set_position · 20 HH:MM 00:00..23:59 (shifts) · 21 `DD:DD` arrival (reservations) · 22 IBAN with mod-97 (bank) ·
23 IBAN shape (invoices) · 24 compact account text >= 15 (books iban) and 1..34 (books party_account) · 25 MD5 ·
26 EIK shape · 27 EIK with check digits · 28 VAT number · 29 BIC · 30 device serial / fiscal memory code ·
31 books account label · 32 monthend device label · 33 shifts person · 34 labour person · 35 books payee ·
36 request id `R-12` · 37 product id `new-231` · 38 category reference · 39 wallet account id · 40 bank line ref ·
41 books account reference · 42 monthend account reference · 43 monthend device reference · 44 currency code ·
45 language (two lower-case ASCII letters) · 46 Drive file id (1..64 of A-Za-z0-9 `-` `_`) · 47 VAT rate `D.DD`/`DD.DD`
<= 25.00 · 48 daily hours, quarters 1..8 · 49 position reference (lookup) · 50 brand name (lookup) · 51 series id or
name · 52 folded status/kind words (feedback) · 53 sync system name (case-insensitive) · 54 exact word choice ·
55 boolean · 56 pieces map (denomination keys) · 57 amounts map (`line:<id>` keys) · 58 figures map (kind-dependent
keys) · 59 confidence map (reading-field keys) · 60 arrays of distinct ids · 61 arrays of records (set_defaults
shifts, submit_lines lines) · 62 array of names (needs_review, review).

That is 62 distinct accepted-value rules.

## 4. Error-text catalogue

### 4.1 Near-duplicates: one meaning, several spellings

| meaning | spellings (module) |
|---|---|
| unknown key | `unknown argument; the arguments are <a> and <b>` (people, calendar, pos: `<a>, <b> and <c>`); `list_series takes no arguments` (calendar); `unknown argument; this tool takes no arguments` (pos); `Bad argument <key>: get_sync_status takes no arguments.` / `Bad argument <key>: sync_now takes only system.` (sync); `unknown argument <key>; the arguments are <a>, <b> and <c>` (feedback); `unknown argument <key>; the arguments are <a>, <b>, <c>` / `unknown argument <key>; the tool takes no arguments` (shifts); `unknown argument <key>` (reservations); `unknown argument: <key>.` (money, notifications, cash, bank, invoices, books with `lines[<i>].` prefix, monthend, labour) |
| missing | `<name> is required` (people, feedback, pos); `<name>: required.` (money, notifications, cash, bank, invoices, books, monthend, labour); the format text itself (reservations, shifts); `duplicate_of is required when status is duplicate`, `night: required when rows is above 1.`, `pos_register: required with mirror pos.`, `md5: required with entered file.`, `class: required with reason undocumented.`, `period_start: required with reference_months above 0.`, `to_date: required with from_date.`, `from_date: required with to_date.`, `category: required for kind transfer: ...`, `reason: required unless outcome is read.`, `note: required to waive.` |
| not a string | `<name> must be a string` (people, calendar, feedback, pos category); elsewhere folded into the format text |
| boolean | `<name> must be true or false` (people, feedback, pos); `<name>: expected true or false` (reservations); `<name>: give true or false.` (cash, bank, invoices, books, monthend, labour) |
| date | `date must be a date as YYYY-MM-DD` (calendar); `date: expected YYYY-MM-DD` (reservations); `<name> must be a date YYYY-MM-DD` (shifts); `<name>: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` (money, cash listing); `date: give a night as YYYY-MM-DD between 2000-01-01 and the current night, <date>.` (cash writing); `<name>: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` (notifications, bank, invoices, books, monthend, labour) |
| month | `month: give a month as YYYY-MM.` (books, monthend); `<name>: give a month as YYYY-MM.` (labour); `month: give a month that has started.` (monthend) |
| date order | `to_date must not be before from_date` (calendar, shifts); `to_date: must not be before from_date.` (money, notifications, cash, bank, invoices, books, labour); `to_month: must not be before month.` (labour); `last_z: must not be below first_z.` (monthend) |
| range length | `the range is at most 62 nights` (calendar); `a range holds at most 31 nights` (shifts); `from_date, to_date: the range holds <n> nights; at most 62.` (money) / `... at most 366.` (cash); `to_date: give at most 62 nights from from_date.` (bank); `to_date: give at most 62 days from from_date.` / `to_date: give at most 400 days from from_date.` (books); `to_date: give at most 31 nights from from_date.` (labour); `to_month: give at most four months from month.` (labour) |
| one of two forms | `give either date or from_date and to_date, not both` + `give date, or from_date and to_date` + `from_date and to_date go together` (calendar); `date: give either date or from_date and to_date.` (bank, labour); `month: give either month or from_date and to_date.` (books); `give either date or event_id.` (money); `give event_id or date, not both` + `give event_id or date` (reservations, shifts); `give either invoice_id or md5.`, `give either cash_entry_id or paid_elsewhere.` (invoices); `give either beneficiary_id or iban.` (bank); `give either line_id or statement_id.` (books); `give the price as price_eur or as price_cents, not both` + `give the price as price_eur or as price_cents` (pos); `give only one of series_id, event_id and date` (shifts) |
| at least one | `give name, email or both` (people); `give title, body or both` (feedback); `give at least one of name, category, price_eur and price_cents`, `give at least one of name and order` (pos); `give at least one of table, party_size, arrival, notes` (reservations); `give name, or id`, `give name or pay_cents to change`, `give series_id, event_id or date` (shifts); `give pieces, coins or total.` (cash); `give at least one field to correct.` (invoices); `account: give label, opened_date or closed_date to change.`, `line_ids: give line_ids or cash_ids.` (books); `device: give label, pos_register, from_date or to_date to change.` (monthend) |
| offset | `offset must be an integer, 0 or more` (calendar, shifts); `offset: expected an integer of 0 or more` + `offset: expected an integer from 0 to <n>` (reservations); `offset must be an integer from 0 to <highest>` (feedback); `offset must be a whole number from 0 to <most>` (pos); `offset: give a whole number from 0 to <max>.` (money, notifications, cash, bank, invoices, books, monthend, labour) |
| whole number | `<name>: give a whole number from <min> to <max>.` (notifications, cash, bank, invoices, books, monthend, labour); `<name> must be an integer from <a> to <b>` (people person, calendar limit, feedback, shifts slot/id); `reference_months: give 0 to 4.` (labour) |
| text | `<name>: give 1 to <max> bytes of text without line breaks.` (notifications note, invoices, books, monthend); `... (about <n/2> Cyrillic or <n> Latin letters).` (cash counterparty/reason, bank reason); `note: give at most 768 bytes of text without line breaks.` (cash count); `<name>: 1 to <max> bytes` / `<name>: at most <max> bytes` (reservations); `note must be text of at most 52 bytes without control characters` (shifts); feedback's control/empty/too-long trio; `name must be 1 to 64 bytes (about 32 Cyrillic letters)` (people); `name must be 1 to 56 bytes of text (about 28 Cyrillic or 56 Latin letters) without control characters` (pos); `lines[<i>].<field>: give text without control characters.` (books) |
| euro | `<name>: give euro as a number from 0 to 1000000 with at most two decimals.` (money); `amount: give euro as a number from 0.01 to 20000 with at most two decimals, for example 45.50.`, `<name>: give euro as a number from 0 to 100000 with at most two decimals.` (cash); `amount: give euro from 0.01 to 100000 with at most two decimals.` (bank); `<field>: give an amount from -1000000 to 1000000 with at most two decimals, for example 437.38.` (invoices); `<name>: give an amount with at most two decimals, at most 100000000 in size.` (books, monthend); `price_eur must be euro with at most two decimals, from 0 to 1000, for example 6.50` (pos) |
| IBAN | `iban: give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.` (bank, invoices); `iban: give 15 to 34 letters and digits; spaces are removed.` (books); `lines[<i>].party_account: give 1 to 34 letters and digits; spaces are removed.` (books) |
| MD5 | `md5: give the file's MD5 checksum as 32 hexadecimal digits.` (invoices); `md5: give 32 hex digits.` (books) |
| person | `person must be an integer from 1 to 4294967295` (people); `person must be a person id or an email` + `person: no person with the email <email>` (shifts); `person: give a person id or email from people.` (labour); `payee: give a person id or email from people.` (books) |
| position | `position must be a position name; list_positions shows them` + `unknown position <name>; list_positions shows them` (shifts); `position: give a position name from shifts list_positions.` (labour) |
| UUID / event | `event_id: not a UUID.` + `event_id: no event with this id in the calendar.` (money); `<name>: expected a UUID such as <example>` + `event_id: no event with this id` (reservations); `event_id must be a UUID such as 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33` + `event_id: no such event in the calendar or in the shifts` (shifts); `series_id must be a UUID` (shifts) |
| not found by id | `<name>: no entry <n> in the cash ledger.` (cash, invoices `cash_entry_id`); `invoice_id: no invoice <n>.`, `invoice_ids: no invoice <n>.` (invoices, bank, books); `request_id: no request <n>.` / `request_ids: no request <n>.` (bank, books); `statement_id: no statement <n>.`, `line_id: no line <n>.`, `line_ids: no line <n>.`, `match_id: no match <n>.`, `<name>: no file <n>.` (books, monthend file_id); `notification_id: no notification <n>.`; `contract: no contract <n>.`; `id: no position with that id`; `<name>: there is no request R-<id>`; `reservation_id: no reservation with this id`; `unknown product_id; list_products shows the ids`; `Refused: there is no person <person>.` |
| refusal tail | `; nothing changed.` / `. Nothing changed.` chosen by whether the words hold `;` (books, monthend, labour with `<done>`); fixed tails elsewhere; `; nothing was changed.` (feedback); `nothing approved.` (labour); no tail (reservations, pos, shifts) |

### 4.2 All texts

Built from the texts quoted in section 2 (script in the worker's scratch area: every backtick span that reads as a
failure text, `\n` removed, `lines[<i>].<field>` restored as the prefix of submit_lines texts). 698 rows. "Actions"
counts the per-action rows that quote the text; a module rule applies to every action that uses the helper.
The last column counts the module's test files that contain the text's fixed parts in order: proof that a test
exercises that text shape, not that every action's instance is pinned. Texts with no test: the rows marked
"none found".

| # | text | actions whose rows quote it | module rule (every action using the helper) | test files of the module holding its fixed parts |
|---|---|---|---|---|
| 1 | `- line <i>: its <field> was not recorded completely (<words>).` | 1 (books.submit_lines) | - | 1: `booktool_lines_test.c` |
| 2 | `..., but its text was not fully stored; add it again with comment_on_request.` | 1 (feedback.comment) | - | none found |
| 3 | `<field>: give reading fields only with outcome read.` | 1 (invoices.submit_reading) | - | 1: `invtool_args_test.c` |
| 4 | `<id> is deleted on the POS and cannot be changed here.` | 0  | pos | 1: `postool_refusal_test.c` |
| 5 | `<id> is gone from the POS and cannot be changed here.` | 0  | pos | 1: `postool_refusal_test.c` |
| 6 | `<label> was not active on <date>` | 0  | books | 2: `booktool_lines_test.c` |
| 7 | `<n> events on <YYYY-MM-DD>; give event_id: <uuid> <name>; <uuid> <name>...` | 0  | shifts | 2: `shifttool_args_test.c` |
| 8 | `<name> is required` | 0  | feedback, pos | 3: `reqtool_args_test.c` |
| 9 | `<name> is too long: <len> bytes, the limit is <max> bytes of UTF-8 (a Latin letter, digit or space is 1 byte, a Cyrillic letter 2, most emoji 4); shorten it by at least <len-max> bytes` | 0  | feedback | 3: `reqtool_create_test.c` |
| 10 | `<name> may contain line breaks and tabs but no other control characters` | 0  | feedback | 1: `reqtool_args_test.c` |
| 11 | `<name> must be a date YYYY-MM-DD` | 0  | shifts | 1: `shifttool_args_test.c` |
| 12 | `<name> must be a local time HH:MM` | 0  | shifts | 1: `shifttool_args_test.c` |
| 13 | `<name> must be a request id such as R-12` | 0  | feedback | 1: `reqtool_args_test.c` |
| 14 | `<name> must be a string` | 0  | feedback | 1: `reqtool_args_test.c` |
| 15 | `<name> must be an integer from <lowest> to <highest>` | 0  | feedback | 3: `reqtool_args_test.c` |
| 16 | `<name> must be one line without control characters` | 0  | feedback | 1: `reqtool_args_test.c` |
| 17 | `<name> must be true or false` | 0  | feedback | 1: `reqtool_args_test.c` |
| 18 | `<name> must lie within a day of the event` | 0  | shifts | 1: `shifttool_time_test.c` |
| 19 | `<name> must not be empty` | 0  | feedback | 1: `reqtool_args_test.c` |
| 20 | `<name>: 1 to <max> bytes` | 0  | reservations | none found |
| 21 | `<name>: at most <max> bytes` | 0  | reservations | 1: `resvtool_args_test.c` |
| 22 | `<name>: expected a UUID such as <example>` | 0  | reservations | 1: `resvtool_args_test.c` |
| 23 | `<name>: expected true or false` | 0  | reservations | 1: `resvtool_args_test.c` |
| 24 | `<name>: give 1 to <max> bytes of text without line breaks.` | 0  | invoices, monthend | 2: `closetool_args_test.c` |
| 25 | `<name>: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` | 0  | bank, books, invoices, labour, monthend, notifications | 7: `banktool_args_test.c` |
| 26 | `<name>: give a month as YYYY-MM.` | 0  | labour | 1: `labourtool_args_test.c` |
| 27 | `<name>: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` | 0  | cash, money | 2: `ledgertool_args_test.c` |
| 28 | `<name>: give a whole number from 1 to 6144.` | 0  | cash | 1: `ledgertool_args_test.c` |
| 29 | `<name>: give a whole number from 1 to 8192.` | 0  | books | 1: `booktool_args_test.c` |
| 30 | `<name>: give a whole number from <min> to <max>.` | 0  | books, labour, monthend | 4: `booktool_args_test.c` |
| 31 | `<name>: give an amount with at most two decimals, at most 100000000 in size.` | 0  | books | 1: `booktool_args_test.c` |
| 32 | `<name>: give euro as a number from 0 to 100000 with at most two decimals.` | 0  | cash | 2: `ledgertool_amount_test.c` |
| 33 | `<name>: give euro as a number from 0 to 1000000 with at most two decimals.` | 0  | money | 1: `moneytool_set_test.c` |
| 34 | `<name>: give true or false.` | 0  | bank, cash, labour, monthend | 4: `banktool_args_test.c` |
| 35 | `<name>: no entry <n> in the cash ledger.` | 0  | cash | 1: `ledgertool_args_test.c` |
| 36 | `<name>: no file <n>.` | 0  | books | 1: `booktool_args_test.c` |
| 37 | `<name>: required.` | 0  | bank, books, cash, invoices, labour, money, monthend | 9: `banktool_args_test.c` |
| 38 | `<name>: there is no request R-<id>` | 0  | feedback | 1: `reqtool_args_test.c` |
| 39 | `<position> <slot> is taken by <who>; unassign it first.` | 0  | shifts | 1: `shifttool_assign_test.c` |
| 40 | `<who> has no shift on this event` | 1 (shifts.unassign) | - | 3: `shifttool_args_test.c` |
| 41 | `<who> is already on <position> <slot> of this event.` | 0  | shifts | 2: `shifttool_assign_test.c` |
| 42 | `<who> is on <position> <slot>; unassign it first.` | 1 (shifts.remove) | shifts | 2: `shifttool_add_test.c` |
| 43 | `<YYYY-MM> is closed; reopen it first` | 0  | books | 5: `booktool_lines_test.c` |
| 44 | `a date is outside its limits (the days of the statement, at most 400 days, value_date within 7 days)` | 0  | books | 1: `booktool_lines_test.c` |
| 45 | `a default set holds at most 12 shifts in 12 lines.` | 0  | shifts | none found |
| 46 | `a line with this bank_ref is held with other content` | 0  | books | 2: `booktool_examples_test.c` |
| 47 | `a person already checked the <kind> report (<source>) of <label> for <month>; give checked true to replace it` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_devices_test.c` |
| 48 | `a range holds at most 31 nights` | 1 (shifts.list) | - | 1: `shifttool_args_test.c` |
| 49 | `account: give an account label or id from accounts.` | 1 (books.set_account) | books | 2: `booktool_args_test.c` |
| 50 | `account: give an account label or id from books accounts.` | 1 (monthend.confirm) | - | 1: `closetool_args_test.c` |
| 51 | `account: give label, opened_date or closed_date to change.` | 1 (books.set_account) | - | 1: `booktool_args_test.c` |
| 52 | `account: not with source cash.` | 0  | books | 1: `booktool_match_args_test.c` |
| 53 | `account: only to waive statements.` | 1 (monthend.confirm) | - | 1: `closetool_args_test.c` |
| 54 | `account: required.` | 1 (books.submit_statement) | - | 1: `booktool_args_test.c` |
| 55 | `amount: give euro as a number from 0.01 to 20000 with at most two decimals, for example 45.50.` | 1 (cash.add) | - | 1: `ledgertool_amount_test.c` |
| 56 | `amount: give euro from 0.01 to 100000 with at most two decimals.` | 1 (bank.request_payment) | - | 1: `banktool_args_test.c` |
| 57 | `amount: required.` | 2 (bank.request_payment, cash.add) | - | 2: `banktool_args_test.c` |
| 58 | `amounts: <key> is not an item of this match.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 59 | `amounts: give euro above 0 with at most two decimals, at most 1000000, for keys line:<id>, cash:<id>, invoice:<id>, request:<id> or reason.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 60 | `an amount is 0 or too large` | 0  | books | none found |
| 61 | `arguments must be an object` | 3 (calendar.find, calendar.series, calendar.upcoming) | feedback, people, pos, reservations, shifts | 10: `caltool_args_test.c` |
| 62 | `arguments: give a JSON object.` | 0  | bank, books, cash, invoices, labour, money, monthend, notifications | 9: `banktool_args_test.c` |
| 63 | `arrival: expected HH:MM from 00:00 to 23:59` | 1 (reservations.update) | reservations | 1: `resvtool_args_test.c` |
| 64 | `Bad argument <first key>: get_sync_status takes no arguments.` | 1 (sync.status) | - | 1: `synctool_status_test.c` |
| 65 | `Bad argument <key>: sync_now takes only system.` | 1 (sync.run) | - | 1: `synctool_now_test.c` |
| 66 | `Bad argument system: get_sync_status takes no arguments.` | 1 (sync.status) | - | 1: `synctool_status_test.c` |
| 67 | `Bad argument system: it must be a string.` | 1 (sync.run) | - | 1: `synctool_now_test.c` |
| 68 | `Bad argument system: no outside system is named "<system>"; the names are <n1>, <n2>, ....` | 1 (sync.run) | - | 1: `synctool_now_test.c` |
| 69 | `bar, door: together must not be above expected.` | 1 (money.set_forecast) | - | 1: `moneytool_set_test.c` |
| 70 | `bar: give euro as ...` | 1 (money.set_forecast) | - | 1: `moneytool_set_test.c` |
| 71 | `before_count: give true or false.` | 3 (cash.add, cash.book_till, cash.void) | - | 1: `ledgertool_args_test.c` |
| 72 | `beneficiary_id: give a beneficiary_id from get_wallet.` | 1 (bank.request_payment) | - | 1: `banktool_args_test.c` |
| 73 | `body is too long: ...` | 2 (feedback.report, feedback.request) | - | 2: `reqtool_create_test.c` |
| 74 | `body may contain line breaks and tabs but no other control characters` | 2 (feedback.report, feedback.request) | - | 1: `reqtool_args_test.c` |
| 75 | `body must be a string` | 2 (feedback.report, feedback.request) | - | 1: `reqtool_args_test.c` |
| 76 | `book_difference: give true or false.` | 1 (cash.count) | - | 1: `ledgertool_args_test.c` |
| 77 | `brand must be a string` | 2 (calendar.find, calendar.upcoming) | - | 2: `caltool_args_test.c` |
| 78 | `break_minutes: give a whole number from 0 to 60.` | 1 (labour.set_contract) | - | 1: `labourtool_args_test.c` |
| 79 | `cash_entry_id: give a whole number from 1 to 6144.` | 1 (invoices.link_payment) | - | 1: `invtool_args_test.c` |
| 80 | `cash_entry_id: no entry <n> in the cash ledger.` | 1 (invoices.link_payment) | - | 1: `invtool_args_test.c` |
| 81 | `cash_ids: give at most 16 different ids.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 82 | `cash_ids: no cash entry <n>.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 83 | `category <id> is gone from the POS.` | 0  | pos | 1: `postool_category_refusal_test.c` |
| 84 | `category is required` | 3 (pos.add_product, pos.remove_category, pos.update_category) | - | 2: `postool_args_test.c` |
| 85 | `category must be a string` | 5 (pos.add_product, pos.list_products, pos.remove_category, pos.update_category, +1) | pos | 2: `postool_args_test.c` |
| 86 | `category: an entry of kind <kind> takes <c1>, <c2> or <c3>.` | 1 (cash.add) | - | 1: `ledgertool_args_test.c` |
| 87 | `category: give one of operations, supplies, materials, delivery_handling, supplier_delivery, transport_waste, staff_advance, owner_transfer, pass_through, count_reconciliation.` | 0  | cash | 1: `ledgertool_args_test.c` |
| 88 | `category: required for kind transfer: owner_transfer, staff_advance or pass_through.` | 1 (cash.add) | - | 1: `ledgertool_args_test.c` |
| 89 | `checked: give true or false.` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_args_test.c` |
| 90 | `class: give one of stock, rent, utilities, security, services, marketing, equipment, fees, other or none.` | 1 (monthend.set_supplier_class) | - | 1: `closetool_args_test.c` |
| 91 | `class: give shift_pay, purchase or other.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 92 | `class: only with reason undocumented.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 93 | `class: required with reason undocumented.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 94 | `class: required.` | 1 (monthend.set_supplier_class) | - | 1: `closetool_args_test.c` |
| 95 | `coins: give euro as a number from 0 to 100000 with at most two decimals.` | 1 (cash.count) | - | 1: `ledgertool_args_test.c` |
| 96 | `comments_from must be an integer from 1 to <total or 1>` | 1 (feedback.get) | - | 1: `reqtool_get_test.c` |
| 97 | `confidence: <key> is not a reading field.` | 1 (invoices.submit_reading) | - | 1: `invtool_args_test.c` |
| 98 | `confidence: give an object from reading field names to whole numbers from 0 to 100.` | 1 (invoices.submit_reading) | - | 1: `invtool_args_test.c` |
| 99 | `contract: give a whole number from 1 to 64.` | 1 (labour.set_contract) | - | 1: `labourtool_args_test.c` |
| 100 | `contract: no contract <n>.` | 1 (labour.set_contract) | - | 1: `labourtool_args_test.c` |
| 101 | `counterparty: give 1 to 32 bytes of text without line breaks (about 16 Cyrillic or 32 Latin letters).` | 1 (cash.add) | - | 1: `ledgertool_args_test.c` |
| 102 | `counterparty: required.` | 1 (cash.add) | - | 1: `ledgertool_args_test.c` |
| 103 | `currency: give EUR or BGN.` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_args_test.c` |
| 104 | `currency: give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.` | 1 (books.set_account) | - | 1: `booktool_args_test.c` |
| 105 | `currency: required.` | 1 (books.set_account) | - | 1: `booktool_args_test.c` |
| 106 | `daily_hours: give 1 to 7.75 for part_time, 8 for full_time, none for owner or civil.` | 1 (labour.set_contract) | - | 2: `labourtool_args_test.c` |
| 107 | `daily_hours: give hours from 1 to 8 in quarter hours.` | 1 (labour.set_contract) | - | 1: `labourtool_args_test.c` |
| 108 | `daily_hours: required.` | 1 (labour.set_contract) | - | 1: `labourtool_args_test.c` |
| 109 | `date must be a date as YYYY-MM-DD` | 1 (calendar.find) | - | 1: `caltool_find_args_test.c` |
| 110 | `date must be a date YYYY-MM-DD` | 1 (shifts.list) | - | 1: `shifttool_args_test.c` |
| 111 | `date: <date> has <n> events; give event_id` | 1 (reservations.book) | - | 1: `resvtool_book_test.c` |
| 112 | `date: expected YYYY-MM-DD` | 2 (reservations.book, reservations.list) | reservations | 1: `resvtool_args_test.c` |
| 113 | `date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` | 1 (bank.card_income) | - | none found |
| 114 | `date: give a night as ...` | 1 (money.set_forecast) | - | none found |
| 115 | `date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` | 2 (cash.balance, money.get) | - | none found |
| 116 | `date: give a night as YYYY-MM-DD between 2000-01-01 and the current night, <current night>.` | 0  | cash | 1: `ledgertool_args_test.c` |
| 117 | `date: give a night as YYYY-MM-DD between 2000-01-01 and the current night, <date>.` | 1 (cash.add) | - | 1: `ledgertool_args_test.c` |
| 118 | `date: give either date or from_date and to_date.` | 2 (bank.card_income, labour.coverage) | - | 2: `banktool_args_test.c` |
| 119 | `date: no event on <date>` | 1 (reservations.book) | - | 1: `resvtool_book_test.c` |
| 120 | `date: required.` | 2 (cash.book_till, money.set_forecast) | - | 2: `ledgertool_args_test.c` |
| 121 | `device: give a device label or id from devices.` | 1 (monthend.confirm) | monthend | 1: `closetool_args_test.c` |
| 122 | `device: give label, pos_register, from_date or to_date to change.` | 1 (monthend.set_device) | - | 1: `closetool_devices_test.c` |
| 123 | `device: only to waive fiscal.` | 1 (monthend.confirm) | - | 1: `closetool_args_test.c` |
| 124 | `device: required.` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_args_test.c` |
| 125 | `direction: an entry of kind <kind> is always <in\|out>.` | 1 (cash.add) | - | 2: `ledgertool_args_test.c` |
| 126 | `direction: give in or out.` | 1 (cash.add) | cash | 1: `ledgertool_args_test.c` |
| 127 | `direction: required.` | 1 (cash.add) | - | 1: `ledgertool_args_test.c` |
| 128 | `door: give euro as ...` | 1 (money.set_forecast) | - | 1: `moneytool_set_test.c` |
| 129 | `drive_file_id: give the Drive file id: 1 to 64 letters, digits, - or _.` | 1 (invoices.submit_file) | - | 1: `invtool_args_test.c` |
| 130 | `drive_file_id: required.` | 1 (invoices.submit_file) | - | 1: `invtool_args_test.c` |
| 131 | `due_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` | 1 (bank.request_payment) | - | none found |
| 132 | `due_date: give a date from today to <date>.` | 1 (bank.request_payment) | - | 1: `banktool_args_test.c` |
| 133 | `due_date: give a date from today to <today+366>.` | 0  | bank | 1: `banktool_args_test.c` |
| 134 | `due_date: required.` | 1 (bank.request_payment) | - | 1: `banktool_args_test.c` |
| 135 | `duplicate_of is allowed only with status duplicate` | 1 (feedback.set_status) | - | 1: `reqtool_args_test.c` |
| 136 | `duplicate_of is required when status is duplicate` | 1 (feedback.set_status) | - | 1: `reqtool_args_test.c` |
| 137 | `duplicate_of must be a request id such as R-12` | 1 (feedback.set_status) | - | 1: `reqtool_args_test.c` |
| 138 | `duplicate_of must name another request, not R-<id> itself` | 1 (feedback.set_status) | - | 1: `reqtool_args_test.c` |
| 139 | `duplicate_of: there is no request R-<n>` | 1 (feedback.set_status) | - | 1: `reqtool_args_test.c` |
| 140 | `each: give a reason and no invoice or request with each.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 141 | `each: give true or false.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 142 | `eik: give 9 or 13 digits of a valid EIK.` | 1 (monthend.set_supplier_class) | - | 1: `closetool_args_test.c` |
| 143 | `eik: required.` | 1 (monthend.set_supplier_class) | - | 1: `closetool_args_test.c` |
| 144 | `email must be a string` | 1 (people.add) | people | 1: `peopletool_args_test.c` |
| 145 | `email must be at most 64 bytes` | 1 (people.add) | people | 1: `peopletool_args_test.c` |
| 146 | `email must look like name@example.com: printable ASCII, no spaces, exactly one @` | 1 (people.add) | people | 1: `peopletool_args_test.c` |
| 147 | `email: at most 128 bytes` | 1 (reservations.book) | - | 1: `resvtool_args_test.c` |
| 148 | `end_time must be a local time HH:MM` | 1 (shifts.assign) | - | 1: `shifttool_args_test.c` |
| 149 | `end_time must lie within a day of the event` | 1 (shifts.assign) | - | 1: `shifttool_time_test.c` |
| 150 | `entered: give file or typed.` | 1 (books.submit_statement) | - | 1: `booktool_args_test.c` |
| 151 | `entry_id: give a whole number from 1 to 6144.` | 1 (cash.void) | - | 1: `ledgertool_args_test.c` |
| 152 | `entry_id: no entry <n> in the cash ledger.` | 1 (cash.void) | - | 1: `ledgertool_args_test.c` |
| 153 | `entry_id: required.` | 1 (cash.void) | - | 1: `ledgertool_args_test.c` |
| 154 | `event_id must be a UUID such as 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33` | 1 (shifts.list) | shifts | 1: `shifttool_args_test.c` |
| 155 | `event_id: expected a UUID such as 6f1c2d3e-...` | 1 (reservations.book) | - | 1: `resvtool_args_test.c` |
| 156 | `event_id: expected a UUID such as 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f` | 1 (reservations.list) | - | 1: `resvtool_args_test.c` |
| 157 | `event_id: no event with this id` | 1 (reservations.book) | - | 1: `resvtool_args_test.c` |
| 158 | `event_id: no event with this id in the calendar.` | 1 (money.get) | - | 1: `moneytool_args_test.c` |
| 159 | `event_id: no such event in the calendar or in the shifts` | 1 (shifts.list) | shifts | 1: `shifttool_args_test.c` |
| 160 | `event_id: not a UUID.` | 1 (money.get) | - | 1: `moneytool_args_test.c` |
| 161 | `event_id: the event's night is not between 2000-01-01 and 2099-12-31.` | 1 (money.get) | - | 1: `moneytool_args_test.c` |
| 162 | `expected: give euro as a number from 0 to 1000000 with at most two decimals.` | 1 (money.set_forecast) | - | 1: `moneytool_set_test.c` |
| 163 | `expected: required.` | 1 (money.set_forecast) | - | 1: `moneytool_args_test.c` |
| 164 | `extractors: give local or local_and_claude.` | 1 (invoices.submit_reading) | - | 1: `invtool_args_test.c` |
| 165 | `Failed: the sync request for <name> could not be recorded; nothing more was requested.` | 1 (sync.run) | - | 1: `synctool_now_test.c` |
| 166 | `Failed: the sync status is not available.` | 2 (sync.run, sync.status) | - | 2: `synctool_now_test.c` |
| 167 | `figures.<key>: give a percent from 0.00 to 25.00 with two decimals.` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_args_test.c` |
| 168 | `figures.<key>: give an amount with at most two decimals, at most 100000000 in size.` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_args_test.c` |
| 169 | `figures.<key>: not part of a <payments\|vat> report.` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_args_test.c` |
| 170 | `figures: give an object of the report's figures.` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_args_test.c` |
| 171 | `file_id: give a whole number from 1 to 8192.` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_args_test.c` |
| 172 | `file_id: no file <n>.` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_args_test.c` |
| 173 | `file_id: not with source zsum.` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_args_test.c` |
| 174 | `file_id: required.` | 1 (books.submit_statement) | - | 1: `booktool_args_test.c` |
| 175 | `first_z: give a whole number from 0 to 4294967295.` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_args_test.c` |
| 176 | `fiscal_memory: give 1 to 16 letters and digits.` | 1 (monthend.set_device) | - | 1: `closetool_args_test.c` |
| 177 | `from_date and to_date must be given together` | 1 (shifts.list) | - | 1: `shifttool_args_test.c` |
| 178 | `from_date must be a date as YYYY-MM-DD` | 1 (calendar.find) | - | 1: `caltool_find_args_test.c` |
| 179 | `from_date must be a date YYYY-MM-DD` | 1 (shifts.list) | - | 1: `shifttool_args_test.c` |
| 180 | `from_date, to_date: the range holds <n> nights; at most 366.` | 0  | cash | 1: `ledgertool_args_test.c` |
| 181 | `from_date, to_date: the range holds <n> nights; at most 62.` | 1 (money.list) | - | 2: `moneytool_args_test.c` |
| 182 | `from_date: give a date as ...` | 1 (bank.card_income) | - | none found |
| 183 | `from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` | 1 (notifications.list) | - | 1: `alerttool_args_test.c` |
| 184 | `from_date: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` | 1 (money.list) | - | none found |
| 185 | `from_date: required with to_date.` | 1 (labour.coverage) | books | 2: `booktool_match_args_test.c` |
| 186 | `from_date: required.` | 2 (cash.summary, money.list) | - | 2: `ledgertool_args_test.c` |
| 187 | `give 1 to 120 bytes of text without line breaks.` | 0  | invoices | 1: `invtool_args_test.c` |
| 188 | `give 1 to 32 bytes of text without line breaks.` | 0  | invoices | 1: `invtool_args_test.c` |
| 189 | `give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.` | 0  | invoices | 1: `invtool_args_test.c` |
| 190 | `give 4 to 14 letters and digits starting with two letters, for example BG204123454.` | 0  | invoices | 1: `invtool_args_test.c` |
| 191 | `give 8 or 11 letters and digits starting with four letters.` | 0  | invoices | 1: `invtool_args_test.c` |
| 192 | `give 9 or 13 digits.` | 0  | invoices | 1: `invtool_args_test.c` |
| 193 | `give an amount from -1000000 to 1000000 with at most two decimals, for example 437.38.` | 0  | invoices | 1: `invtool_args_test.c` |
| 194 | `give at least one field to correct.` | 1 (invoices.correct) | - | 1: `invtool_args_test.c` |
| 195 | `give at least one of name and order` | 1 (pos.update_category) | - | 1: `postool_category_args_test.c` |
| 196 | `give at least one of name, category, price_eur and price_cents` | 1 (pos.update_product) | - | 1: `postool_args_test.c` |
| 197 | `give at least one of table, party_size, arrival, notes` | 1 (reservations.update) | - | 1: `resvtool_args_test.c` |
| 198 | `give bank_transfer, card, cash or other.` | 0  | invoices | 1: `invtool_args_test.c` |
| 199 | `give date, or from_date and to_date` | 1 (calendar.find) | - | 1: `caltool_find_args_test.c` |
| 200 | `give either beneficiary_id or iban.` | 1 (bank.request_payment) | - | 1: `banktool_args_test.c` |
| 201 | `give either cash_entry_id or paid_elsewhere.` | 1 (invoices.link_payment) | - | 1: `invtool_args_test.c` |
| 202 | `give either date or event_id.` | 1 (money.get) | - | 1: `moneytool_args_test.c` |
| 203 | `give either date or from_date and to_date, not both` | 1 (calendar.find) | - | 1: `caltool_find_args_test.c` |
| 204 | `give either invoice_id or md5.` | 1 (invoices.get) | - | 1: `invtool_args_test.c` |
| 205 | `give either line_id or statement_id.` | 1 (books.void) | - | 1: `booktool_match_args_test.c` |
| 206 | `give event_id or date` | 2 (reservations.book, reservations.list) | shifts | 2: `resvtool_args_test.c` |
| 207 | `give event_id or date, not both` | 2 (reservations.book, reservations.list) | shifts | 2: `resvtool_args_test.c` |
| 208 | `give invoice, credit_note, debit_note or proforma.` | 0  | invoices | 1: `invtool_args_test.c` |
| 209 | `give name or pay_cents to change` | 1 (shifts.set_position) | - | 1: `shifttool_args_test.c` |
| 210 | `give name, email or both` | 1 (people.update) | - | 1: `peopletool_args_test.c` |
| 211 | `give name, or id` | 1 (shifts.set_position) | - | 1: `shifttool_args_test.c` |
| 212 | `give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.` | 0  | invoices | 1: `invtool_args_test.c` |
| 213 | `give only one of series_id, event_id and date` | 1 (shifts.list_defaults) | - | 1: `shifttool_args_test.c` |
| 214 | `give person, or position and slot` | 1 (shifts.unassign) | - | 1: `shifttool_args_test.c` |
| 215 | `give pieces, coins or total.` | 1 (cash.count) | - | 1: `ledgertool_args_test.c` |
| 216 | `give series_id, event_id or date` | 1 (shifts.set_defaults) | - | 1: `shifttool_args_test.c` |
| 217 | `give slot with position` | 1 (shifts.unassign) | - | 1: `shifttool_args_test.c` |
| 218 | `give the price as price_eur or as price_cents` | 1 (pos.add_product) | - | 1: `postool_args_test.c` |
| 219 | `give the price as price_eur or as price_cents, not both` | 2 (pos.add_product, pos.update_product) | - | 1: `postool_args_test.c` |
| 220 | `give title, body or both` | 1 (feedback.edit) | - | 1: `reqtool_args_test.c` |
| 221 | `give true or false.` | 0  | invoices | 1: `invtool_args_test.c` |
| 222 | `guest_name: 1 to 128 bytes` | 1 (reservations.book) | - | 1: `resvtool_args_test.c` |
| 223 | `high: give euro as ...` | 1 (money.set_forecast) | - | 1: `moneytool_set_test.c` |
| 224 | `high: must not be below expected.` | 1 (money.set_forecast) | - | 1: `moneytool_set_test.c` |
| 225 | `iban: give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.` | 1 (bank.request_payment) | - | 1: `banktool_args_test.c` |
| 226 | `iban: give 15 to 34 letters and digits; spaces are removed.` | 1 (books.set_account) | - | 1: `booktool_args_test.c` |
| 227 | `id is required` | 1 (feedback.get) | - | 1: `reqtool_args_test.c` |
| 228 | `id must be a request id such as R-12` | 1 (feedback.get) | - | 1: `reqtool_args_test.c` |
| 229 | `id must be an integer from 1 to 32` | 1 (shifts.set_position) | - | 1: `shifttool_args_test.c` |
| 230 | `id: no position with that id` | 1 (shifts.set_position) | - | 1: `shifttool_args_test.c` |
| 231 | `id: there is no request R-<id>` | 1 (feedback.get) | - | 1: `reqtool_args_test.c` |
| 232 | `include_archived: give true or false.` | 1 (bank.wallet) | - | 1: `banktool_args_test.c` |
| 233 | `include_cancelled: expected true or false` | 1 (reservations.list) | - | 1: `resvtool_args_test.c` |
| 234 | `include_removed must be true or false` | 1 (people.list) | people | 1: `peopletool_args_test.c` |
| 235 | `include_retired must be true or false` | 1 (pos.list_products) | pos | 1: `postool_args_test.c` |
| 236 | `include_unreadable: give true or false.` | 1 (invoices.list_files) | - | 1: `invtool_args_test.c` |
| 237 | `invoice_id: give a whole number from 1 to 8192.` | 0  | invoices | 1: `invtool_args_test.c` |
| 238 | `invoice_id: no invoice <n>.` | 0  | invoices | 1: `invtool_args_test.c` |
| 239 | `invoice_id: required.` | 2 (invoices.submit_reading, invoices.unlink_payment) | - | 1: `invtool_args_test.c` |
| 240 | `invoice_ids: give 1 to 16 different invoice ids.` | 1 (bank.request_payment) | - | 1: `banktool_args_test.c` |
| 241 | `invoice_ids: give at most 16 different ids.` | 1 (books.match) | - | none found |
| 242 | `invoice_ids: no invoice <n>.` | 2 (bank.request_payment, books.match) | - | 2: `banktool_args_test.c` |
| 243 | `is required` | 1 (feedback.edit) | - | 1: `reqtool_args_test.c` |
| 244 | `item: give one of statements, fiscal, invoices, bank_matched, cash, shifts, paper_invoices_scanned, undocumented_reviewed or package_sent.` | 1 (monthend.confirm) | - | 1: `closetool_args_test.c` |
| 245 | `item: required.` | 1 (monthend.confirm) | - | 1: `closetool_args_test.c` |
| 246 | `kind must be feature or bug` | 1 (feedback.list) | - | 1: `reqtool_args_test.c` |
| 247 | `kind, currency and IBAN cannot change; add a new account instead` | 0  | books | 2: `booktool_account_test.c` |
| 248 | `kind: give bank, payment_institution, acquirer_wallet or other.` | 1 (books.set_account) | - | 1: `booktool_args_test.c` |
| 249 | `kind: give one of income, expense, refund, transfer, correction, opening.` | 0  | cash | 1: `ledgertool_args_test.c` |
| 250 | `kind: give part_time, full_time, owner or civil.` | 1 (labour.set_contract) | - | 1: `labourtool_args_test.c` |
| 251 | `kind: give payments or vat.` | 2 (monthend.confirm, monthend.submit_fiscal_report) | - | 1: `closetool_args_test.c` |
| 252 | `kind: not a known kind.` | 1 (cash.add) | - | none found |
| 253 | `kind: only with device.` | 1 (monthend.confirm) | - | 1: `closetool_args_test.c` |
| 254 | `kind: required.` | 3 (books.set_account, labour.set_contract, monthend.submit_fiscal_report) | - | 3: `booktool_args_test.c` |
| 255 | `label: give 1 to 16 lower-case letters, digits or '-', starting with a letter.` | 1 (monthend.set_device) | - | 1: `closetool_args_test.c` |
| 256 | `label: give 1 to 20 lower-case letters, digits or '-', starting with a letter.` | 1 (books.set_account) | - | 1: `booktool_args_test.c` |
| 257 | `label: required.` | 1 (books.set_account) | - | 1: `booktool_args_test.c` |
| 258 | `last_z: give a whole number from 0 to 4294967295.` | 1 (monthend.submit_fiscal_report) | - | none found |
| 259 | `last_z: must not be below first_z.` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_args_test.c` |
| 260 | `limit must be an integer from 1 to 50` | 1 (calendar.upcoming) | - | 1: `caltool_args_test.c` |
| 261 | `line_count: give a whole number from 0 to 8192.` | 1 (books.submit_statement) | - | 1: `booktool_args_test.c` |
| 262 | `line_id: give a whole number from 1 to 16384.` | 1 (books.void) | - | 1: `booktool_match_args_test.c` |
| 263 | `line_id: no line <n>.` | 1 (books.void) | - | 1: `booktool_match_args_test.c` |
| 264 | `line_ids: a match holds at most 32 items.` | 1 (books.match) | - | none found |
| 265 | `line_ids: give at most 16 different ids.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 266 | `line_ids: give line_ids or cash_ids.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 267 | `line_ids: no line <n>.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 268 | `lines: give 1 to 50 lines.` | 1 (books.submit_lines) | - | 1: `booktool_args_test.c` |
| 269 | `lines: required.` | 1 (books.submit_lines) | - | 1: `booktool_args_test.c` |
| 270 | `lines[<i>].<field>: give 1 to 34 letters and digits; spaces are removed.` | 1 (books.submit_lines) | - | 1: `booktool_args_test.c` |
| 271 | `lines[<i>].<field>: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` | 1 (books.submit_lines) | - | 3: `booktool_args_test.c` |
| 272 | `lines[<i>].<field>: give a day at most 7 days from booked_date.` | 1 (books.submit_lines) | - | 1: `booktool_args_test.c` |
| 273 | `lines[<i>].<field>: give a UUID, 32 hex digits or a decimal id of up to 19 digits.` | 1 (books.submit_lines) | - | 1: `booktool_args_test.c` |
| 274 | `lines[<i>].<field>: give a whole number from 0 to 65535.` | 1 (books.submit_lines) | - | 1: `booktool_args_test.c` |
| 275 | `lines[<i>].<field>: give a whole number from 1 to 65535.` | 1 (books.submit_lines) | - | 1: `booktool_args_test.c` |
| 276 | `lines[<i>].<field>: give an amount with at most two decimals, at most 100000000 in size.` | 1 (books.submit_lines) | - | 1: `booktool_args_test.c` |
| 277 | `lines[<i>].<field>: give an amount with at most two decimals, not 0, at most 1000000 in size.` | 1 (books.submit_lines) | - | 1: `booktool_args_test.c` |
| 278 | `lines[<i>].<field>: give either value_date or night.` | 1 (books.submit_lines) | - | 1: `booktool_args_test.c` |
| 279 | `lines[<i>].<field>: give one of unknown, card_settlement, fee, transfer_in, transfer_out, own_transfer, payout, cash_deposit, cash_withdrawal, card_payment, tax, salary, interest, refund or other.` | 1 (books.submit_lines) | - | 1: `booktool_args_test.c` |
| 280 | `lines[<i>].<field>: give text without control characters.` | 1 (books.submit_lines) | - | 1: `booktool_args_test.c` |
| 281 | `lines[<i>].<field>: required when rows is above 1.` | 1 (books.submit_lines) | - | 1: `booktool_args_test.c` |
| 282 | `lines[<i>].<field>: required.` | 1 (books.submit_lines) | - | 2: `booktool_args_test.c` |
| 283 | `list_series takes no arguments` | 1 (calendar.series) | - | 1: `caltool_series_test.c` |
| 284 | `low: give euro as ...` | 1 (money.set_forecast) | - | 1: `moneytool_set_test.c` |
| 285 | `low: must not be above expected.` | 1 (money.set_forecast) | - | 1: `moneytool_set_test.c` |
| 286 | `mark: <item> is computed; waive it instead.` | 1 (monthend.confirm) | - | 1: `closetool_args_test.c` |
| 287 | `mark: <item> is confirmed by a person; it cannot be waived.` | 1 (monthend.confirm) | - | 1: `closetool_args_test.c` |
| 288 | `mark: give confirm, waive or withdraw.` | 1 (monthend.confirm) | - | 1: `closetool_args_test.c` |
| 289 | `match_id: give a whole number from 1 to 16384.` | 1 (books.unmatch) | - | 1: `booktool_match_args_test.c` |
| 290 | `match_id: no match <n>.` | 1 (books.unmatch) | - | 1: `booktool_match_args_test.c` |
| 291 | `match_id: required.` | 1 (books.unmatch) | - | 1: `booktool_match_args_test.c` |
| 292 | `matching is not available yet.` | 1 (books.suggest) | books | 1: `booktool_match_args_test.c` |
| 293 | `md5: give 32 hex digits.` | 1 (books.submit_statement) | - | 1: `booktool_args_test.c` |
| 294 | `md5: give the file's MD5 checksum as 32 hexadecimal digits.` | 2 (invoices.get, invoices.submit_file) | - | 1: `invtool_args_test.c` |
| 295 | `md5: not with entered typed.` | 1 (books.submit_statement) | - | 1: `booktool_args_test.c` |
| 296 | `md5: required with entered file.` | 1 (books.submit_statement) | - | 1: `booktool_args_test.c` |
| 297 | `md5: required.` | 1 (invoices.submit_file) | - | 1: `invtool_args_test.c` |
| 298 | `mime_type: give the MIME type as text, at most 255 bytes.` | 1 (invoices.submit_file) | - | 1: `invtool_args_test.c` |
| 299 | `mime_type: required.` | 1 (invoices.submit_file) | - | 1: `invtool_args_test.c` |
| 300 | `mine must be true or false` | 1 (feedback.list) | - | 1: `reqtool_args_test.c` |
| 301 | `mirror: give pos or none.` | 1 (monthend.set_device) | - | 1: `closetool_args_test.c` |
| 302 | `mirror: pos only for register door or bar.` | 1 (monthend.set_device) | - | 1: `closetool_args_test.c` |
| 303 | `modified_utc_s: give Unix seconds from 0 to 4102444799.` | 1 (invoices.submit_file) | - | 1: `invtool_args_test.c` |
| 304 | `month: give a month as YYYY-MM.` | 5 (books.accounts, labour.approve_schedule, labour.export, labour.report, +1) | books, monthend | 4: `booktool_args_test.c` |
| 305 | `month: give a month that has started.` | 1 (monthend.status) | monthend | 1: `closetool_args_test.c` |
| 306 | `month: give either month or from_date and to_date.` | 0  | books | 1: `booktool_match_args_test.c` |
| 307 | `month: required.` | 5 (books.apply_suggestions, labour.approve_schedule, labour.export, monthend.close, +1) | monthend | 3: `booktool_match_args_test.c` |
| 308 | `more than one series has that name; give its id` | 1 (calendar.find) | - | 1: `caltool_find_args_test.c` |
| 309 | `name is required` | 3 (people.add, pos.add_category, pos.add_product) | - | 4: `peopletool_args_test.c` |
| 310 | `name must be 1 to 24 bytes of text without control characters or a bar, and no space at either end` | 1 (shifts.set_position) | - | 1: `shifttool_args_test.c` |
| 311 | `name must be 1 to 56 bytes of text (about 28 Cyrillic or 56 Latin letters) without control characters` | 0  | pos | 2: `postool_args_test.c` |
| 312 | `name must be 1 to 64 bytes (about 32 Cyrillic letters)` | 2 (people.add, people.update) | people | 1: `peopletool_args_test.c` |
| 313 | `name must be a string` | 2 (people.add, people.update) | people | 1: `peopletool_args_test.c` |
| 314 | `name must be valid UTF-8 without control characters` | 2 (people.add, people.update) | people | 1: `peopletool_args_test.c` |
| 315 | `needs_review: <word> is not a reading field.` | 1 (invoices.submit_reading) | - | 1: `invtool_args_test.c` |
| 316 | `needs_review: give an array of reading field names.` | 1 (invoices.submit_reading) | - | 1: `invtool_args_test.c` |
| 317 | `night: only with card_income or shift_pay.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 318 | `night_worker: give true or false.` | 1 (labour.set_contract) | - | 1: `labourtool_args_test.c` |
| 319 | `no event on <YYYY-MM-DD>` | 0  | shifts | 1: `shifttool_args_test.c` |
| 320 | `no open <position> shift on this event; give slot, or use add_shift` | 2 (shifts.assign, shifts.remove) | - | 4: `shifttool_add_test.c` |
| 321 | `no product of <category> is on the POS to copy the tax group and unit from; give tax_group and unit (list_categories shows the values in use).` | 0  | pos | 1: `postool_refusal_test.c` |
| 322 | `no product on the POS uses tax group <tax_group>; list_categories shows the values in use.` | 0  | pos | 1: `postool_refusal_test.c` |
| 323 | `no product on the POS uses unit <unit>; list_categories shows the values in use.` | 0  | pos | 1: `postool_refusal_test.c` |
| 324 | `Not <done>: the change could not be recorded.` | 0  | books, labour, monthend | 10: `booktool_account_test.c` |
| 325 | `Not added: the change could not be recorded.` | 0  | cash | 1: `ledgertool_fake_test.c` |
| 326 | `Not approved: the shifts changed while approving; call again.` | 1 (labour.approve_schedule) | - | 1: `labourtool_schedule_test.c` |
| 327 | `Not available: fiscal.` | 0  | monthend | 1: `closetool_slices_test.c` |
| 328 | `Not cancelled: the change could not be recorded.` | 1 (bank.cancel_request) | - | 1: `banktool_close_test.c` |
| 329 | `Not marked: the change could not be recorded.` | 2 (bank.mark_paid, notifications.mark_done) | - | 2: `banktool_close_test.c` |
| 330 | `Not recorded: the change could not be recorded.` | 0  | invoices | 4: `invtool_correct_test.c` |
| 331 | `Not requested: the change could not be recorded.` | 1 (bank.request_payment) | - | 1: `banktool_request_test.c` |
| 332 | `Not set: the change could not be recorded.` | 1 (money.set_forecast) | - | 1: `moneytool_set_test.c` |
| 333 | `Not voided: the change could not be recorded.` | 1 (cash.void) | - | 1: `ledgertool_fake_test.c` |
| 334 | `note is too long: ...` | 1 (feedback.withdraw) | - | 1: `reqtool_status_test.c` |
| 335 | `note must be a string` | 1 (feedback.withdraw) | - | 1: `reqtool_args_test.c` |
| 336 | `note must be one line without control characters` | 1 (feedback.withdraw) | - | 1: `reqtool_args_test.c` |
| 337 | `note must be text of at most 52 bytes without control characters` | 0  | shifts | 1: `shifttool_args_test.c` |
| 338 | `Note not set: the change could not be recorded.` | 0  | shifts | none found |
| 339 | `note: give 1 to 160 bytes of text without line breaks.` | 2 (books.match, notifications.mark_done) | notifications | 2: `booktool_match_args_test.c` |
| 340 | `note: give 1 to 48 bytes of text without line breaks.` | 1 (monthend.confirm) | - | 1: `closetool_args_test.c` |
| 341 | `note: give 1 to 768 bytes of text without line breaks.` | 1 (cash.add) | - | 1: `ledgertool_args_test.c` |
| 342 | `note: give at most 768 bytes of text without line breaks.` | 1 (cash.count) | - | 1: `ledgertool_args_test.c` |
| 343 | `note: not with reason <reason>.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 344 | `note: not with withdraw.` | 1 (monthend.confirm) | - | 1: `closetool_args_test.c` |
| 345 | `note: not without a reason.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 346 | `note: required to waive.` | 1 (monthend.confirm) | - | 1: `closetool_args_test.c` |
| 347 | `note: required.` | 1 (cash.add) | - | 1: `ledgertool_args_test.c` |
| 348 | `notes: at most 1024 bytes` | 2 (reservations.book, reservations.update) | - | 1: `resvtool_args_test.c` |
| 349 | `Nothing booked: night <date> has no POS receipts.` | 1 (cash.book_till) | - | 1: `ledgertool_till_test.c` |
| 350 | `Nothing booked: the POS receipts of night <date> have no cash to book (cash ..., card ...` | 1 (cash.book_till) | - | 1: `ledgertool_till_test.c` |
| 351 | `notification_id: give a whole number from 1 to 2048.` | 1 (notifications.mark_done) | - | 1: `alerttool_args_test.c` |
| 352 | `notification_id: no notification <n>.` | 1 (notifications.mark_done) | - | 1: `alerttool_args_test.c` |
| 353 | `notification_id: required.` | 1 (notifications.mark_done) | - | 1: `alerttool_args_test.c` |
| 354 | `notifications are not available.` | 0  | notifications | 2: `alerttool_args_test.c` |
| 355 | `offset must be a whole number from 0 to 256` | 1 (pos.check_changes) | - | 1: `postool_args_test.c` |
| 356 | `offset must be a whole number from 0 to 512` | 1 (pos.list_products) | - | 1: `postool_args_test.c` |
| 357 | `offset must be a whole number from 0 to <most>` | 0  | pos | 1: `postool_args_test.c` |
| 358 | `offset must be an integer from 0 to <highest>` | 1 (feedback.list) | - | 2: `reqtool_args_test.c` |
| 359 | `offset must be an integer, 0 or more` | 3 (calendar.find, shifts.list, shifts.mine) | shifts | 2: `caltool_find_args_test.c` |
| 360 | `offset: expected an integer from 0 to <n>` | 1 (reservations.list) | - | 1: `resvtool_list_test.c` |
| 361 | `offset: expected an integer from 0 to <total-1 or 0>` | 0  | reservations | 1: `resvtool_list_test.c` |
| 362 | `offset: expected an integer of 0 or more` | 1 (reservations.list) | reservations | 1: `resvtool_args_test.c` |
| 363 | `offset: give a whole number from 0 to 1024.` | 1 (bank.card_income) | - | 1: `banktool_args_test.c` |
| 364 | `offset: give a whole number from 0 to 16384.` | 0  | books | 1: `booktool_match_args_test.c` |
| 365 | `offset: give a whole number from 0 to 2048.` | 2 (bank.list_requests, notifications.list) | - | 2: `banktool_args_test.c` |
| 366 | `offset: give a whole number from 0 to 366.` | 1 (cash.summary) | - | 1: `ledgertool_args_test.c` |
| 367 | `offset: give a whole number from 0 to 512.` | 1 (cash.counts) | - | 1: `ledgertool_args_test.c` |
| 368 | `offset: give a whole number from 0 to 62.` | 1 (money.list) | - | 1: `moneytool_args_test.c` |
| 369 | `offset: give a whole number from 0 to 65535.` | 0  | monthend | 1: `closetool_args_test.c` |
| 370 | `offset: give a whole number from 0 to 6656.` | 1 (cash.list) | - | 1: `ledgertool_args_test.c` |
| 371 | `offset: give a whole number from 0 to 8192.` | 0  | invoices, labour | 2: `invtool_args_test.c` |
| 372 | `offset: give a whole number from 0 to <max>.` | 0  | bank, cash | 2: `banktool_args_test.c` |
| 373 | `only the author of R-<id>, <author name>, can edit or withdraw it; you can comment on it instead.` | 0  | feedback | 2: `reqtool_status_test.c` |
| 374 | `opened_date: required.` | 1 (books.set_account) | - | 1: `booktool_args_test.c` |
| 375 | `opening: give an amount with at most two decimals, at most 100000000 in size.` | 1 (books.submit_statement) | - | 1: `booktool_args_test.c` |
| 376 | `order must be a whole number from 0 to 9999` | 1 (pos.add_category) | pos | 2: `postool_category_args_test.c` |
| 377 | `other_groups: give true or false.` | 1 (monthend.submit_fiscal_report) | - | none found |
| 378 | `other_groups: only with kind vat.` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_args_test.c` |
| 379 | `outcome: give read, unreadable, not_an_invoice or skipped.` | 1 (invoices.submit_reading) | - | 1: `invtool_args_test.c` |
| 380 | `outcome: required.` | 1 (invoices.submit_reading) | - | 1: `invtool_args_test.c` |
| 381 | `paid_date: give a date from <date> to today.` | 1 (bank.mark_paid) | - | 1: `banktool_args_test.c` |
| 382 | `paid_date: give a date from <today-366> to today.` | 0  | bank | 1: `banktool_args_test.c` |
| 383 | `paid_elsewhere: give 1 to 160 bytes of text without line breaks.` | 1 (invoices.link_payment) | - | 1: `invtool_args_test.c` |
| 384 | `part: give manifest, files, bank_lines, fiscal, purchases or cash.` | 1 (monthend.export) | - | 1: `closetool_args_test.c` |
| 385 | `part: give schedule or hours.` | 1 (labour.export) | - | 1: `labourtool_args_test.c` |
| 386 | `part: required.` | 2 (labour.export, monthend.export) | - | 2: `closetool_args_test.c` |
| 387 | `path: give 1 to 255 bytes of text without line breaks.` | 1 (invoices.submit_file) | - | 1: `invtool_args_test.c` |
| 388 | `path: required.` | 1 (invoices.submit_file) | - | 1: `invtool_args_test.c` |
| 389 | `pay must be from 0 to 1000000 cents.` | 0  | shifts | none found |
| 390 | `pay_cents must be an integer from 0 to 1000000, or null` | 0  | shifts | 1: `shifttool_args_test.c` |
| 391 | `payee: give a person id or email from people.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 392 | `payee: only with shift_pay or salary.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 393 | `period_start: give a month as YYYY-MM.` | 1 (labour.set_contract) | - | 1: `labourtool_args_test.c` |
| 394 | `period_start: only with reference_months above 0.` | 1 (labour.set_contract) | - | 1: `labourtool_args_test.c` |
| 395 | `period_start: required with reference_months above 0.` | 1 (labour.set_contract) | - | 1: `labourtool_args_test.c` |
| 396 | `person #<n> is unknown or not active.` | 0  | shifts | 1: `shifttool_assign_test.c` |
| 397 | `person is required` | 2 (people.remove, people.update) | people | 1: `peopletool_args_test.c` |
| 398 | `person must be a person id or an email` | 1 (shifts.list) | shifts | 1: `shifttool_args_test.c` |
| 399 | `person must be an integer from 1 to 4294967295` | 2 (people.remove, people.update) | people | 1: `peopletool_args_test.c` |
| 400 | `person: give a person id or email from people.` | 0  | labour | 1: `labourtool_args_test.c` |
| 401 | `person: no person with the email <email>` | 1 (shifts.list) | shifts | 2: `shifttool_args_test.c` |
| 402 | `person: required.` | 1 (labour.set_contract) | - | 1: `labourtool_args_test.c` |
| 403 | `phone: at most 32 bytes` | 1 (reservations.book) | - | 1: `resvtool_args_test.c` |
| 404 | `pieces: give an object from denomination (500, 200, 100, 50, 20, 10, 5, 2, 1) to a whole number of pieces from 0 to 9999.` | 1 (cash.count) | - | 1: `ledgertool_args_test.c` |
| 405 | `pos_register: give a whole number from 1 to 65535.` | 1 (monthend.set_device) | - | 1: `closetool_args_test.c` |
| 406 | `pos_register: not with mirror none.` | 1 (monthend.set_device) | - | 1: `closetool_args_test.c` |
| 407 | `pos_register: required with mirror pos.` | 1 (monthend.set_device) | - | 1: `closetool_args_test.c` |
| 408 | `position <n> does not exist.` | 0  | shifts | none found |
| 409 | `position must be a position name; list_positions shows them` | 0  | shifts | 1: `shifttool_args_test.c` |
| 410 | `position: give a position name from shifts list_positions.` | 0  | labour | 1: `labourtool_args_test.c` |
| 411 | `position: required.` | 1 (labour.set_role) | - | 1: `labourtool_args_test.c` |
| 412 | `price_cents must be whole cents from 0 to 100000, for example 650 for 6.50 EUR` | 0  | pos | 2: `postool_args_test.c` |
| 413 | `price_eur must be euro with at most two decimals, from 0 to 1000, for example 6.50` | 0  | pos | 1: `postool_price_test.c` |
| 414 | `product_id is required` | 3 (pos.remove_product, pos.restore_product, pos.update_product) | - | 1: `postool_args_test.c` |
| 415 | `product_id must be an id from list_products, for example 17 or new-231` | 0  | pos | 1: `postool_args_test.c` |
| 416 | `R-<duplicate_of> is itself a duplicate of R-<n>; name R-<n> as duplicate_of instead.` | 0  | feedback | 1: `reqtool_status_test.c` |
| 417 | `R-<id> is <status>; it can be edited or withdrawn only while it is open.` | 0  | feedback | 2: `reqtool_status_test.c` |
| 418 | `R-<id> is already <status>.` | 0  | feedback | 1: `reqtool_status_test.c` |
| 419 | `R-<id> was withdrawn by its author, <author name>; only the author can reopen it.` | 0  | feedback | 1: `reqtool_status_test.c` |
| 420 | `reason: 1 to 128 bytes` | 1 (reservations.cancel) | - | 1: `resvtool_args_test.c` |
| 421 | `reason: give 1 to 140 bytes of text without line breaks (about 70 Cyrillic or 140 Latin letters).` | 1 (bank.request_payment) | - | 1: `banktool_args_test.c` |
| 422 | `reason: give 1 to 160 bytes of text without line breaks.` | 2 (invoices.mark_not_invoice, invoices.submit_reading) | - | 1: `invtool_args_test.c` |
| 423 | `reason: give 1 to 52 bytes of text without line breaks (about 26 Cyrillic or 52 Latin letters).` | 1 (cash.void) | - | 1: `ledgertool_args_test.c` |
| 424 | `reason: give 1 to 56 bytes of text without line breaks.` | 1 (monthend.reopen) | - | 1: `closetool_args_test.c` |
| 425 | `reason: give fee, card_income, salary, contributions, owner, own_transfer, refund, undocumented, other, vat, other_tax or count_difference.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 426 | `reason: required unless outcome is read.` | 1 (invoices.submit_reading) | - | 1: `invtool_args_test.c` |
| 427 | `reason: required.` | 4 (bank.request_payment, cash.void, invoices.mark_not_invoice, monthend.reopen) | - | 4: `banktool_args_test.c` |
| 428 | `reference_months: give 0 for owner or civil.` | 1 (labour.set_contract) | - | 1: `labourtool_args_test.c` |
| 429 | `reference_months: give 0 to 4.` | 1 (labour.set_contract) | - | 1: `labourtool_args_test.c` |
| 430 | `Refused: ... still holds <n> product(s). Move them to another category with update_product, then ...` | 1 (pos.remove_category) | - | none found |
| 431 | `Refused: <label> is already used by account <n>; nothing changed.` | 1 (books.set_account) | - | 1: `booktool_args_test.c` |
| 432 | `Refused: <label> is already used by device <n>; nothing changed.` | 1 (monthend.set_device) | - | 1: `closetool_devices_test.c` |
| 433 | `Refused: <label> is mirrored through the POS; its reports are printed, not summed. Nothing changed.` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_devices_test.c` |
| 434 | `Refused: <label> is still waiting to be added to the POS and cannot be withdrawn now; once it is on the POS, a person can delete it in the POS back office (Стоки, Артикулни групи).<line>` | 1 (pos.remove_category) | - | none found |
| 435 | `Refused: <line n\|statement n> is already voided; nothing changed.` | 1 (books.void) | - | 1: `booktool_unmatch_void_test.c` |
| 436 | `Refused: <person> already has contract <n> on <date>; end it first. Nothing changed.` | 1 (labour.set_contract) | - | 1: `labourtool_contract_test.c` |
| 437 | `Refused: <what> is not valid (reason <n>); nothing changed.` | 0  | invoices | 4: `invtool_correct_test.c` |
| 438 | `Refused: <who> is already on <position> <slot> of this event.` | 1 (shifts.assign) | - | 2: `shifttool_assign_test.c` |
| 439 | `Refused: <words>` | 0  | books, labour, monthend | 18: `booktool_account_test.c` |
| 440 | `Refused: <YYYY-MM> can be closed from <date>; nothing changed.` | 1 (monthend.close) | - | 1: `closetool_close_test.c` |
| 441 | `Refused: <YYYY-MM> has no planned shift of a declared person; nothing approved.` | 1 (labour.approve_schedule) | - | 1: `labourtool_schedule_test.c` |
| 442 | `Refused: <YYYY-MM> is already closed; nothing changed.` | 1 (monthend.close) | - | 1: `closetool_close_test.c` |
| 443 | `Refused: <YYYY-MM> is before the books; nothing changed.` | 1 (monthend.close) | - | 1: `closetool_close_test.c` |
| 444 | `Refused: <YYYY-MM> is closed; reopen it first. Nothing changed.` | 2 (books.apply_suggestions, books.unmatch) | - | 4: `booktool_match_test.c` |
| 445 | `Refused: <YYYY-MM> is not closed; close it first.` | 1 (monthend.export) | - | 2: `closetool_close_test.c` |
| 446 | `Refused: <YYYY-MM> is not closed; nothing changed.` | 1 (monthend.reopen) | - | 1: `closetool_close_test.c` |
| 447 | `Refused: <YYYY-MM> is not ready: <items>. Nothing changed.` | 1 (monthend.close) | - | 2: `closetool_close_test.c` |
| 448 | `Refused: a balance is above 100000000 in size; nothing changed.` | 1 (books.submit_statement) | - | 1: `booktool_statement_test.c` |
| 449 | `Refused: a person already corrected or marked invoice <n>; a reading is no longer taken. Nothing changed.` | 1 (invoices.submit_reading) | - | 1: `invtool_reading_test.c` |
| 450 | `Refused: account <n> is not known; nothing changed.` | 1 (books.set_account) | - | 1: `booktool_account_test.c` |
| 451 | `Refused: an entry for night <date> would come before count <n> of <date> and change its difference; give before_count true if that is intended. Nothing changed.` | 0  | cash | 2: `ledgertool_entry_test.c` |
| 452 | `Refused: an opening balance can only be the first line of an empty cash ledger. Nothing changed.` | 0  | cash | 1: `ledgertool_entry_test.c` |
| 453 | `Refused: arrival must be between 00:00 and 23:59.` | 1 (reservations.update) | reservations | 2: `resvtool_book_test.c` |
| 454 | `Refused: beneficiary <account> is no longer saved in the Viva app; nothing changed.` | 1 (bank.request_payment) | - | 1: `banktool_request_test.c` |
| 455 | `Refused: cash entry <e> is voided or is not cash taken out; nothing changed.` | 1 (invoices.link_payment) | - | 1: `invtool_link_test.c` |
| 456 | `Refused: category <id> is gone from the POS.` | 1 (pos.remove_category) | - | 1: `postool_category_refusal_test.c` |
| 457 | `Refused: closed_date is before opened_date; nothing changed.` | 1 (books.set_account) | - | 1: `booktool_account_test.c` |
| 458 | `Refused: entry <n> is already voided (by <person> <time>: <reason>); nothing changed.` | 1 (cash.void) | - | 1: `ledgertool_void_test.c` |
| 459 | `Refused: entry <n> is not voided; void it first with void_cash_entry. Nothing changed.` | 0  | cash | 1: `ledgertool_entry_test.c` |
| 460 | `Refused: entry <n> lies before count <c> of <date>; voiding it changes that count's difference. Give before_count true if that is intended. Nothing changed.` | 1 (cash.void) | - | 1: `ledgertool_void_test.c` |
| 461 | `Refused: entry <n> was already replaced by entry <m>. Nothing changed.` | 0  | cash | 1: `ledgertool_entry_test.c` |
| 462 | `Refused: invoice <n> has a payment link (<pay>); unlink it first. Nothing changed.` | 1 (invoices.mark_not_invoice) | - | 1: `invtool_link_test.c` |
| 463 | `Refused: invoice <n> has no payment link; nothing changed.` | 1 (invoices.unlink_payment) | - | 1: `invtool_link_test.c` |
| 464 | `Refused: invoice <n> has no valid IBAN; correct it with correct_invoice first. Nothing changed.` | 1 (bank.request_payment) | - | 1: `banktool_request_test.c` |
| 465 | `Refused: invoice <n> is already <pay>; unlink it first with unlink_invoice_payment. Nothing changed.` | 1 (invoices.link_payment) | - | 1: `invtool_link_test.c` |
| 466 | `Refused: invoice <n> is already in payment request <r>; nothing changed.` | 1 (bank.request_payment) | - | 1: `banktool_request_test.c` |
| 467 | `Refused: invoice <n> is already marked not an invoice (by <person> <time>: <note>); nothing changed.` | 1 (invoices.mark_not_invoice) | - | 1: `invtool_link_test.c` |
| 468 | `Refused: invoice <n> is already paid; nothing changed.` | 1 (bank.request_payment) | - | 1: `banktool_request_test.c` |
| 469 | `Refused: invoice <n> is in payment request <r> (<status>); its supplier EIK, IBAN, gross, currency and kind cannot change while it stands. Nothing changed.` | 1 (invoices.correct) | - | 1: `invtool_correct_test.c` |
| 470 | `Refused: invoice <n> is in payment request <r>, which is <status>; cancel the request in the bank tools first. Nothing changed.` | 1 (invoices.unlink_payment) | - | 1: `invtool_link_test.c` |
| 471 | `Refused: invoice <n> is not a read invoice that can be paid (<state words or "a credit note">); nothing changed.` | 1 (invoices.link_payment) | - | 1: `invtool_link_test.c` |
| 472 | `Refused: invoice <n> is not a read invoice that can be paid (not read yet, not an invoice, or a credit note); nothing changed.` | 1 (bank.request_payment) | - | 1: `banktool_request_test.c` |
| 473 | `Refused: invoice <n> names IBAN <x>, not <iban>; nothing changed.` | 1 (bank.request_payment) | - | 1: `banktool_request_test.c` |
| 474 | `Refused: invoice <n> was already read (<state>); a different reading cannot replace it. A person can correct it with correct_invoice. Nothing changed.` | 1 (invoices.submit_reading) | - | 1: `invtool_reading_test.c` |
| 475 | `Refused: kind, currency and IBAN cannot change; add a new account instead; nothing changed.` | 1 (books.set_account) | - | none found |
| 476 | `Refused: line <l> is in match <m>; dissolve it with unmatch first. Nothing changed.` | 1 (books.void) | - | 1: `booktool_unmatch_void_test.c` |
| 477 | `Refused: match <n> is already dissolved; nothing changed.` | 1 (books.unmatch) | - | 1: `booktool_unmatch_void_test.c` |
| 478 | `Refused: night <date> has only imported night totals (bar and door), no cash ...` | 1 (cash.book_till) | - | 1: `ledgertool_till_test.c` |
| 479 | `Refused: no outside systems are connected.` | 1 (sync.run) | - | 1: `synctool_now_test.c` |
| 480 | `Refused: no room left for texts.` | 0  | reservations | none found |
| 481 | `Refused: no such reservation.` | 0  | reservations | none found |
| 482 | `Refused: party size must be 2 to 6.` | 2 (reservations.book, reservations.update) | reservations | 2: `resvtool_book_test.c` |
| 483 | `Refused: person <person> is removed and cannot be changed.` | 1 (people.update) | - | none found |
| 484 | `Refused: reason <reason> needs night; nothing changed.` | 1 (books.match) | - | 1: `booktool_match_test.c` |
| 485 | `Refused: request <n> is already cancelled; nothing changed.` | 1 (bank.mark_paid) | - | 1: `banktool_close_test.c` |
| 486 | `Refused: request <n> is already paid on <date>; nothing changed.` | 1 (bank.mark_paid) | - | 1: `banktool_close_test.c` |
| 487 | `Refused: serial <serial> is device <n> on those days; set to_date on device <n> first. Nothing changed.` | 1 (monthend.set_device) | - | 1: `closetool_devices_test.c` |
| 488 | `Refused: serial, fiscal memory, vendor, mirror and register cannot change; add the device again from the first of a month. Nothing changed.` | 1 (monthend.set_device) | - | 1: `closetool_devices_test.c` |
| 489 | `Refused: table <table> is taken at this event.` | 0  | reservations | 3: `resvtool_book_test.c` |
| 490 | `Refused: the <guest name\|phone\|email\|notes\|reason> could not be stored (code <n>); the change will not be sent.` | 0  | reservations | 1: `resvtool_submit_test.c` |
| 491 | `Refused: the account or statement is not known; nothing changed.` | 1 (books.submit_statement) | - | 1: `booktool_statement_test.c` |
| 492 | `Refused: the cash ledger already has lines for a later night (up to <date>); a count can only go at the end. Nothing changed.` | 1 (cash.count) | - | 1: `ledgertool_count_test.c` |
| 493 | `Refused: the cash ledger is full (6144 entries); nothing changed.` | 0  | cash | 2: `ledgertool_entry_test.c` |
| 494 | `Refused: the cash ledger's text space is full; give a shorter note or counterparty. Nothing changed.` | 0  | cash | 1: `ledgertool_fake_test.c` |
| 495 | `Refused: the cash ledger's text space is full; give a shorter reason. Nothing changed.` | 1 (cash.void) | - | 1: `ledgertool_fake_test.c` |
| 496 | `Refused: the change is not valid (code <n>).` | 0  | reservations | none found |
| 497 | `Refused: the change is not valid (reason <n>); nothing changed.` | 2 (bank.mark_paid, notifications.mark_done) | - | 2: `banktool_close_test.c` |
| 498 | `Refused: the change was not understood.` | 1 (people.add) | - | none found |
| 499 | `Refused: the checklist could not be computed.` | 2 (monthend.close, monthend.status) | - | none found |
| 500 | `Refused: the count is not valid (reason <n>); nothing changed.` | 1 (cash.count) | - | 1: `ledgertool_fake_test.c` |
| 501 | `Refused: the days are not valid (to_date before from_date, or more than 400 days); nothing changed.` | 1 (books.submit_statement) | - | 1: `booktool_statement_test.c` |
| 502 | `Refused: the difference (<x>) is larger than one entry may be (<20000.00>); record the count with book_difference false. Nothing changed.` | 1 (cash.count) | - | 1: `ledgertool_count_test.c` |
| 503 | `Refused: the email <email> already belongs to person <holder>.` | 1 (people.add) | - | 3: `peopletool_add_test.c` |
| 504 | `Refused: the email is not valid.` | 1 (people.add) | - | none found |
| 505 | `Refused: the entry is not valid (reason <n>); nothing changed.` | 0  | cash | 1: `ledgertool_fake_test.c` |
| 506 | `Refused: the event has ended.` | 0  | reservations | 1: `resvtool_book_test.c` |
| 507 | `Refused: the event is not in the calendar.` | 0  | reservations | 1: `resvtool_update_test.c` |
| 508 | `Refused: the figures could not be computed.` | 1 (monthend.pnl) | - | none found |
| 509 | `Refused: the figures could not be computed; nothing changed.` | 1 (monthend.close) | - | none found |
| 510 | `Refused: the forecast is not valid (reason <n>); nothing changed.` | 1 (money.set_forecast) | - | 1: `moneytool_set_test.c` |
| 511 | `Refused: the forecast table is full (<FORECAST_NIGHTS_CAP> nights); nothing changed.` | 1 (money.set_forecast) | - | 1: `moneytool_set_test.c` |
| 512 | `Refused: the invoice list is full (8192 files); nothing changed.` | 1 (invoices.submit_file) | - | 1: `invtool_file_test.c` |
| 513 | `Refused: the invoice text space is full; nothing changed.` | 0  | invoices | 4: `invtool_correct_test.c` |
| 514 | `Refused: the list of payment requests is full (2048); nothing changed.` | 1 (bank.request_payment) | - | 1: `banktool_request_test.c` |
| 515 | `Refused: the list of people is full (128 people, removed ones included).` | 1 (people.add) | - | none found |
| 516 | `Refused: the list of voided entries is full (512); nothing changed.` | 1 (cash.void) | - | 1: `ledgertool_void_test.c` |
| 517 | `Refused: the match does not balance: money <m>, explained <e>, difference <d>. Give amounts, add a reason, or add the missing item. Nothing changed.` | 1 (books.match) | - | 1: `booktool_match_test.c` |
| 518 | `Refused: the name is not valid.` | 1 (people.add) | - | none found |
| 519 | `Refused: the note store is full (512 notes); clear notes with an empty note.` | 0  | shifts | 1: `shifttool_capacity_test.c` |
| 520 | `Refused: the person of a contract cannot change; add a new contract. Nothing changed.` | 1 (labour.set_contract) | - | 1: `labourtool_contract_test.c` |
| 521 | `Refused: the POS cash of night <date> (<x>) is more than one entry may hold (<20000.00>); add it with add_cash_entry in parts. Nothing changed.` | 1 (cash.book_till) | - | 1: `ledgertool_till_test.c` |
| 522 | `Refused: the POS does not let this server delete categories; <label> holds no products, so a person can delete it ...` | 1 (pos.remove_category) | - | none found |
| 523 | `Refused: the request is not valid (reason <n>); nothing changed.` | 1 (bank.request_payment) | - | 1: `banktool_request_test.c` |
| 524 | `Refused: the reservation is cancelled.` | 0  | reservations | 1: `resvtool_cancel_test.c` |
| 525 | `Refused: the reservation is not booked.` | 0  | reservations | 1: `resvtool_cancel_test.c` |
| 526 | `Refused: the reservation is not cancelled.` | 0  | reservations | 1: `resvtool_cancel_test.c` |
| 527 | `Refused: the reservation store is full.` | 0  | reservations | none found |
| 528 | `Refused: the schedule of <YYYY-MM> breaks <n> rule(s); nothing approved.` | 1 (labour.approve_schedule) | - | none found |
| 529 | `Refused: the stored forecast of <date> was made later (<local time>) than this call; nothing changed.` | 1 (money.set_forecast) | - | 1: `moneytool_set_test.c` |
| 530 | `Refused: the table id is not valid.` | 0  | reservations | 1: `resvtool_update_test.c` |
| 531 | `Refused: the till cash of night <date> is already booked as entry <n> (in <x>); void that entry first to book it again. Nothing changed.` | 1 (cash.book_till) | - | 1: `ledgertool_till_test.c` |
| 532 | `Refused: the void is not valid (reason <n>); nothing changed.` | 1 (cash.void) | - | 1: `ledgertool_fake_test.c` |
| 533 | `Refused: there is no person <person>.` | 2 (people.remove, people.update) | - | 3: `peopletool_remove_test.c` |
| 534 | `Refused: there is no room left for notes (<free> bytes free); mark it done without a note or with a shorter one. Nothing changed.` | 1 (notifications.mark_done) | - | 1: `alerttool_mark_test.c` |
| 535 | `Refused: to_date is before from_date; nothing changed.` | 1 (monthend.set_device) | - | 1: `closetool_devices_test.c` |
| 536 | `Refused: too many changes are waiting for the website.` | 0  | reservations | 1: `resvtool_update_test.c` |
| 537 | `Refused: you are not signed in as a person; nothing was changed.` | 0  | feedback | 2: `reqtool_args_test.c` |
| 538 | `register: give door, bar or other.` | 1 (monthend.set_device) | - | 1: `closetool_args_test.c` |
| 539 | `replaces_entry_id: give a whole number from 1 to 6144.` | 1 (cash.add) | - | 1: `ledgertool_args_test.c` |
| 540 | `replaces_entry_id: no entry <n> in the cash ledger.` | 1 (cash.add) | - | 1: `ledgertool_args_test.c` |
| 541 | `request_id: give a whole number from 1 to 2048.` | 1 (bank.mark_paid) | bank | 1: `banktool_args_test.c` |
| 542 | `request_id: no request <n>.` | 1 (bank.mark_paid) | bank | 1: `banktool_args_test.c` |
| 543 | `request_id: required.` | 1 (bank.mark_paid) | bank | 1: `banktool_args_test.c` |
| 544 | `request_ids: give at most 4 different ids.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 545 | `request_ids: no request <n>.` | 1 (books.match) | - | 1: `booktool_match_args_test.c` |
| 546 | `reservation_id: expected a UUID such as 2b7e1516-28ae-4d2a-9f15-88094f3c4a01` | 1 (reservations.get) | - | 1: `resvtool_args_test.c` |
| 547 | `reservation_id: no reservation with this id` | 1 (reservations.get) | reservations | 1: `resvtool_args_test.c` |
| 548 | `review: give at most 5 different figure names of a <payments\|vat> report.` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_args_test.c` |
| 549 | `role: give bar, door or none.` | 1 (labour.set_role) | - | 1: `labourtool_args_test.c` |
| 550 | `role: required.` | 1 (labour.set_role) | - | 1: `labourtool_args_test.c` |
| 551 | `search must be 1 to 56 bytes of text` | 1 (pos.list_products) | pos | 1: `postool_args_test.c` |
| 552 | `serial: give 1 to 16 letters and digits.` | 1 (monthend.set_device) | - | 1: `closetool_args_test.c` |
| 553 | `series_id must be a string` | 1 (calendar.find) | - | 1: `caltool_find_args_test.c` |
| 554 | `series_id must be a UUID` | 1 (shifts.list_defaults) | shifts | 1: `shifttool_args_test.c` |
| 555 | `Set; it replaces the forecast made ... (expected <x> EUR).` | 1 (money.set_forecast) | - | 1: `moneytool_set_test.c` |
| 556 | `shifts must be a list of at most 12 lines` | 1 (shifts.set_defaults) | - | 1: `shifttool_args_test.c` |
| 557 | `shifts: at most 12 shifts in all` | 1 (shifts.set_defaults) | - | 1: `shifttool_args_test.c` |
| 558 | `shifts[<i>] must be an object with position, count, start_offset_min and end_offset_min` | 1 (shifts.set_defaults) | - | 1: `shifttool_args_test.c` |
| 559 | `shifts[<i>].count must be an integer from 1 to 12` | 1 (shifts.set_defaults) | - | 1: `shifttool_args_test.c` |
| 560 | `shifts[<i>].end_offset_min must be minutes from -1440 to 1440` | 1 (shifts.set_defaults) | - | 1: `shifttool_args_test.c` |
| 561 | `shifts[<i>].position: unknown position <name>` | 1 (shifts.set_defaults) | - | 1: `shifttool_args_test.c` |
| 562 | `shifts[<i>].start_offset_min must be minutes from -1440 to 1440` | 1 (shifts.set_defaults) | - | 1: `shifttool_args_test.c` |
| 563 | `size_bytes: give a whole number from 1 to 4294967295.` | 1 (invoices.submit_file) | - | 1: `invtool_args_test.c` |
| 564 | `size_bytes: required.` | 1 (invoices.submit_file) | - | 1: `invtool_args_test.c` |
| 565 | `slot must be an integer from 1 to 255` | 1 (shifts.assign) | shifts | 1: `shifttool_args_test.c` |
| 566 | `source: give bank or cash.` | 0  | books | 1: `booktool_match_args_test.c` |
| 567 | `source: give printed or zsum.` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_args_test.c` |
| 568 | `start_date: required.` | 1 (labour.set_contract) | - | 1: `labourtool_args_test.c` |
| 569 | `start_time must be a local time HH:MM` | 1 (shifts.assign) | - | 1: `shifttool_args_test.c` |
| 570 | `start_time must lie within a day of the event` | 1 (shifts.assign) | - | none found |
| 571 | `statement <n> differs; only file_id can be set` | 0  | books | 1: `booktool_statement_test.c` |
| 572 | `statement <n> is already voided` | 0  | books | 1: `booktool_unmatch_void_test.c` |
| 573 | `statement <n> is voided` | 0  | books | 1: `booktool_lines_test.c` |
| 574 | `statement_id: give a whole number from 1 to 1024.` | 1 (books.void) | books | 2: `booktool_args_test.c` |
| 575 | `statement_id: give only account and file_id with statement_id.` | 1 (books.submit_statement) | - | 1: `booktool_args_test.c` |
| 576 | `statement_id: no statement <n>.` | 2 (books.submit_statement, books.void) | books | 2: `booktool_args_test.c` |
| 577 | `status is required` | 1 (feedback.set_status) | - | 1: `reqtool_args_test.c` |
| 578 | `status must be one of idea, reported, accepted, confirmed, planned, in_progress, implemented, fixed, declined, duplicate` | 1 (feedback.set_status) | - | 1: `reqtool_args_test.c` |
| 579 | `status must be open or one of idea, reported, accepted, confirmed, planned, in_progress, implemented, fixed, declined, duplicate, withdrawn` | 1 (feedback.list) | - | 1: `reqtool_args_test.c` |
| 580 | `status withdrawn is set with withdraw_request` | 1 (feedback.set_status) | - | 1: `reqtool_args_test.c` |
| 581 | `status: give open, done or all.` | 1 (notifications.list) | - | 1: `alerttool_args_test.c` |
| 582 | `status: give open, paid, cancelled or all.` | 1 (bank.list_requests) | - | 1: `banktool_args_test.c` |
| 583 | `status: give unmatched, matched or all.` | 0  | books | 1: `booktool_match_args_test.c` |
| 584 | `status: give unpaid, paid, all or problems.` | 1 (invoices.list) | - | 1: `invtool_args_test.c` |
| 585 | `supplier: give 1 to 120 bytes: the EIK, or part of the name.` | 1 (invoices.list) | - | 1: `invtool_args_test.c` |
| 586 | `table: 1 to 16 bytes` | 2 (reservations.book, reservations.update) | - | 1: `resvtool_args_test.c` |
| 587 | `tax_group must be a positive integer` | 1 (pos.add_product) | pos | 1: `postool_args_test.c` |
| 588 | `text is required` | 1 (feedback.comment) | - | 1: `reqtool_args_test.c` |
| 589 | `text is too long: ...` | 1 (feedback.comment) | - | 1: `reqtool_write_test.c` |
| 590 | `text may contain line breaks and tabs but no other control characters` | 1 (feedback.comment) | - | 1: `reqtool_args_test.c` |
| 591 | `text must be a string` | 1 (feedback.comment) | - | none found |
| 592 | `text must not be empty` | 1 (feedback.comment) | - | 1: `reqtool_args_test.c` |
| 593 | `the <...> could not be stored; the change will not be sent.` | 0  | reservations | 1: `resvtool_submit_test.c` |
| 594 | `the <account\|statement\|line\|text> is not valid (a field outside its limits)` | 0  | books | 2: `booktool_account_test.c` |
| 595 | `the <contract\|role\|schedule> is not valid (a field outside its limits)` | 0  | labour | 2: `labourtool_contract_test.c` |
| 596 | `the account, statement or line is not known` | 0  | books | none found |
| 597 | `the bank books are not available.` | 0  | books | 1: `booktool_table_test.c` |
| 598 | `the bank tools are not available.` | 0  | bank | 1: `banktool_args_test.c` |
| 599 | `the calendar is not available` | 3 (calendar.find, calendar.series, calendar.upcoming) | - | 2: `caltool_args_test.c` |
| 600 | `the cash ledger is not available.` | 0  | cash | 1: `ledgertool_args_test.c` |
| 601 | `the catalog could not record the request` | 0  | pos | 2: `postool_category_refusal_test.c` |
| 602 | `the catalog did not accept the request (reason <n>).` | 0  | pos | 2: `postool_category_refusal_test.c` |
| 603 | `the catalog did not answer the request` | 0  | pos | 2: `postool_category_refusal_test.c` |
| 604 | `the catalog is not available` | 0  | pos | 1: `postool_table_test.c` |
| 605 | `the change could not be recorded` | 1 (people.add) | reservations, shifts | 3: `peopletool_args_test.c` |
| 606 | `the change is not valid (reason <n>)` | 0  | books, labour | 2: `booktool_account_test.c` |
| 607 | `the dates are not valid (end_date before start_date, or a day outside its range)` | 0  | labour | 2: `labourtool_contract_test.c` |
| 608 | `the event has no series` | 1 (shifts.list_defaults) | - | 2: `shifttool_args_test.c` |
| 609 | `the event is not in the calendar.` | 0  | shifts | 1: `shifttool_assign_test.c` |
| 610 | `the labour tools are not available.` | 0  | labour | 1: `labourtool_table_test.c` |
| 611 | `the list of accounts is full (16)` | 0  | books | 1: `booktool_account_test.c` |
| 612 | `the list of bank lines is full (16384)` | 0  | books | 1: `booktool_lines_test.c` |
| 613 | `the list of contracts is full (64)` | 0  | labour | 1: `labourtool_contract_test.c` |
| 614 | `the list of people is not available` | 0  | people | 1: `peopletool_args_test.c` |
| 615 | `the list of requests is full (1024 requests); nothing was added. Tell the operator.` | 0  | feedback | 1: `reqtool_create_test.c` |
| 616 | `the list of statements is full (1024)` | 0  | books | 1: `booktool_statement_test.c` |
| 617 | `the money data is not available.` | 0  | money | 1: `moneytool_args_test.c` |
| 618 | `the month-end tools are not available.` | 0  | monthend | 2: `closetool_status_test.c` |
| 619 | `the name is not valid text.` | 0  | pos | 2: `postool_category_refusal_test.c` |
| 620 | `the note store is full (512 notes); clear notes with an empty note.` | 0  | shifts | 1: `shifttool_capacity_test.c` |
| 621 | `the order must be a whole number from 0 to 9999.` | 0  | pos | 1: `postool_category_refusal_test.c` |
| 622 | `the person, contract or position is not known` | 0  | labour | 2: `labourtool_contract_test.c` |
| 623 | `the POS name of category <id> is longer than 56 bytes and a change sent from here would cut it; give a new name as well, or change it in the POS back office.` | 0  | pos | 1: `postool_category_refusal_test.c` |
| 624 | `the price must be from <0 amount> to <max price>.` | 0  | pos | 1: `postool_refusal_test.c` |
| 625 | `the product is not on the POS and cannot be changed here.` | 0  | pos | none found |
| 626 | `the range is at most 62 nights` | 1 (calendar.find) | - | 1: `caltool_find_args_test.c` |
| 627 | `the reservations are not available` | 0  | reservations | 1: `resvtool_args_test.c` |
| 628 | `the schedule store is full (240 approvals, 8192 rows)` | 0  | labour | 1: `labourtool_schedule_test.c` |
| 629 | `the series is not in the calendar.` | 0  | shifts | 1: `shifttool_defaults_test.c` |
| 630 | `the server could not store the change; nothing was changed` | 0  | feedback | 3: `reqtool_create_test.c` |
| 631 | `the server refused the command (reason <n>); nothing was changed. This is a fault of the server: report it with report_bug.` | 0  | feedback | 1: `reqtool_status_test.c` |
| 632 | `the shift must end after it starts and lie within a day of the event.` | 0  | shifts | 1: `shifttool_assign_test.c` |
| 633 | `the shift store is full (704 events).` | 0  | shifts | 1: `shifttool_capacity_test.c` |
| 634 | `the staff data is not available` | 0  | shifts | 1: `shifttool_args_test.c` |
| 635 | `the text is already complete with other content` | 0  | books | none found |
| 636 | `the text is not allowed.` | 0  | shifts | none found |
| 637 | `the text store of the bank books is full` | 0  | books | 1: `booktool_lines_test.c` |
| 638 | `there is no room for more comments (4096 in all); the comment was not added. Tell the operator.` | 0  | feedback | 1: `reqtool_write_test.c` |
| 639 | `there is no room for more status changes and edits (4096 in all); nothing was changed. Tell the operator.` | 0  | feedback | 2: `reqtool_status_test.c` |
| 640 | `this event has 16 shifts already.` | 0  | shifts | 1: `shifttool_add_test.c` |
| 641 | `this event has no <position> <slot>.` | 0  | shifts | 3: `shifttool_add_test.c` |
| 642 | `till: give door or bar.` | 0  | cash | 1: `ledgertool_args_test.c` |
| 643 | `till: only an income entry comes from a till.` | 1 (cash.add) | - | 2: `ledgertool_args_test.c` |
| 644 | `title is required` | 2 (feedback.report, feedback.request) | - | 1: `reqtool_args_test.c` |
| 645 | `title is too long: ...` | 2 (feedback.report, feedback.request) | - | 2: `reqtool_create_test.c` |
| 646 | `title must be a string` | 2 (feedback.report, feedback.request) | - | 1: `reqtool_args_test.c` |
| 647 | `title must be one line without control characters` | 2 (feedback.report, feedback.request) | - | 1: `reqtool_args_test.c` |
| 648 | `title must not be empty` | 2 (feedback.report, feedback.request) | - | 1: `reqtool_args_test.c` |
| 649 | `to_date must be a date as YYYY-MM-DD` | 1 (calendar.find) | - | 1: `caltool_find_args_test.c` |
| 650 | `to_date must be a date YYYY-MM-DD` | 1 (shifts.list) | - | 1: `shifttool_args_test.c` |
| 651 | `to_date must not be before from_date` | 2 (calendar.find, shifts.list) | - | 2: `caltool_find_args_test.c` |
| 652 | `to_date: give a date as ...` | 2 (bank.card_income, notifications.list) | - | 1: `alerttool_args_test.c` |
| 653 | `to_date: give a night as ...` | 1 (money.list) | - | none found |
| 654 | `to_date: give at most 31 nights from from_date.` | 1 (labour.coverage) | - | 1: `labourtool_args_test.c` |
| 655 | `to_date: give at most 400 days from from_date.` | 1 (books.submit_statement) | - | 1: `booktool_args_test.c` |
| 656 | `to_date: give at most 62 days from from_date.` | 0  | books | 1: `booktool_match_args_test.c` |
| 657 | `to_date: give at most 62 nights from from_date.` | 1 (bank.card_income) | - | 1: `banktool_args_test.c` |
| 658 | `to_date: must not be before from_date.` | 7 (bank.card_income, bank.wallet, books.submit_statement, invoices.list, +3) | books, cash | 8: `banktool_args_test.c` |
| 659 | `to_date: required with from_date.` | 1 (labour.coverage) | books | 2: `booktool_match_args_test.c` |
| 660 | `to_date: required.` | 2 (cash.summary, money.list) | - | 2: `ledgertool_args_test.c` |
| 661 | `to_month: give a month as YYYY-MM.` | 1 (labour.report) | - | 1: `labourtool_args_test.c` |
| 662 | `to_month: give at most four months from month.` | 1 (labour.report) | - | 1: `labourtool_args_test.c` |
| 663 | `to_month: must not be before month.` | 1 (labour.report) | - | 1: `labourtool_args_test.c` |
| 664 | `total: <total> does not match the pieces and coins, which make <sum>.` | 1 (cash.count) | - | 1: `ledgertool_args_test.c` |
| 665 | `total: give euro as ...` | 1 (cash.count) | - | 2: `ledgertool_amount_test.c` |
| 666 | `unit must be a positive integer` | 1 (pos.add_product) | pos | 1: `postool_args_test.c` |
| 667 | `unknown argument <key>` | 1 (reservations.get) | reservations | 1: `resvtool_args_test.c` |
| 668 | `unknown argument <key>; the arguments are <list>` | 0  | feedback | 1: `reqtool_args_test.c` |
| 669 | `unknown argument <key>; the arguments are <n1>, <n2>, ..., <nk>` | 0  | shifts | 1: `shifttool_args_test.c` |
| 670 | `unknown argument <key>; the arguments are offset` | 1 (shifts.mine) | - | 1: `shifttool_args_test.c` |
| 671 | `unknown argument <key>; the tool takes no arguments` | 1 (shifts.list_positions) | shifts | 1: `shifttool_args_test.c` |
| 672 | `unknown argument: <key>.` | 1 (labour.contracts) | bank, cash, invoices, labour, money, monthend, notifications | 7: `banktool_args_test.c` |
| 673 | `unknown argument: <prefix><key>.` | 0  | books | 2: `booktool_args_test.c` |
| 674 | `unknown argument; the argument is include_removed` | 1 (people.list) | - | 1: `peopletool_args_test.c` |
| 675 | `unknown argument; the argument is person` | 1 (people.remove) | - | 1: `peopletool_args_test.c` |
| 676 | `unknown argument; the arguments are <a>, <b> and <c>` | 0  | pos | 2: `postool_args_test.c` |
| 677 | `unknown argument; the arguments are date, from_date, to_date, brand, series_id and offset` | 1 (calendar.find) | - | 1: `caltool_find_args_test.c` |
| 678 | `unknown argument; the arguments are limit and brand` | 1 (calendar.upcoming) | - | 1: `caltool_args_test.c` |
| 679 | `unknown argument; the arguments are name and email` | 1 (people.add) | - | 1: `peopletool_args_test.c` |
| 680 | `unknown argument; the arguments are person, name and email` | 1 (people.update) | - | 1: `peopletool_args_test.c` |
| 681 | `unknown argument; the arguments are product_id` | 2 (pos.remove_product, pos.restore_product) | pos | 1: `postool_args_test.c` |
| 682 | `unknown argument; this tool takes no arguments` | 1 (pos.list_categories) | pos | 1: `postool_args_test.c` |
| 683 | `unknown brand` | 2 (calendar.find, calendar.upcoming) | - | 2: `caltool_args_test.c` |
| 684 | `unknown category.` | 0  | pos | 2: `postool_category_refusal_test.c` |
| 685 | `unknown category; list_categories shows them` | 4 (pos.add_product, pos.list_products, pos.remove_category, pos.update_category) | pos | 3: `postool_args_test.c` |
| 686 | `unknown position <name>; list_positions shows them` | 0  | shifts | 1: `shifttool_args_test.c` |
| 687 | `unknown product.` | 0  | pos | 1: `postool_refusal_test.c` |
| 688 | `unknown product_id; list_products shows the ids` | 4 (pos.check_changes, pos.remove_product, pos.restore_product, pos.update_product) | pos | 2: `postool_args_test.c` |
| 689 | `unknown series` | 1 (calendar.find) | - | 1: `caltool_find_args_test.c` |
| 690 | `vendor: give datecs, daisy or other.` | 1 (monthend.set_device) | - | 1: `closetool_args_test.c` |
| 691 | `view: give accounting, real or both.` | 1 (monthend.pnl) | - | 1: `closetool_args_test.c` |
| 692 | `void_reason: give duplicate, wrong_import or other.` | 1 (books.void) | - | 1: `booktool_match_args_test.c` |
| 693 | `void_reason: required.` | 1 (books.void) | - | 1: `booktool_match_args_test.c` |
| 694 | `why: give 1 to 160 bytes of text without line breaks.` | 1 (books.unmatch) | - | 1: `booktool_match_args_test.c` |
| 695 | `why: required.` | 1 (books.unmatch) | - | 1: `booktool_match_args_test.c` |
| 696 | `you are not signed in as a person` | 1 (shifts.mine) | - | 1: `shifttool_person_test.c` |
| 697 | `z_count: give a whole number from 0 to 255.` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_args_test.c` |
| 698 | `z_count: give at most last_z - first_z + 1.` | 1 (monthend.submit_fiscal_report) | - | 1: `closetool_args_test.c` |

## 5. What a plain field table can and cannot express

A plain field table here is: per tool, one constant unknown-key text; per field, in table order: name, JSON type
(string, integer, number, boolean), required, trim, byte length min..max, numeric min..max, a choice list of exact
words, and constant error texts (missing, wrong type, out of range or not a choice). The first failing check
answers. Everything outside that is an extra rule, of these kinds:

| code | extra rule |
|---|---|
| U | the unknown-key text echoes the key (cut and escape rule per module, section 2), or the key walk is interleaved with value checks |
| F | a named format beyond type, length, range and choice (number in section 3.3) |
| T | an error text that contains the given value or a number computed from it |
| S | a state lookup: existence, name to id, or a bound taken from state |
| C | a clock bound or clock default |
| X | a cross-field rule: exactly one / at least one / not both / together / order of two dates / range length / sum / required-or-forbidden depending on another field's value / mode switch |
| O | an order a field-order table cannot give: a cross or presence rule before formats, a range checked after later fields, required-ness checked after all formats, a field checked first that is not first in the list |
| N | a nested value (array, array of records, map) with per-element texts |
| D | a default taken from another argument or from state |
| M | one field accepts two JSON types |
| I | a given argument silently ignored because of another |
| W | the value is rewritten beyond trimming (`\r` dropped, spaces removed, upper-cased, cut instead of refused, hashed) |

### 5.1 Actions a plain table expresses fully (4)

`people.list`, `people.remove`, `calendar.series` (no fields; the unknown text is `list_series takes no arguments`),
`pos.list_categories` (no fields; `unknown argument; this tool takes no arguments`).

### 5.2 Actions that need only named formats on top (2)

`people.add` (F17 name line, F18 email, email empty skips the check), `pos.add_category` (name: trimmed 1..56, no
control byte; order: 0..9999).

### 5.3 Actions that need only U, or U and named formats (8)

`sync.status` (U: any key answers `Bad argument <key>: get_sync_status takes no arguments.`), `invoices.list_files`
(U), `cash.balance` (U, F2), `books.accounts` (U, F3), `monthend.set_supplier_class` (U, F27), `labour.contracts`
(U), `labour.export` (U, F3), `labour.approve_schedule` (U, F3).

### 5.4 Actions that need more (85), with exactly what

| action | extra rules |
|---|---|
| people.update | X at least one of name/email (`give name, email or both`, after all three fields); F17, F18 |
| calendar.upcoming | S brand lookup (`unknown brand`, ASCII case-insensitive) |
| calendar.find | X+O presence rules before any format (`give either date or from_date and to_date, not both`; `give date, or from_date and to_date`; `from_date and to_date go together`); F1 dates; X `to_date must not be before from_date`; X range <= 62 nights; S brand; S series_id as UUID (F5) or name, with `more than one series has that name; give its id`; offset i64 >= 0 |
| sync.run | U with the key walk interleaved with the type check of `system` (source order decides which text wins); S choice from the connected adapters, ASCII case-insensitive; T `no outside system is named "<system>"; the names are <list from state>`; checks run after availability and after `Refused: no outside systems are connected.` |
| feedback.request, feedback.report | U (key echo with `...` and names list); F14 title / F15 body with order control, empty, length (length LAST, unlike the plain order); T too-long text with `<len>` and `<len-max>`; W `\r` dropped and not counted; S signed-in caller check last |
| feedback.list | U; F52 folded words with synonym pairs for status and kind; S `mine needs a signed-in person`; S offset bound = matching requests - 1 (T in text) |
| feedback.get | U; M id string or integer; F36; S existence with T `id: there is no request R-<id>`; S comments_from bound from the request's comment count |
| feedback.comment | U; M+F36+S id; F15 text with T too-long; W; S signed-in |
| feedback.edit | U; M+F36+S id; F14/F15; X at least one of title/body; W; S signed-in |
| feedback.withdraw | U; M+F36+S id; F14 note (may be empty); W; S signed-in |
| feedback.set_status | U; M+F36+S id; F52 status with `open` refused and `withdrawn` given its own text; X duplicate_of required iff status is duplicate, checked BEFORE duplicate_of's type (O); M+F36+S duplicate_of; X duplicate_of != id (T); F14 note; S signed-in |
| money.get | U; X+O exactly one of date/event_id before formats; F2; F5 + S event exists and its night is in 2000..2099 |
| money.list | U; F2 required dates; X order; X range <= 62 with T `the range holds <n> nights`; offset 0..62 |
| money.set_forecast | U; F8 euro amounts; X low <= expected, high >= expected, bar + door <= expected (sum) |
| notifications.list | U; F2; X `to_date: must not be before from_date.` |
| notifications.mark_done | U; S existence `notification_id: no notification <n>.` (T); F13 note |
| pos.list_products | S category lookup (F38, fold), done after all other fields (O) |
| pos.add_product | M+F12 price_eur; X exactly one of price_eur/price_cents (two texts: not both, neither) after all fields; S category after the price rule (O) |
| pos.update_product | M+F37+S product_id; X not both prices; X at least one of name/category/price; O order: not-both, at-least-one, product lookup, category lookup |
| pos.remove_product, pos.restore_product | M+F37+S product_id |
| pos.check_changes | M+F37+S product_id; I offset ignored when product_id is given |
| pos.update_category | S category (F38); X at least one of name/order, checked BEFORE the lookup (O) |
| pos.remove_category | S category; the whole answer is decided from state in the tool |
| reservations.list | U (`...`, control as space, `-` for empty); F5 event_id with example in text; F1 date; X+O not both / neither AFTER the two formats; S offset bound = matching - 1 (T) |
| reservations.get | U; F5 + S existence |
| reservations.update | U; F5+S; F16 table/notes; X at least one of table/party_size/arrival/notes; O party_size range and arrival hour checked AFTER the at-least-one rule, with different texts (`Refused: party size must be 2 to 6.`, `Refused: arrival must be between 00:00 and 23:59.`); F21 arrival |
| reservations.cancel | U; F5+S; F16 reason |
| reservations.reinstate | U; F5+S |
| reservations.book | U; F5/F1 one of event_id/date (formats, then not both, then neither: O); S event lookup BEFORE the other fields (O); S date must hold exactly one event (T `date: <date> has <n> events; give event_id`); F16 texts; late party/arrival ranges (O); F45 language with default `en` |
| shifts.list | U (names list); F1 dates; M+F33+S person (T email echoed); X combination rules (`from_date and to_date must be given together`; `use event_id, date, or ...`); X order; X range <= 31; O event_id format and existence checked LAST although listed first; C default 7 nights from tonight |
| shifts.mine | U; S signed-in caller |
| shifts.assign | U; X+O event_id/date not both BEFORE formats, then neither; S date resolves to exactly one event (T lists events); S position lookup (T name echoed); M+F33+S person; F20 times then S offsets within a day of the event; M pay_cents integer or null; F note <= 52 then S note store room; D slot from state (own or first open slot) with its own refusals |
| shifts.unassign | U; event as assign (X+O, S); X person XOR (position and slot) with three texts; S the person's shift on the event |
| shifts.add | U; event as assign (X+O, S); S position; M+F33+S person; F20+S times; M pay; S note room; D times from the series defaults |
| shifts.remove | U; event as assign (X+O, S); S position; D slot = highest open slot (S) |
| shifts.list_defaults | U; X+O at most one of series_id/event_id/date BEFORE formats; F5; S event and its series; I offset ignored when one series is chosen |
| shifts.set_defaults | U; selector as list_defaults (X+O) plus `give series_id, event_id or date`; N shifts: array of 0..12 records with exact key set, per-index texts `shifts[<i>]...`, defaults inside records (count 1, offsets 0), S position per record (T), X sum of counts <= 12 |
| shifts.list_positions | U (`unknown argument <key>; the tool takes no arguments`) |
| shifts.set_position | U; S id existence; F19 name; M pay; X `give name, or id`, `give name or pay_cents to change`; S mode: name lookup decides add or change (no command when nothing changes) |
| cash.list | U; F2; C default range ending at the current night; X order; X range <= 366 with T count; choices with a 1..32 length pre-check under the same text |
| cash.summary | U; F2 required; X order; X range <= 366 (T) |
| cash.counts | U; F2; C default; X order; X range (T) |
| cash.add | U; O replaces_entry_id read FIRST and, when given, makes direction/amount/counterparty/note optional (X mode) with D values from the replaced entry (S); F8 amount 0.01..20000; F13 texts; D kind from direction, category from kind; X direction vs kind, transfer needs category, category vs kind, till only with income (texts name the kind: T); C date bound checked at the very END (O) |
| cash.void | U; S entry existence (T) |
| cash.count | U; C date bound right after its format; N pieces map with denomination keys; F8 coins/total; boolean default TRUE (plain absent value); X at least one of pieces/coins/total; X sum <= 100000.00; X total equals sum with T both values |
| cash.book_till | U; C date <= current night; whole answer from state (POS receipts, already booked) |
| bank.card_income | U; F2; X date vs from/to; C defaults (to = tonight, 6-night span, cut at tonight); X order; X <= 62 nights |
| bank.wallet | U; F2; C to_date default today; X order (fails when only a future from_date is given) |
| bank.request_payment | U; X+O exactly one of beneficiary_id/iban BEFORE either format; F39 + S beneficiary; F22 IBAN (W normalised); F9 amount; F13 reason; F2 + C due window (T date); N invoice_ids 1..16 distinct + S each exists (T); S request_allowed checks (payable, same IBAN, list not full) with T texts |
| bank.list_requests | U; S request_id existence (T); I status and offset parsed but ignored with request_id |
| bank.mark_paid | U; S request existence and status (T); F2 + C paid window, D default today |
| bank.cancel_request | U; S request existence and status |
| invoices.submit_file | U; F46 drive_file_id; F13 path; F25 md5; size_bytes 1..4294967295; mime_type any string <= 255 (empty accepted); S same checksum answers `Already known: ...` |
| invoices.submit_reading | U; S invoice; X reason required unless outcome read; X each of 16 reading fields allowed only with outcome read (T field name); F26/F28/F23/F29 codes with W compaction; F2 dates; F10 amounts; choices; N confidence map (keys = reading fields, values 0..100, T key); N needs_review array of field names (T word); choice extractors |
| invoices.list | U; F2; X order (checked before supplier: O relative to the list); F13 supplier |
| invoices.get | U; S invoice; F25 md5; X exactly one of invoice_id/md5 AFTER both formats; md5 unknown is an answer (T hex) |
| invoices.correct | U; S invoice; reading fields with "" clearing text, codes and dates; X at least one field; S REQUEST_ACTIVE refusal |
| invoices.link_payment | U; S invoice; S cash entry (T); F13 paid_elsewhere; X exactly one of cash_entry_id/paid_elsewhere AFTER formats |
| invoices.unlink_payment | U; S invoice existence (T) |
| invoices.mark_not_invoice | U; S invoice existence (T); F13 reason |
| books.set_account | U; F41+S account; F31 label; F44 currency; F24 iban (W); X mode: add needs label, kind, currency, opened_date (checked after ALL formats: O); change needs one of label/opened_date/closed_date; S fixed fields vs the held account; S label unique (T); closed_date "" allowed |
| books.submit_statement | U; S account (required); S statement exists AND belongs to the account; F11 balances; F25 md5; S file ids; X mode: with statement_id only account and file_id (file_id required); without: five fields required in order AFTER all formats (O); X order; X <= 400 days; D entered from md5 presence; X md5 required/forbidden by entered |
| books.submit_lines | U with prefix `lines[<i>].` inside items; S account; S statement (required); X account must own the statement (T label); N lines: array 1..50 of records with per-index texts; per record F2, F11 amount not 0, F40 bank_ref (W hashed), kind list, 16-bit ranges, rows default 1, X value_date XOR night, X night required when rows > 1, X both within 7 days of booked_date, W name/reference cut to 140, F24 party_account |
| books.lines | U; F3; F2; F41+S account; choices; X month vs from/to, together, order, <= 62 days, account not with source cash; C default previous month |
| books.suggest | availability before U; F3; S account; X range rules (as lines); C default previous month |
| books.apply_suggestions | availability before U; F3 month required; S account; S month closed (T) |
| books.match | availability before U; N four id arrays (max count, range, distinct; T name) then S each exists (T) in a fixed array order; N amounts map with key grammar `line:<id>` etc.; reason/class choices; F2 night; M+F35+S payee; F13 note; X line_ids or cash_ids non-empty (after formats); X class iff undocumented; X night only with card_income/shift_pay; X payee only with salary/shift_pay; X note only with some reasons (T reason); X each needs a reason and no invoice/request; S plan size <= 32 including invoices of requests; X amount keys must be plan items (T key) |
| books.unmatch | availability before U; S match existence (T); F13 why |
| books.void | U; X exactly one of line_id/statement_id after void_reason, and existence (S) only after that rule (O); S existence (T); S matched line / already voided refusals |
| monthend.status | U; F3 + C month has started; D previous month |
| monthend.confirm | U; F4/C month; choices; F42+S account; F43+S device; F13 note <= 48; X mark vs item class (T item); X account only to waive statements; X device only to waive fiscal; X kind only with device; X note required to waive, forbidden with withdraw |
| monthend.devices | U; F4/C month; D last three months |
| monthend.set_device | U; F43+S device; F32 label; choices; F30 codes (W upper-cased); F2 dates ("" for to_date); X mode add: six fields required in order AFTER all formats (O), pos_register iff mirror pos, mirror pos only for door/bar; mode change: at least one of four, S fixed fields vs held, pos_register only with held mirror pos; S label and serial clashes (T) |
| monthend.submit_fiscal_report | U; F43+S device required; F4/C month; N figures map whose allowed keys depend on kind and whose value type depends on the key (amount number vs rate string F47), T key; X other_groups only with vat; X last_z >= first_z; X z_count <= last_z - first_z + 1; S file_id + X not with zsum; N review: distinct figure names of the kind (<= 5); S POS-mirrored device refuses zsum (T label) |
| monthend.pnl | U; F4/C month; D previous month |
| monthend.fiscal | U; F4/C month; D previous month |
| monthend.export | U; F4/C month required; S month must be closed (T) |
| monthend.close | U; F4/C month required; S checklist and C close-from day (T) |
| monthend.reopen | U; F4/C month required; F13 reason; S month closed |
| labour.set_contract | U; S contract existence (T); M+F34+S person; F48 daily_hours; F2 dates with "" clearing; F3 period_start; S position; X mode: add needs person, kind, start_date, then daily_hours for part/full time (after all formats: O); D merge with the held contract (S) then X daily hours vs kind, reference_months vs kind, period_start iff reference_months > 0; S person cannot change; S overlap (T person, contract, date) |
| labour.set_role | U; S position (F49) |
| labour.report | U; F3; C month default this month; D to_month = month; M+F34+S person; X to_month >= month; X at most four months |
| labour.coverage | U; F2; X date vs from/to, together, order, <= 31 nights; C default the 7 nights before tonight |

Count: 4 (5.1) + 2 (5.2) + 8 (U or U+F only) + 85 (5.4) = 99.

### 5.5 The kinds, counted over the 85 actions of 5.4

Counted by the codes in each row above: U 74 (82 over all 99 actions) · S 67 · F 70 · X 47 · T 40 · O 25 · C 23 ·
M 17 · D 12 · W 10 · N 7 · I 3.
- N (nested values): shifts.set_defaults, cash.count, bank.request_payment, invoices.submit_reading, books.submit_lines,
  books.match, monthend.submit_fiscal_report.
- I (silent ignore): pos.check_changes (offset with product_id), shifts.list_defaults (offset with one series),
  bank.list_requests (status and offset with request_id).
- W (rewritten values): feedback.request, feedback.report, feedback.comment, feedback.edit, feedback.withdraw,
  bank.request_payment, invoices.submit_reading, books.set_account, books.submit_lines, monthend.set_device.
- O (order): calendar.find, feedback.set_status, money.get, pos.list_products, pos.add_product, pos.update_product,
  pos.update_category, reservations.list, reservations.update, reservations.book, shifts.list, shifts.assign,
  shifts.unassign, shifts.add, shifts.remove, shifts.list_defaults, shifts.set_defaults, cash.add,
  bank.request_payment, invoices.list, books.set_account, books.submit_statement, books.void, monthend.set_device,
  labour.set_contract.

Notes for a table design:
- 17 of 99 actions use a constant unknown-key text (people 4, calendar 3 and pos 10; they list the names but do not echo the key);
  the other 82 echo the key, with one of six echo rules (section 2 trait table).
- Required-ness is decided by a mode or by another field's value in 9 actions: cash.add, books.set_account,
  books.submit_statement, monthend.set_device, labour.set_contract, invoices.submit_reading (reason),
  feedback.set_status (duplicate_of), monthend.confirm (note), shifts.set_position.
- A cross or presence rule runs BEFORE formats in calendar.find, money.get, reservations.list and book (formats
  first, then presence, in reservations), shifts.assign/unassign/add/remove/list_defaults/set_defaults,
  bank.request_payment, pos.update_category (before the lookup), feedback.set_status (duplicate_of).
- Required-ness is checked AFTER all formats in books.set_account, books.submit_statement, monthend.set_device,
  labour.set_contract; reservations checks two ranges after all other fields.

## 6. Argument values echoed in replies and texts

"From state" means the reply shows the stored value, not the argument's spelling.

| family | echoed argument values |
|---|---|
| people | EMAIL_TAKEN refusal echoes the trimmed `email`; replies are person lines from state; list: `include_removed` picks the head line |
| calendar | none (paging line names the next offset) |
| sync | the first unknown key (status, run) and `system` (raw bytes, 64-byte cut) in `no outside system is named "<system>"`; reply names come from the adapters, not the argument |
| feedback | unknown key; request ids as `R-<n>` (normalised number, not the given spelling) in not-found and duplicate texts; list head echoes status and kind in the table's spelling; edit reply names the fields given |
| money | get and set_forecast replies show the night and weekday; OLDER refusal echoes the date |
| notifications | list head echoes from/to dates; mark_done reply `Done: notification <n>.` |
| pos | refusals echo `tax_group`, `unit` and the resolved category; product and category lines from state |
| reservations | TABLE_TAKEN echoes the `table` argument; list reply and book errors echo the date |
| shifts | person email and position name in errors (64-byte cut, `?` for control); list head echoes the date, range and person; event-on-night errors echo the date |
| cash | list/summary/counts replies show the range; count mismatch echoes total and sum; book_till texts echo the date; void reply echoes the entry id |
| bank | request reply echoes the normalised IBAN, amount, reason, due date and invoice ids; mark_paid reply echoes paid_date |
| invoices | get by unknown md5 echoes it as lower-case hex; list "No ..." line echoes from/to dates and `supplier` in quotes; field names, confidence keys and needs_review words in errors; link/unlink/mark replies echo ids |
| books | lines/suggest/apply heads echo the month or range and the account label (from state); `amounts` key echoed in `amounts: <key> is not an item of this match.` |
| monthend | confirm reply echoes item, month, subject label, report kind and the note; set_supplier_class echoes the EIK; reopen echoes the reason; set_device clashes echo label and serial (upper-cased); `figures.<key>` in errors |
| labour | set_role and set_contract replies use names from state; report and coverage heads echo the month range and dates |

## 7. Disagreements between code, schemas, descriptions and tests

Schemas were extracted from the tool tables for all 99 actions except reservations update and book (their schema
structs splice digits from constants, so they cannot disagree with them).

| # | where | disagreement |
|---|---|---|
| 1 | feedback get, comment, edit, withdraw, set_status (`reqtool_table.c`) | schema types `id` and `duplicate_of` as `string`; `reqtool_arg_request` also accepts an integer |
| 2 | bank.request_payment (`banktool.c` schema) | `invoice_ids` has no `minItems` and no item `maximum`; the code refuses `[]` and ids above 999999999 with `invoice_ids: give 1 to 16 different invoice ids.` |
| 3 | books.submit_statement (`booktool_toolset.c`) | the shared `to_date` description says "range at most 62 days"; a statement may span 400 days (`to_date: give at most 400 days from from_date.`) |
| 4 | books.set_account | the description says to give `iban` to add an account; the code does not require it |
| 5 | books.submit_lines (`booktool_line_args.c` `read_ref`) | the `bank_ref` text names three formats; any printable 1..36-byte text is accepted (hashed) |
| 6 | books.match | the schema says `note` is "Required with reason other"; a missing note is a state-stage refusal (`Refused: reason other needs note; nothing changed.`), not an argument error |
| 7 | monthend.set_device (`closetool_device_args.c` `read_code`) | `fiscal_memory: give 1 to 16 letters and digits.` but `""` is accepted |
| 8 | monthend.confirm | schema `note` has no `minLength`; the code refuses `""` (`note: give 1 to 48 bytes of text without line breaks.`) |
| 9 | monthend.submit_fiscal_report | schema `review` items list all ten figure names; the code takes only the five of the given kind |
| 10 | people update/remove (`peopletool.c`) | schema `person` has `minimum` 1 and no `maximum`; the code refuses above 4294967295 |
| 11 | monthend.devices, monthend.fiscal (`closetool_devices.c`, `closetool_fiscal.c`) | `Not available: fiscal.` is returned with `isError` false (unreachable in production) |
| 12 | reservations.update/book | a party size of 1 or 7 passes the argument step and is refused later as `Refused: party size must be 2 to 6.`, after other fields; an hour 24..99 likewise as `Refused: arrival must be between 00:00 and 23:59.` (the format text says `HH:MM from 00:00 to 23:59`) |

Tests: the search of section 4.2 finds tests that hold a text's fixed parts; tests asserting a different text were
not searched for. READMEs were not compared (section 8).

## 8. Re-verified rows and unfinished work

Rows re-read in the source after the notes were written (all matched):

| # | row | source |
|---|---|---|
| 1 | people.update: `give name, email or both` after person, name and email are read | `people/peopletool/src/peopletool_tools.c` `read_update`, line 123 |
| 2 | calendar.find: not-both, none, together, before any date format | `calendar/caltool/src/caltool_find_args.c` `parse_nights`, lines 61-66 |
| 3 | feedback: too-long text with `<len>` and `<len-max>` | `feedback/reqtool/src/reqtool_args.c` `too_long`, lines 74-79 |
| 4 | money.get: `give either date or event_id.` before either format | `money/moneytool/src/moneytool_get.c` `night_from_args`, line 184 |
| 5 | notifications.mark_done: id range and not-found texts | `notify/alerttool/src/alerttool_mark.c` lines 13, 24 |
| 6 | pos: unknown text joins names with `, ` and ` and ` | `pos/postool/src/postool_args.c` lines 59, 66 |
| 7 | reservations: late party-size text | `reservations/resvtool/src/resvtool_answer.c` line 42 |
| 8 | shifts.list: combination text | `staff/shifttool/src/shifttool_list.c` line 20 |
| 9 | cash.count: `total: <total> does not match the pieces and coins, which make <sum>.` | `money/ledgertool/src/ledgertool_count.c` `put_mismatch`, lines 82-87 |
| 10 | bank.request_payment: one-of before formats; IBAN text | `bank/banktool/src/banktool_request_args.c` `beneficiary_arg` line 52, `iban_arg` line 46 |

Unfinished or not determined:
- Module READMEs were not compared with the code.
- State-stage refusal texts of books.match (`booktool_check.c`, `booktool_fail_words.c`), monthend (`closetool_words.c`)
  and labour (`labourtool_words.c`) are summarised by kind; not every variant is copied.
- calendar.find: the reply for a UUID-shaped `series_id` that names no series was not traced.
- Paging ("more not shown") lines are described, not copied byte for byte.
- Test pinning is by fixed parts per module (section 4.2), not per action instance; check-order tests were cited only
  where read (sync: `synctool_now_test.c` lines 101-129, `synctool_status_test.c` lines 191, 202).

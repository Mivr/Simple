# people.view

The view module of Venue's `people` tool group (`plan/wave5/port.md` 4.3, `plan/wave5/host.md` 5.2 and 5.3, ruling K): it
turns the one closing record `people.answered` into the bytes a client gets, as one `call.reply` of rows (`lib/view/rows`),
with every text of `peopletool_text.c` of the old module `systems/club/people/peopletool`.

| Part | Content |
|---|---|
| module name | `people.view`; descriptor `people_view_module` (`src/people_view_glue.c`) |
| handles | `people.answered` (`PEOPLE_ANSWERED`, with its tail: the argument error text, the request's email, or the internal-failure text) |
| emits | `call.reply` (`PEOPLE_CALL_REPLY`), exactly one per answer, `conn` the answer's `call.ticket.conn` |
| reads | `venue.people` (`venue_people_people`, the system-scope selector of `systems/venue/shared/venue_people`) |
| state, selector, scratch | none; the module is pure |

The tool is `call.ticket.tool`: 0 list, 1 add, 2 update, 3 remove (`PEOPLE_TOOL_*`). The texts, in the order of the old tool:

| Tool | Outcome | Text | `is_error` |
|---|---|---|---|
| list | `READ` | `Active people: <a>.\n`, or with `include_removed` not 0 `People: <n> (<a> active, <r> removed).\n`, then a person line for each person (the active ones, or all) in id order | 0 |
| add | `CHANGED` with `person` not 0 | `Added.\n` and the person's line | 0 |
| update | `CHANGED`, `UNCHANGED` | `Updated.\n`, `No change.\n` and the person's line | 0 |
| remove | `CHANGED`, `UNCHANGED` | `Removed.\n`, `Already removed.\n` and the person's line | 0 |
| add, update, remove | `REFUSED`, reason 1 | `Refused: the list of people is full (128 people, removed ones included).\n` | 1 |
| | reason 3, 4 | `Refused: the name is not valid.\n`, `Refused: the email is not valid.\n` | 1 |
| | reason 5 | `Refused: the email <tail> already belongs to person <holder>.\n` and the holder's line | 1 |
| | reason 6 | `Refused: there is no person <person>.\n` | 1 |
| | reason 7 | `Refused: person <person> is removed and cannot be changed.\n` and the person's line | 1 |
| | reason 2 and above 7 | `Refused: the change was not understood.\n` | 1 |
| | reason 0 | the tail as it is (the module's internal-failure text, `host.md` 5.1's `people_ask_broken`) | 1 |
| any | `BAD_ARGUMENTS` | the tail as it is, no newline added | 1 |
| any other combination | | `the list of people is not available` for the list tool, else `the change could not be recorded` | 1 |

A person line is `person <id>: <name>; email <email>; active\n`, with `no email` in place of `email <email>` and `removed`
in place of `active`; it is written only for a person the list holds (1 to the stored count, at most 128), as the old
`peopletool_put_person` did. The list head counts the people of the first `min(count, 128)` records (ruling T1: a stored
count is never an index). User texts (names, emails, the tail's email) are written with `rows_text` (D43): every byte as
it is. No answer is longer than 24,000 bytes: 128 person lines of at most 158 bytes and a head fit, so there is no budget
line (the old tool had none).

What is broken (the last row): a `text_bytes` unlike the tail's length, whatever the outcome; a tool above 3; an outcome
the tool cannot give (`READ` for a writing tool, anything but `READ` and `BAD_ARGUMENTS` for the list, `UNCHANGED` for an
add, an add with person 0); reason 0 with no tail. These can come only from a stored record (ruling T3), and a reply is
still given so the call ends. The two texts are the old tool's "not available" and "not recorded" texts, which the new
chain cannot meet otherwise (accepted differences 1 and 2 of `port.md` 6.4).

## Files

| File | Content |
|---|---|
| `people_view.h` | the shape and key constants, the descriptor |
| `src/people_view_on.c` | the handler and the plan (which text, error or not) |
| `src/people_view_line.c` | the person line, the list, the headed answers |
| `src/people_view_text.c` | the argument, broken and refusal texts |
| `src/people_view_glue.h`, `src/people_view_glue.c` | the glue of `runtime.md` 5.2: thunk, emit row, handler row, read row, descriptor, emit function |
| `tests/people_view_bench.c`, `.h` | the bench (the people catalog, the shared selector and this module on the kit) and a direct harness for what the kit cannot deliver (a text length unlike the tail) |
| `tests/people_view_table_test.c` | the table of host 5.3 |
| `tests/people_view_list_test.c` | the cases of the old list tests, the head counts, the longest list |
| `tests/people_view_change_test.c` | the texts of the old add, update and remove tests |
| `tests/people_view_refusal_test.c` | the texts of the old refusal tests and of the refusals of the add, update and remove tests |
| `tests/people_view_broken_test.c` | stored answers no tool gives, text lengths unlike the tail, stored counts past the array |
| `tests/people_view_text_test.c` | `user_texts_are_written_as_peopletool_wrote_them` |
| `tests/people_view_reply_test.c` | one reply per answer, the descriptor |
| `tests/people_view_fuzz.c` | `people.answered` with extreme fields over a stored list with extreme counts, against a model written in standard C |

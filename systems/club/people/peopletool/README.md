# peopletool: the tools over the people of the venue

The tool module of the `people` subsystem: four MCP tools that list, add, update and remove people. Each call reads
the people slice through `club_slice(&ctx->env, CLUB_SLICE_PEOPLE)` and changes it only by submitting `people`
commands through `club_submit`; the facts that come back say the outcome. No allocation, no globals, no I/O. The
contract is `plan/wave2/people.md` section 6, with the rulings of `plan/wave2.md` section 11, which win where they
differ (see "Deviations").

`peopletool_toolset`: name `people`, the tools below in this order, `ctx_bytes = sizeof(peopletool_ctx_t)`. `bind`
copies `*env` into `ctx->env` and returns true; false for a NULL argument.

| tool | title | flags | commands |
|---|---|---|---|
| `list_people` | List people | `MCP_TOOL_READ_ONLY` | none |
| `add_person` | Add a person | 0 | `people.add`; when name and email do not fit one command, `people.add` by email, then `people.rename` |
| `update_person` | Update a person | `MCP_TOOL_IDEMPOTENT` | `people.set_email` when `email` is given (a refusal stops), then `people.rename` when `name` is given |
| `remove_person` | Remove a person | `MCP_TOOL_DESTRUCTIVE`, `MCP_TOOL_IDEMPOTENT` | `people.remove` |

Every change is immediate and stays inside `clubd`; people are not mirrored anywhere.

## Arguments

Checks run in this order, and the first failure is the answer: no context or no people slice; arguments neither
absent nor an object; an unknown key; then each argument in schema order. Absent arguments are `{}`. `name` and
`email` are trimmed of ASCII whitespace before any check; an empty `email` means none (`add_person`) or clears it
(`update_person`).

| argument | rule | error text |
|---|---|---|
| `name` | a string of 1 to `PEOPLE_NAME_BYTES` (64) bytes that passes `people_name_ok` | `name is required`, `name must be a string`, `name must be 1 to 64 bytes (about 32 Cyrillic letters)`, `name must be valid UTF-8 without control characters` |
| `email` | a string of at most `PEOPLE_EMAIL_BYTES` (64) bytes, empty or passing `people_email_ok` | `email must be a string`, `email must be at most 64 bytes`, `email must look like name@example.com: printable ASCII, no spaces, exactly one @` |
| `person` | an integer literal from 1 to 4294967295 (no fraction, no exponent) | `person is required`, `person must be an integer from 1 to 4294967295` |
| `include_removed` | `true` or `false`, default `false` | `include_removed must be true or false` |

The numbers in these texts are written from the constants. Other tool errors: `the list of people is not available`,
`arguments must be an object`, `unknown argument; the argument is include_removed` (and the like for each tool),
`give name, email or both` (`update_person` with neither), `the change could not be recorded` (`club_submit` did not
answer `CLUB_SUBMIT_OK`, a builder refused, or an add came back without `people.added`). A tool error sets
`is_error` and is one line without a newline. No command is submitted before every argument has passed.

## Output

Every line ends with `\n`. A person line is `person <id>: <name>; email <email>; active`, with `no email` in place of
`email <email>` and `removed` in place of `active`.

- `list_people`: `Active people: <a>.` and the active people, or with `include_removed` true `People: <n> (<a> active,
  <r> removed).` and everyone, in id order.
- `add_person`: `Added.` and the new person's line.
- `update_person`: `Updated.` when a command changed something, else `No change.`, then the person's line.
- `remove_person`: `Removed.` or `Already removed.`, then the person's line.

A `people.rejected` fact is a refusal: `is_error` is true and the text is one of these lines.

| reason | text |
|---|---|
| `FULL` | `Refused: the list of people is full (128 people, removed ones included).` |
| `EMAIL_TAKEN` | `Refused: the email <email> already belongs to person <holder>.` and the holder's line |
| `NO_PERSON` | `Refused: there is no person <id>.` |
| `REMOVED` | `Refused: person <id> is removed and cannot be changed.` and the person's line |
| `BAD_NAME` | `Refused: the name is not valid.` |
| `BAD_EMAIL` | `Refused: the email is not valid.` |
| any other | `Refused: the change was not understood.` |

`<email>` is the argument after trimming. A person line follows only for a person who exists.

## Limits

- Text budget: no answer is longer than `PEOPLETOOL_TEXT_BUDGET` = 24,000 bytes. A person line is at most 158 bytes,
  so the longest list (`PEOPLE_CAP` = 128 people with 64-byte names and emails) is about 20,300 bytes; a
  `_Static_assert` pins that it fits, so `list_people` never has to cut and takes no `offset`. Every other answer is
  at most three short lines.
- Facts: each command is submitted into a buffer of `PEOPLE_MAX_EMIT` (2) facts; the gate's 512-byte stack frame
  limit does not allow the eight of the contract, and a people command never answers with more than two.
- `call` returns false only when `text` or `is_error` is NULL or `text` overflowed.

## Deviations from `people.md`

- A refusal sets `is_error` (rulings 1 and 13 of `wave2.md`); `people.md` keeps it false.
- `list_people` declares `MCP_TOOL_READ_ONLY` alone (ruling 12), not with `MCP_TOOL_IDEMPOTENT`.
- The fact buffer holds `PEOPLE_MAX_EMIT` facts, not 8 (above).

## Layout

- `peopletool.h`: the public header (context, toolset).
- `src/peopletool_impl.h`: the call record, results and the functions the sources share.
- `src/peopletool.c`: the tool table (names, titles, descriptions, schemas, flags) and `bind`.
- `src/peopletool_tools.c`: the four tools: argument order, commands, answers.
- `src/peopletool_args.c`: the common checks and each argument's rule.
- `src/peopletool_submit.c`: one command through `club_submit`, read back as changed, unchanged, refused or not
  recorded.
- `src/peopletool_text.c`: person lines, lists and refusal lines.

## Tests

Through the hub (`systems/club/base/hub`): `tests/ptfx.c` composes `people_module` into a hub with an in-memory fact
log, binds `peopletool_toolset` to its slices and sink, calls a tool through its `mcp_tool_t` function with JSON
arguments, and reads back the facts that reached the log. `peopletool_table_test` (table, flags, schemas,
descriptions, bind, `tools/list` and `tools/call` through `mcp_handle`), `peopletool_args_test` (every tool error in
check order), `peopletool_list_test` (hidden and shown removed people, the longest list within the budget),
`peopletool_add_test` (the two-command add, every refusal an add can get), `peopletool_update_test`,
`peopletool_remove_test`, `peopletool_refusal_test` (a scripted module answering with the reasons the tools never
provoke: `BAD_NAME`, `BAD_EMAIL`, `BAD_COMMAND`, unknown codes, no facts). `peopletool_fuzz` (`c_fuzz`): arbitrary
JSON, raw or wrapped in an argument object, to all four tools in sequence; checks every answer's shape and size,
the slice rules, and that replaying the logged facts gives the same slice.

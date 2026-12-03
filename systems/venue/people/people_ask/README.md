# people.ask

The argument module of Venue's people tools (`plan/wave5/port.md` section 4.3, `plan/wave5/host.md` 5.1 its shape,
ruling K). It reads the raw arguments of a `call.asked` with `lib/view/args` and `lib/view/argtext` in the order of
today's `peopletool` and with its texts, and turns them into the subsystem's typed request or the closing
`people.answered`. It reads no state: today's tool looked nothing up before submitting.

| Part | Content |
|---|---|
| module name | `people.ask`; descriptor `people_ask_module` (`src/people_ask_glue.c`) |
| handles | `call.asked` (`PEOPLE_CALL_ASKED`, with its tail: the arguments object) |
| emits | `people.add`, `people.update`, `people.remove` (each at most 1), `people.answered` (at most 1) |
| state, selector, reads | none; scratch `people_ask_scratch` (arena 262,144 and text 4,096 bytes, 266,240) |
| tool index | `call.ticket.tool` is the row of `people_table` (catalog): 0 `list_people`, 1 `add_person`, 2 `update_person`, 3 `remove_person` |

## Order of checks

1. A `call.asked` whose fixed part is outside the ranges `people.answered` accepts (`ticket.tool` above 159, a caller
   outside 1..3, a non-zero reserved byte, a system outside 1..16, a slot outside 1..5, `args_bytes` above 65,472) is
   dropped without an answer, as `call.unwrap` drops such an envelope and as `counts.ask` does (ruling AQ1, AF2). Only
   a stored record can carry one.
2. No scratch or a smaller one, a `ticket.tool` of 4 or more, a tail not as long as `args_bytes`, or arguments that
   are not a JSON object (not JSON, a duplicate key, invalid UTF-8, another JSON type): `people.answered {REFUSED,
   reason 0}` with the module's internal-failure text `the list of people is not available` as its tail (host 5.1's
   `people_ask_broken`, host 4.9 `args_open`). Front sends only objects, so this is a defect path.
3. The unknown-key check over the whole object, first unknown key in source order, no key echoed, constant text per
   tool: `unknown argument; the argument is include_removed`, `unknown argument; the arguments are name and email`,
   `unknown argument; the arguments are person, name and email`, `unknown argument; the argument is person`.
4. The arguments in today's order; the first failure is the answer, `people.answered {BAD_ARGUMENTS}` with the text
   as its tail and no newline (the view adds what today's tool added):

| Tool | Order | Readers and texts |
|---|---|---|
| `list_people` | `include_removed` | `args_bool`: `include_removed must be true or false`; absent is false |
| `add_person` | `name`, `email` | `argtext_person_name` (required): `name is required`, `name must be a string`, `name must be 1 to 64 bytes (about 32 Cyrillic letters)`, `name must be valid UTF-8 without control characters`; `argtext_person_email` (optional): `email must be a string`, `email must be at most 64 bytes`, `email must look like name@example.com: printable ASCII, no spaces, exactly one @` |
| `update_person` | `person`, `name`, `email`, then `give name, email or both` when both are absent | `args_u64` 1..4294967295: `person is required`, `person must be an integer from 1 to 4294967295`; name optional, email as add |
| `remove_person` | `person` | as update |

## Outputs

- `list_people`: `people.answered {READ, include_removed 0 or 1}`, no tail.
- `add_person`: `people.add {call, name_bytes, email_bytes}` with the trimmed name then the trimmed email (empty: no
  email) as its tail. One request carries both, also above 68 bytes together (D9); the email's local part rule and
  the caller limits are the handler's.
- `update_person`: `people.update {call, person, name_given, email_given, name_bytes, email_bytes}`, tail name then
  email; a given empty email (after the trim) clears it.
- `remove_person`: `people.remove {call, person}`.

Every record starts with the `call.asked` fixed part copied whole. Lengths come from the readers (at most 64 bytes
each), so a tail never exceeds the catalog's 128.

## Files

| File | Content |
|---|---|
| `people_ask.h` | `people_ask_scratch` and the descriptor |
| `src/people_ask_on.c` | the handler: envelope, scratch, tool and tail checks, the reader, the broken and refused answers |
| `src/people_ask_tools.c` | the four readers with their keys and fields |
| `src/people_ask_glue.h`, `src/people_ask_glue.c` | the glue of `runtime.md` 5.2 |
| `tests/people_ask_bench.c`, `.h`, `tests/people_ask_direct.c` | the bench (the people catalog with this instance, on the kit) and a direct harness for what the kit cannot deliver (a tail unlike `args_bytes`, no or a small scratch) |
| `tests/people_ask_args_test.c` | every argument case of the old `peopletool_args_test.c` with its text |
| `tests/people_ask_emit_test.c` | the requests and reads of the old add, update, remove and list cases |
| `tests/people_ask_call_test.c` | unknown-key texts per tool, the call prefix, one record per call, stored calls, dropped envelopes |
| `tests/people_ask_broken_test.c` | scratch, tool index, tail, non-objects and non-JSON: the internal-failure answer |
| `tests/people_ask_fuzz.c` | arbitrary fixed parts and tails, and structured arguments against a model in standard C |

## Old cases not ported here

`a_command_that_cannot_be_logged_is_a_tool_error` (`the change could not be recorded`) belongs to the handler and the
host (accepted difference 1 of `port.md` 6.4); the reply cases of the old list, add, update, remove and refusal tests
are the view's and the handler's. `arguments_that_are_not_an_object_are_refused` keeps its name and now answers the
internal-failure text, not `arguments must be an object` (host 4.9: `args_open` refuses a non-object, and Front never
sends one).

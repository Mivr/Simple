# tools/parity/cases/people: the people and identity parity cases (T608a)

The parity proof of `plan/wave5/port.md` section 6 for the `people` subsystem and for sign-in: cases translated by
hand from `tools/mcp-conformance.sh` (identity, lines 1546-1610; people, lines 1708-1741) and from the old `peopletool`
tests, the sweeps of the four people actions, the state compared after every case (ruling AI4) and the coverage of
`peopletool` by name and string. Contract: the T608a row of port.md 11.1, sections 6.1 to 6.4, rulings AI4, AS1,
decisions "Notes from T603b" and "Notes from T600c". No case touches the network, a deployed server, its log or its
credentials; the cases hold fixture emails of `tools/parity/keys` and invented example addresses only.

## How a case is judged

The old and the new runner cannot be one program (their `people` symbols clash), so the old half is committed:

- `data/golden/<group>.old` is the old side's answer for each case of a group, written by `people_golden_old <group>`
  (it runs each case on the old runner, `tools/parity/old`, over `tools/dump/new/golden:golden_old`, and prints the
  transcript and the old dump): `== <case id> transcript`, the transcript, `== <case id> dump`, the dump.
- `people_old_<group>_test` runs the cases again on the old runner and requires the same bytes: the golden file is
  the old code's, not a hand edit.
- `people_new_<group>_test` runs each case on the new runner (`tools/parity/new`, from the converted `seed.dlog` for a
  full-seed case), takes the dump of the file it wrote (`tools/dump/new`, the lines `initial ...` of the
  starting-empty selectors left out as 7.3 says) and passes it with the golden old transcript and old dump through
  `casecmp_run` (`tools/parity/case`): every transcript line and every dump line equal, or matched by one accepted entry.
  The accepted entries are read from `tools/parity/accepted/people.txt` (embedded by `tools/parity/accepted/BUCK`); it holds none today.

To write the golden files again, run the built `people_golden_old <group>` and keep its standard output in `data/golden/<group>.old`.

## Cases (`data/`)

Every case starts at 1,760,000,000 (after the phase 3 seed time, inside the key fixture's clock). Groups are the
test targets:

| Group | Cases | Seed |
|---|---|---|
| `identity` | `identity_refusals` (no header, `raw:` garbage and made-up tokens, the 20,000-byte header, the fixture tokens whose email is unusable), `identity_callers` (first sight adds a caller; refused calls add nobody; two callers; the same email in capitals; the 254- and 255-byte and UTF-8 emails), `identity_tokens` (expired, not yet valid, second key, wrong issuer and audience, service tokens), `identity_reader` (ruling AS1: the reserved reader address `invoice-reader@service.invalid` signing in, the reader and its 54- and 55-byte emails, caller rule 4 of 4.3), `identity_tools_list`, `identity_full` | empty; `identity_full` full |
| `conformance` | `people_conformance` (section 8 of the script, with callers A and B) | empty |
| `tool_add`, `tool_args`, `tool_list`, `tool_rest` | one case per old `peopletool` test file (`add`, `args`, `list`, `remove`, `update`, `table`, `refusal`), plus `peopletool_add_full` (127 people, the last free id, then the list is full), `peopletool_list_longest` (128 people of the longest names and emails, every second removed), `peopletool_list_full` | empty; `peopletool_list_full` full |
| `sweep_list`, `sweep_add`, `sweep_update`, `sweep_remove` | the case `tools/parity/sweep` writes for `people.<action>` from the golden `tools/list`, three times: as written (empty seed), `-typical` (the same calls after five steps that add three people and remove one), `-full` (from the 128-person seed). Never stored: `people_case_text` writes them | empty, typical, full |

The sweeps carry the non-object arguments (`[]`, `null`): the old and the new answer are the same JSON-RPC error
(`arguments must be an object`, host 4.9 and 5.1), so no difference is accepted for them.

`peopletool_*` cases carry `# <suite>/<old test name> [note]` markers and `# expect <text>` lines (comments the case
parser skips). An expectation is the old test's expected text with a person id written `#` (any run of digits): the
caller who signs in first is person 1, so every id is shifted. `people_coverage_test` checks that every one of the 79
names of `data/peopletool_names.txt` (the `CTEST_SUITE` entries of the seven old test files, 79 of them; the fuzz is
not a case) has a block that is settled, and that every expectation occurs in the golden reply of a step of its
block. A block with a note starting `unreachable` or `table` is settled by its note:

- `unreachable`: the old test calls the tool function directly (`no_context_is_not_available`, `bind_*`,
  `missing_text_or_error_flag_fails_the_call`, `a_text_buffer_that_overflows_fails_the_call`), fills the log
  (`a_command_that_cannot_be_logged_is_a_tool_error`, accepted difference 1) or scripts a reactor that gives a
  refusal the real module never gives (`peopletool_refusal`: the texts of 6.3 rows 498, 504 and 518, `the change was
  not understood`, an unknown reason, an add or a change answered with no fact). The texts of 498, 504 and 518 have
  a module test of their own (T603a, T603c); end to end they cannot be reached.
- `table`: the tool table; the golden `tools/list` and rows files compare it (`the_first_tools_list_after_complete_equals_the_golden`).

Row 515 (`Refused: the list of people is full ...`) is reached end to end (`peopletool_add_full`, `peopletool_list_full`).

## What is not translated

- The script's header-name case test (`cf-access-jwt-assertion` in lower case) and its 2026-07-28 era checks: the
  runners send one header spelling and one protocol version (the legacy era).
- `feedback`, `my_shifts` and the other families the script uses to show who the caller is: not present in phase 3;
  the people lists name the callers instead.
- `tools/list` with a malformed token: the runners are in enforce mode, so `raw:garbage` is refused with `http 403` by
  both sides; the script expects 200 from its non-enforcing server. `identity_tools_list` checks that the new reply
  for no caller and for a fixture token equal each other byte for byte (`two_tools_lists_are_byte_equal`) and hold the
  old entry of `people` byte for byte (phase 3
  compares the tools present only).

## Limits and layout

A case at most 1,048,576 bytes; a transcript 4 MiB and a dump 4 MiB per case. `people_cases.h`: the table of cases
and the text of a case. `people_bundle.h`: the golden files' format and the first differing line.
`people_goldens.h`, `people_coverage.h`: the embedded goldens and the coverage scan. `people_old.h`, `people_new.h`:
one case on each side. `src/people_golden_main.c`: the golden writer. `tests/`: the tests and their kits
(`people_old_check`, `people_new_check`, `people_report`).

## Tests

`people_cases_test` (every case parses, distinct ids, groups, the sweep variants, only example addresses),
`people_bundle_test`, `people_golden_test` (the golden replies hold the conformance script's texts),
`people_coverage_test`, `people_old_<group>_test` and `people_new_<group>_test` for the ten groups.

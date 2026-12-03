# tools/parity/sweep: cases generated from the tool schemas (T600d)

The sweeps of `plan/wave5/port.md` section 6.2: for every action of the golden `tools/list`
(`tools/parity/golden/tools_list.json`, 15 families, 99 actions) one case file in the format of `tools/parity/case`,
which runs on the old runner (`tools/parity/old`) and later on the new one. Contract: the T600d row of port.md 11.1,
sections 6.1 and 6.2.

The generator reads only the golden `tools/list`. An action's arguments are the ones its line of the family
description names (`Arguments: name (required), email.`); each argument's schema is the family's property of that name.

## Interface

| Declaration | What it does |
|---|---|
| `sweep_load(list, arena, tools_list)` | Parses the `tools/list` body into the arena and checks that every action has its line and every named argument its property. `SWEEP_OK`, `SWEEP_E_ARG`, `SWEEP_E_LIST` |
| `sweep_action_count(list)` | The number of actions, families in list order, actions in enum order |
| `sweep_case_name(list, index, name)` | `<family>.<action>` of action `index` (`SWEEP_E_INDEX` past the end) |
| `sweep_write_case(list, index, out)` | Appends the case of action `index`; `SWEEP_E_FULL` when `out` is too small |
| `sweep_rc_text(result)` | The words of a result |
| `sweep_program(count, arguments, report)` | The program: `parity_sweep <tools_list.json> <directory>` writes `<family>.<action>.case` for every action; exit 0, 1 (the list is refused) or 2 (usage, a file) |

The generator keeps one static job record (it is not reentrant); the same schema always gives the same bytes.

## One case

`case sweep-<family>-<action>`, `at 1760000000` (after the phase 3 seed, before its first night), then one `call
token:caller01 <family>.<action> <arguments>` per variant, in this order:

1. shapes: `{}`, `{` (broken JSON), `[]`, `null`;
2. the valid call (every required argument set to a valid value) and the same with `"zz_unknown":1` added;
3. each required argument missing, the others valid;
4. each argument (optional ones too) given every JSON type its schema does not accept, from `"x"`, `7`, `1.5`, `true`,
   `null`, `[]`, `{}` (an integer is accepted by `number`, so `7` is not wrong for a number);
5. each string argument empty, blank (three spaces) and with an invalid escape (`"\q"`);
6. bounds, per argument: `minimum` - 1, `minimum`, `maximum`, `maximum` + 1 for integers and numbers (a fractional limit
   such as `0.01` moves by its last digit: `0.00`, `0.01`, `0.02`); `minLength` - 1 and `minLength`, `maxLength` and
   `maxLength` + 1 letters for strings; a value that is in no `enum`; `minItems` - 1, `minItems`, `maxItems`,
   `maxItems` + 1 valid items for arrays; for an array of scalars the item's own limit below and above, as a one-item
   array.

A valid value is the first `enum` value, `2026-01-05` where the description says `YYYY-MM-DD`, `a` repeated
`minLength` times, `1` clamped to the limits, `true`, `[]` (or `minItems` valid items), or `{}` with its required scalar
members.

## Choices where port.md leaves room

- One case per action, not per variant: the old app's state carries from one call to the next, as on the new side.
  The longest case has about 200 calls (the limit of a case is 4,096 steps).
- Seeds: the cases do not choose them. The empty, typical and full runs of 6.2 are the runner's start: no seed, the
  phase 3 seed (128 people fill `PEOPLE_CAP`, so a case signs in only as `caller01`).
- Members inside an object argument (`pieces`, `figures`, `amounts`, `confidence`) and properties inside the items of
  `lines` and `shifts` get no bound of their own; the objects and items are valid or wrong as wholes.
- Where an action has no required argument the first shape `{}` and the valid call are the same call, and where it has
  one required argument the missing case repeats `{}`: a repeated call costs nothing and keeps the order fixed.

## Limits

An arena of 4 MiB holds the golden list (about 0.5 MiB); a case at most 262,144 bytes (the largest is about 18,000);
a string bound at most 4,095 letters; an action at most 32 arguments; a value at most 8,192 bytes.

## Proof

- `sweep_list_test`: the golden list (15 families, 99 actions), the case names, refusals of a list, an argument the
  schema lacks, bad indexes and a small buffer.
- `sweep_cases_test`: `writes_the_missing_required_cases`, `writes_every_wrong_type`, `writes_bounds` and the rules
  for numbers, text, fractional limits and arrays, on `cash.void`, `labour.set_role`, `money.set_forecast`,
  `bank.request_payment` and `books.submit_lines`.
- `sweep_valid_test`: all 99 cases read with `case_read`, every call signed in as `caller01` in the form
  `family.action`, every argument text valid JSON but the deliberate `{` and `\q` ones; `same_schema_same_cases` (two
  loads, equal bytes), another schema other cases, the largest case.
- `sweep_old_test`: cases run on the old runner (`tools/parity/old`) and answer on every step.
- `sweep_program_test`: the files the program writes equal the library's cases; its refusals.
- `sweep_load_fuzz`: `sweep_load` on any bytes and on the seeds overwritten by them, writing cases and reading them back.

## Layout

`sweep.h`, `sweep_program.h`: the interfaces. `src/sweep_load.c`: the list, the action lines. `src/sweep_job.c`: the
job record. `src/sweep_type.c`: schema types. `src/sweep_values.c`: valid values. `src/sweep_call.c`: one call line.
`src/sweep_cases.c`: shapes, missing, wrong types, text, bounds. `src/sweep_bounds.c`, `src/sweep_number.c`: limit
values. `src/sweep_case.c`: one case. `src/sweep_program.c`, `src/sweep_files.c`, `src/sweep_main.c`: the program.
`tests/sweepkit.*`, `tests/sweepold.*`: the test kits.

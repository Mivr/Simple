# venue.people

The system-scope selector of Venue that folds the external facts of the `people` subsystem into the people list
(`plan/wave5/port.md` section 4.3 and 2.1; `plan/wave5/runtime.md` 6.5). It is fold-only: no handler, no read, no slot,
no scratch. The modules `people`, `people_ask`, `people_view`, reservations, staff and feedback read it.

| Part | Content |
|---|---|
| module name | `venue.people`; descriptor `venue_people_module`; C prefix `venue_people` (D50) |
| selector | `venue.people` (`venue_people_people`, 17,416 bytes: 128 records of 136 bytes, `n_people`, `n_rejected`), the one member of `venue_people_state` |
| folds | `people.added`, `people.named`, `people.email_set`, `people.removed`, `people.rejected` (catalog `systems/venue/people/catalog`) |
| reads | none |

## Fold rules

| Fact | Effect | Counted in `n_rejected` and nothing else changed |
|---|---|---|
| `people.added` | record `person` gets `number`, `active` 1, name and email from the tails (zero padded); `n_people` rises to `person` | `person` 0, above 128, or more than `n_people + 1`; a name or email above 64 bytes; a tail that is not name plus email |
| `people.named` | the name of a known person | an unknown person (0, above `n_people`, above 128); name above 64 bytes; a tail that is not the name |
| `people.email_set` | the email of a known person; an empty tail clears it | the same, for the email |
| `people.removed` | `active` 0 | an unknown person |
| `people.rejected` | nothing but the count | never |

The count saturates at `UINT32_MAX`. A stored `n_people` above 128 never indexes past the array: every index is checked
against 128 first. Records are stored, so values are bounded in code (ruling T1); ranges of the catalog protect new input only.

`people.added` for an existing id replaces the name and the email, because the new fact carries both (the old fold kept
the email, which the old `people.added` did not carry).

## Selectors of the list

All take `const venue_people_people *` and treat NULL as an empty list. `venue_people_by_email` compares ASCII case
insensitively, does not trim, and finds only active people (an empty email, one above 64 bytes or a NULL pointer finds
nobody); `venue_people_holder` is the same with one person left out. `venue_people_exists` is true for 1 to
`min(n_people, 128)`, removed people included; `_name` and `_email` give a view into the state (empty for an unknown
person); `_count` is `n_people` as stored.

## Files

| File | Content |
|---|---|
| `venue_people.h` | state types, descriptor, selector functions |
| `src/venue_people_glue.h`, `.c` | the glue of runtime 5.2 (five fold thunks, tables, descriptor) |
| `src/venue_people_fold.c` | the five folds |
| `src/venue_people_select.c` | the selector functions |
| `tests/venue_people_bench.c`, `.h` | the bench shared by the tests (a test kit): Venue with the people catalog and this one system-scope instance |
| `tests/venue_people_module_test.c` | the descriptor and the plan |
| `tests/venue_people_fold_test.c` | one test per folded entry |
| `tests/venue_people_range_test.c` | unknown ids, long texts, tails that do not fit, a stored count past the array |
| `tests/venue_people_select_test.c` | every case of the old `people_select_test.c` and `holder` |
| `tests/venue_people_capacity_test.c` | 128 people, saturation, refold, facts applied twice |
| `tests/venue_people_fuzz.c` | up to 64 stored facts with extreme persons, lengths and counts against a model, then a refold |

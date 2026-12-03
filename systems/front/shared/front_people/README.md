# front.people

The system-scope selector of Front that copies Venue's people facts (`plan/wave5/port.md` sections 2.1, 4.1 shape D and
the T632a row of 11.3; rulings T1, AD1, AE4). It is fold-only: no handler, no read, no slot, no scratch. It gives
`notify_view` the names by person number that the old `alerttool` read from the people slice (`people_name`).

| Part | Content |
|---|---|
| module name | `front.people`; descriptor `front_people_module`; C prefix `front_people` (D50) |
| selector | `front.people` (`front_people_people`, 17,416 bytes: 128 records of 136 bytes, `n_people`, `n_rejected`), the one member of `front_people_state` |
| folds | `people.added`, `people.named`, `people.email_set`, `people.removed`, the entries of `front.foreign` (kinds `FRONT_FOREIGN_PEOPLE_ADDED`, `_NAMED`, `_EMAIL_SET`, `_REMOVED`) |
| reads | none |

## Fold rules

The rules and the record layout are those of `venue.people` (`systems/venue/shared/venue_people`), so the copy holds the
same records as its owner's list for the same facts. Front does not receive `people.rejected`, so that count in the
owner is not copied.

| Fact | Effect | Counted in `n_rejected` and nothing else changed |
|---|---|---|
| `people.added` | record `person` gets `number`, `active` 1, name and email from the tails (zero padded); an existing record has both replaced; `n_people` rises to `person` | `person` 0, above 128, or more than `n_people + 1`; a name or email above 64 bytes; a tail that is not name plus email |
| `people.named` | the name of a known person | an unknown person (0, above `n_people`, above 128); name above 64 bytes; a tail that is not the name |
| `people.email_set` | the email of a known person; an empty tail clears it | the same, for the email |
| `people.removed` | `active` 0 | an unknown person |

The count saturates at `UINT32_MAX`. A stored `n_people` above 128 never indexes past the array: every index is checked
against 128 first. Records are stored, so values are bounded in code (ruling T1).

A copy folds the fact of a refused step like any input (AE4): `a_refused_step_still_copies_the_fact`.

## Selectors

All take `const front_people_people *` and treat NULL as an empty list. `front_people_exists` is true for 1 to
`min(n_people, 128)`, removed people included; `_active` is true for an existing, not removed person; `_name` and
`_email` give a view into the state (empty for an unknown person); `_count` is `n_people` as stored. Front never looks a
person up by email, so `holder` and `by_email` of the owner are not copied.

## Files

| File | Content |
|---|---|
| `front_people.h` | state types, descriptor, selector functions |
| `src/front_people_glue.h`, `.c` | the glue of runtime 5.2 (four fold thunks, tables, descriptor) |
| `src/front_people_fold.c` | the four folds |
| `src/front_people_select.c` | the selector functions |
| `tests/front_people_bench.c`, `.h` | the bench shared by the tests (a test kit): Front with the notify catalog, `front.foreign`, a test-only refuser and this module |
| `tests/front_people_module_test.c` | the descriptor and the plan |
| `tests/front_people_fold_test.c` | one test per copied entry |
| `tests/front_people_refused_test.c` | `a_refused_step_still_copies_the_fact` for each entry, and that nothing else changes |
| `tests/front_people_range_test.c` | unknown ids, long texts, tails that do not fit, a stored count past the array |
| `tests/front_people_select_test.c` | the selectors |
| `tests/front_people_capacity_test.c` | 128 people, saturation, refold, facts applied twice |
| `tests/front_people_fuzz.c` | up to 64 stored facts with extreme persons, lengths and counts against a model, then a refold |

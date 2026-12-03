# caller

`caller.directory` is the generic pure module that keeps the server's directory of callers: which email belongs to
which person. It is fold only: one selector, `caller.emails`, folded from `caller.known`, `caller.gone` and
`rt.started`. It has no handler, no read, no scratch and emits nothing. The contract is `plan/wave5/host.md` (D12, D31,
section 2's row of `lib/mod/caller`, 3.5, 3.10, 4.8, 6.5, 11, the T555 row) and `plan/wave5/runtime.md` (4.7, 4.8, 5, 6);
the records are those of the merged catalog `lib/mod/caller/catalog`.

This is security state. An email that maps to the wrong person runs a tool call as someone else; an entry kept for a
person who is gone lets a removed staff member call tools. So the directory only ever holds what the last fact said
about a person and an email, never two entries for one person or one email, and never an empty email.

| Part | Content |
|---|---|
| module name | `caller.directory`; descriptor `caller_module` |
| folds | `caller.known`, `caller.gone`, `rt.started` into `caller.emails` |
| slots | 0 `caller.known`, 1 `caller.gone` |
| state | `caller_state`: one `caller_emails` of 18,448 bytes (`caller.h`) |
| scratch | none |

The module is pure: no writable data, no I/O, no call into another module, no allocation, no recursion. Its only
dependency besides the catalog is `lib/view/caller`, for `caller_email_equal`, the one equality the reader uses too.

## Who announces and who reads

| Who | What |
|---|---|
| the directory system (`people`) | emits `caller.known` for every add and email change, for every person with an email after every start (ruling N7), and as the answer to a `caller.ask`; emits `caller.gone` when an email is cleared or a person removed. It decides whether an email is valid (`people_email_ok`: 3 to 64 bytes, one `@`) and whether it is taken; the directory does not repeat that |
| `mcpserve.serve` (T553) | reads `caller.emails` by selector name, after `caller_admit` has admitted an email (`lib/view/caller`, which refuses the service's email before any lookup), and looks the email up; an email it does not find parks the call and sends `caller.ask` |

## The rules

| Record | Rule |
|---|---|
| `caller.known` with `person` 0, an empty email, or an email of more than 64 bytes | ignored and counted in `ignored`; nothing else changes, the person's old entry included |
| `caller.known`, a person with an entry | that entry is overwritten in place with the new email (stored as given, so a change of case is a change) |
| `caller.known`, no entry for the person, an entry holds the email | the email moves to the person: the holder's entry is overwritten in place; the holder has no entry now |
| `caller.known`, both exist and are different entries | the person's entry is overwritten in place and the holder's entry is removed; the entries after it move up |
| `caller.known`, neither exists, fewer than 256 entries | a new entry at the end |
| `caller.known`, neither exists, 256 entries | refused: nothing changes except `full`, which is counted. Nobody is evicted to make room |
| `caller.gone` for a person with an entry | the entry is removed; the entries after it move up and the vacated place is zeroed |
| `caller.gone` for a person without an entry (person 0 included) | nothing changes, not even a counter |
| `rt.started` | the whole state, counters included, is zero: the directory people re-send is folded again |

The same fact twice changes nothing the second time. The order of entries is the order of first announcement, with a
replaced entry keeping its place and a new person going last; a person gone and announced again goes last. The state
is a function of the stored records alone: no fold reads time, the head's number or anything outside its own state and
the record (host.md 3.10), and a refold from the journal gives the same bytes.

`conn` is not read: a `caller.known` that answers an ask and one that announces a person fold alike.

## Capacity: what full means

`caller.emails` holds at most 256 entries (`CALLER_EMAILS_CAP`) of at most 64 email bytes
(`CALLER_ENTRY_EMAIL_MAX`; `people` holds at most 128 people and 64-byte emails, so a real directory never fills).
Full means 256 entries. A `caller.known` that needs a new place then changes nothing but `full` (saturating at
`UINT32_MAX`); the caller whose email is not found is refused by `people` or parked until the call times out. A
`caller.known` that replaces or moves an entry needs no new place and is folded in full; moving an email between two
held people frees a place. `caller.gone` frees one. A directory full of people is never changed to admit a new one.

## Values read from records and from state (ruling T1, D31)

Every value is checked in code before use: `person` 0 and an email of 0 or more than 64 bytes are ignored; the email
length is compared with the tail the fold was given (`ev_bytes.len`), never trusted, so a record that states 10 email
bytes and carries 3 is ignored and counted without a byte read past the tail; `count` read from state is clamped to 256 and an
entry's `email_bytes` to 64 before any index or span is made. The counters saturate. A `caller.known` whose email is
over 254 bytes, or whose reserved field is not zero, is not a record of the catalog and never reaches the fold.

## Equality

Emails compare with `caller_email_equal` (`lib/view/caller`; today's `people_email_equal`): equal lengths, equal bytes,
the 26 ASCII letters without case, every other byte exactly, each byte at or above 0x80 included, no trimming, a NUL
is a byte. **Two empty emails compare equal there, so this module refuses an empty email itself, and a reader must
refuse an empty email before it scans**: the directory never holds one, so a scan with the empty email finds nobody
even without that, but the guard keeps the rule in the reader too. A reserved email (the service's) is held like any
other if `people` announces it; `caller_admit` refuses it before the directory is asked, so no lookup happens.

## How a reader looks an email up

The module gives no lookup function: the reader (`mcpserve.serve`, T553) writes it over the layout below, which
`tests/caller_descriptor_test.c` pins. Scan the entries from 0 to `min(count, 256)` and compare with
`caller_email_equal({email, min(email_bytes, 64)}, asked)`; the first match (there is only one) is the person. Read
nothing else as a person: `person` 0 never appears.

| Struct | Offset | Field | Meaning |
|---|---|---|---|
| `caller_emails` (18,448) | 0 | `count` u32 | entries held, 0..256 |
| | 4 | `full` u32 | `caller.known` refused for lack of a place, saturating |
| | 8 | `ignored` u32 | `caller.known` ignored for a value out of range, saturating |
| | 12 | `reserved` u32 | zero |
| | 16 | `entries[256]` | `caller_entry`, 72 bytes each; entries from `count` on are zero bytes |
| `caller_entry` (72) | 0 | `person` u32 | 1 to `UINT32_MAX` |
| | 4 | `email_bytes` u16 | 1..64 |
| | 6 | `email[64]` char | the email as announced, zero after `email_bytes` |
| | 70 | `reserved` u8[2] | zero |

The type is in `lib/mod/caller/caller.h`, not in the catalog (host.md lists "the directory's state type" in the
catalog's row, the merged catalog has none). `lib/mod` may depend on `lib/mod/*/catalog` only, so `mcpserve` cannot
include this header: it declares the same layout, or the catalog grows.

## Declaration

One instance per Front, in the `mcp` subsystem, no binds, no initial content, no scratch (`caller.directory` of
host.md 2.7). The subsystem catalog lists the `caller` library catalog's entries; the module's slots are
`caller.known` and `caller.gone`, resolved to those kinds.

## Files

| File | Content |
|---|---|
| `caller.h` | the state types and the descriptor |
| `src/caller_fold.c` | the three folds |
| `src/caller_rules.c`, `src/caller_rules.h` | finding, writing and removing entries; the admission of a record |
| `src/caller_glue.c`, `src/caller_glue.h` | the glue of runtime.md 5.2: thunks, tables, descriptor |
| `tests/caller_bench.*` | the test kit: one instance on the kit, records, direct fold calls, the reader's scan |
| `tests/caller_model.*` | the model: a list of person and email pairs in standard C |
| `tests/caller_*_test.c` | descriptor and layout, known, gone and restart, emails, capacity, ranges, sequences against the model |
| `tests/caller_fuzz.c` | generated sequences of stored `caller.known`, `caller.gone` and restarts against the model |

## Tests

| Rule | Test |
|---|---|
| a person announced again loses the old email; an email moves; the same fact twice | `a_person_announced_again_with_a_new_email_loses_the_old_one`, `an_email_announced_for_another_person_moves_to_that_person`, `the_same_known_twice_changes_nothing_the_second_time` |
| gone | `a_person_gone_is_removed_and_the_email_finds_nobody`, `gone_for_a_person_not_in_the_directory_changes_nothing` |
| empty email | `an_empty_email_is_never_admitted` |
| case and bytes | `an_email_differing_only_in_ascii_case_finds_the_same_person`, `an_email_differing_in_a_non_ascii_byte_finds_nobody`, `only_the_ascii_letters_compare_without_case` |
| reserved | `a_reserved_email_is_held_and_admission_refuses_it_first` |
| full | `the_257th_person_is_refused_and_counted`, `a_full_directory_evicts_nobody_to_admit` |
| T1 | `person_zero_is_never_admitted`, `an_email_past_64_bytes_is_ignored_and_counted`, `a_length_past_the_tail_changes_nothing_but_the_counter`, `a_count_past_the_capacity_in_the_state_is_read_as_the_cap`, `stored_extreme_records_refold_to_the_same_state` |
| function of the facts | `small_domain_sequences_equal_the_model`, `wide_domain_sequences_equal_the_model_through_the_cap`, the fuzz target |

## The fuzz target

`caller_fuzz` builds the kit once per process and keeps its state across inputs, reopening it when the journal is half
full. Each input is up to 12 operations: a `caller.known` (stored on and off, persons at the extremes, lengths 0 to
262, every byte value, reserved bytes set, ASCII case flips and the bytes next to the case range), a `caller.known`
folded directly with a declared length that disagrees with the tail, a `caller.gone`, a burst of up to 256 new people
(to reach the capacity), and `rt.started`. After each: the state equals the model, the guard bytes around the state
are untouched, the kit is not spoiled. At one input in eight no two entries share a person or an email under the
equality rule, none has an empty email, and everything past `count` is zero; at one in sixteen a refold of the journal
gives the same bytes.

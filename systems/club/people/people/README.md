# people: the people of the venue

The state module of the `people` subsystem: event types and payloads, the reactor that turns the four commands into
facts, the fold that builds the people slice from facts, the selectors other subsystems call, and builders for the
commands. Pure: no allocation, no globals, no recursion, no I/O. The contract is `plan/wave2/people.md`, with the
rulings of `plan/wave2.md` section 11.

## Values

- A person id is 1, 2, 3 ... in order of adding; 0 means nobody; ids are never reused.
- A name is 1 to 64 bytes of valid UTF-8 (no overlong form, surrogate or code point above U+10FFFF), no byte below
  0x20 and no 0x7F, and does not start or end with a space (`people_name_ok`).
- An email is 3 to 64 bytes in 0x21..0x7E with exactly one `@`, neither first nor last (`people_email_ok`). Two
  emails are equal when they have the same length and the same bytes after mapping `A`..`Z` to `a`..`z`. Emails are
  stored as given.
- An email belongs to at most one active person. A removed person keeps name and email; that email may then be given
  to an active person, and `people_by_email` no longer finds the removed person.

## Limits

- `PEOPLE_CAP` = 128 people ever added, removed ones included. The 129th `people.add` is refused with `FULL`.
- One `people_slice_t` is 17,416 bytes; zero bytes are the empty list. Person n sits in slot n - 1.
- Every reactor and selector call is O(`PEOPLE_CAP`).

## Events

Version 1 and rank 0 in every row; commands are `EV_EPHEMERAL`, facts `EV_DURABLE`. Fixed text fields are
NUL-padded: the value is the bytes before the first NUL, a full field has no terminator.

| id | name | payload | bytes |
|---|---|---|---|
| 0x0200 | `people.add` | `people_add_t`: `name_len`, `email_len`, 2 reserved, `text[68]` = name then email | 72 |
| 0x0201 | `people.rename` | `people_text_t`: `person`, 4 reserved, `text[64]` | 72 |
| 0x0202 | `people.set_email` | `people_text_t` (an empty email clears it) | 72 |
| 0x0203 | `people.remove` | `people_ref_t`: `person`, `reserved` | 8 |
| 0x0240 | `people.added` | `people_text_t` (the name) | 72 |
| 0x0241 | `people.named` | `people_text_t` | 72 |
| 0x0242 | `people.email_set` | `people_text_t` | 72 |
| 0x0243 | `people.removed` | `people_ref_t` | 8 |
| 0x0244 | `people.rejected` | `people_rejected_t`: `person`, `holder`, `command`, `reason`, `reserved` | 12 |

`people.add` with `name_len` 0 and an email takes the local part of the email (the bytes before `@`) as the name.

## Reactor

`people_react`, rank `CLUB_RANK_DOMAIN`, reads `CLUB_SLICE_PEOPLE` only, at most 2 facts per command. Facts copy
`corr` and `mono_ms` from the command. NULL arguments and other types give nothing; a command that does not decode
(wrong version) gives `people.rejected` `BAD_COMMAND` with person 0. Checks run in this order, the first failure
answers with one `people.rejected`:

| command | checks | success |
|---|---|---|
| add | `BAD_COMMAND` (reserved, lengths, bytes after the packed text), `BAD_NAME`, `BAD_EMAIL`, `EMAIL_TAKEN` (with `holder`), `FULL` | `added`, then `email_set` when there is an email |
| rename | `BAD_COMMAND`, `NO_PERSON`, `REMOVED`, `BAD_NAME` | `named`, nothing when the stored bytes are identical |
| set_email | `BAD_COMMAND`, `NO_PERSON`, `REMOVED`, `BAD_EMAIL`, `EMAIL_TAKEN` (another active person) | `email_set`, nothing when identical; a change of case is a change |
| remove | `BAD_COMMAND`, `NO_PERSON` | `removed`, nothing when already removed |

A repeated set therefore adds nothing to the log.

## Fold

`people_fold` on slice `CLUB_SLICE_PEOPLE`. `added` for ids 1 to `n_people + 1` (at most 128) fills the slot, keeps
the email and raises `n_people`; `named`, `email_set` and `removed` change one field of a known person. A fact for an
id out of range, and every `rejected`, is counted in `n_rejected` (saturating). Other types, wrong versions and NULL
change nothing. State facts applied twice give the bytes of once; the fold does not re-check text.

## Selectors

`people_by_email`, `people_exists` (removed people included), `people_active`, `people_name`, `people_email` (views
into the slice, valid until the next fold) and `people_count`. Iterate with
`for (id = 1; id <= people_count(s); id++)`.

## Builders

`people_make_add(cmd, email, name)` stores `name_len` 0 when the name is empty or equals the local part of the
email, and refuses values above 64 bytes, both values empty, or a stored name and email above 68 bytes together.
`people_make_rename`, `people_make_set_email` and `people_make_remove` build the other commands. Builders check sizes
only; the reactor checks content.

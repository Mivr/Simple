# caller: who the caller of a request is

`lib/view/caller` is the admission rule of the server (`plan/wave5/host.md` section 4.8, decisions D11 and D12,
review m4): from the caller check the edge stored in `http.received` (`caller_check`, `lib/mod/http/catalog`) and
the request's tail parts, it decides whether a tool call has a caller, and with which email. It decides exactly as
today's `systems/club/root/app/src/access.c` (`decide`, `admit_by_class`, `take_checked_identity`, `take_service`)
and `caller.c` (`find_caller`, `caller_name`, `local_part`) decide, with their texts byte for byte, and it fails
closed on every value a stored record may carry (ruling T1).

The library is pure: no writable data, no I/O, no allocation, no recursion. It uses `lib/base/core` and the `http`
and `caller` catalogs' types only. Every string it reads is a `core_str_t`; it reads no byte at or past `len`, and a
span with a NULL pointer and a length above 0 is unreadable (never an email, never equal to anything).

## The decision (`caller_admit`)

The input is the check block, the parts (`email`: the verified email, only on `OK`; `claim`: the unchecked claim,
only in log mode when not `OK`; `kid` is not read) and the service email of Front's server row. `parts` NULL reads
as three empty parts. The class is the class of the verdict (today's `tokencheck_class`: `ok` passes; `arg`,
`clock`, `no_keys`, `kid_unknown`, `internal` cannot be checked; `not_yet`, `expired` are stale; `email` has no
email; every other verdict, 16 to 255 included, is forged) and is used only when the stored `verdict_class` equals
it.

| Inputs | Kind | Refusal text | Email |
|---|---|---|---|
| `check` NULL, `checked` not 1, `present` not 1, or `mode` not 1 (enforce) or 2 (log) | `NONE` | no caller | none |
| enforce; class pass; identity 1 (email); email 1 to 254 bytes; not the service email in any ASCII case | `EMAIL` | none | the email |
| enforce; class pass; identity 1; the service email in any ASCII case | `REFUSED` | reserved email | none |
| enforce; class pass; identity 1; email empty, over 254 bytes or unreadable | `REFUSED` | no email | none |
| enforce; class pass; identity 1; usable email; service email unreadable (NULL with a length) | `REFUSED` | cannot check | none |
| enforce; class pass; identity 2 (service reader); service email 1 to 254 bytes | `SERVICE`, `reader` 1 | none | the service email |
| enforce; class pass; identity 2 and no usable service email, or identity 3 (other service) | `REFUSED` | other service | none |
| enforce; class pass; identity 0 or 4 to 255 (m4: none never passes) | `REFUSED` | no email | none |
| enforce; class forged | `FORGED` | empty (today: a bare 403) | none |
| enforce; class stale | `REFUSED` | expired | none |
| enforce; class no email | `REFUSED` | no email | none |
| enforce; class cannot check, or the stored class differs from the verdict's | `REFUSED` | cannot check | none |
| log; verdict above 15, stored class differs from the verdict's, or identity above 3 | `NONE` | no caller | none |
| log; verdict `ok`; identity 1; email 1 to 254 bytes | `EMAIL` | none | the email |
| log; verdict `ok`; identity other than 1 | `NONE` | no caller | none |
| log; verdict not `ok`; claim 1 to 254 bytes, whatever the class (forged included) and even the service email | `EMAIL` | none | the claim |
| log; verdict not `ok`; claim empty, over 254 bytes or unreadable | `NONE` | no caller | none |

`reserved` is zero, `reader` is 1 only for `SERVICE`, `refusal` is empty for `EMAIL`, `SERVICE` and `FORGED`, and
`email` is empty for every other kind; both spans always have a pointer. The email of a pass points into `parts` or
into `service_email`, never into the library.

The texts (`access.c` and `caller.c`):

| Name | Text |
|---|---|
| no caller | `Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in proxy.` |
| cannot check | `Refused: the server cannot check sign-ins right now. Try again in a minute.` |
| expired | `Refused: the sign-in has expired or is not valid yet. Sign in again, then retry.` |
| no email | `Refused: the sign-in carries no usable email address.` |
| other service | `Refused: this service token is not allowed here.` |
| reserved email | `Refused: this sign-in email is reserved for a service.` |

## The directory texts (`caller_refusal_text`)

| Reason | Text |
|---|---|
| 0: a server row without a directory | `Refused: this server has no people list.` |
| 1 `CALLER_BAD_EMAIL` | `Refused: the sign-in email cannot be used here.` |
| 2 `CALLER_FULL` | `Refused: the caller could not be added to the people list, because it is full.` |
| 3 `CALLER_NOT_ADDED`, and every reason 4 to 255 | `Refused: the caller could not be added to the people list.` |

It never returns NULL. `caller_verdict_word` gives today's `tokencheck_word`: `ok`, `arg`, `clock`, `shape`, `alg`,
`no_keys`, `kid_bad`, `kid_unknown`, `signature`, `internal`, `issuer`, `audience`, `times`, `not_yet`, `expired`,
`email` for 0 to 15 and `unknown` for 16 to 255.

## The name of a new caller (`caller_name`)

`Invoice reader` when `reader`, else the email's local part: the bytes before its LAST `@`, the whole email when it
has none (an empty name for an empty email or one that starts with its only `@`). The name is appended to `name`
all or nothing. False, and nothing written, when the name is longer than 64 bytes (`CALLER_NAME_MAX`), when `name`
is NULL or already overflowed, when the email is unreadable, or when the name does not fit the buffer (the buffer's
own rule: it is then marked overflowed and holds what it held). The directory decides whether the name is valid.

## Email equality (`caller_email_equal`, `caller_email_reserved`)

Today's `people_email_equal`: equal lengths and equal bytes, where the 26 ASCII letters compare without case and
every other byte, each byte at or above 0x80 included, compares exactly; no trimming. Two empty emails are equal
(so equality is reflexive and symmetric); today's `people_by_email` refuses an empty email before it compares, and
the directory (`lib/mod/caller`) must do the same. `caller_email_reserved` is the equality with the service email:
today's `is_reader_email` against the reader's address.

## What the library does not decide

The token itself (signature, issuer, audience, times, the email and client claims, whether the client id is the
reader's) is checked by `lib/edge/tokencheck` at the edge, which stores only the verdict, the class, the identity and
the parts. Whether an admitted email belongs to a person, and adding a new one, is the directory's (`caller.directory`
and the `people` subsystem of the directory system); "no people list" comes after the admission, as in today's
`find_caller`.

## Its users

- `lib/edge/access` (section 4.5): `caller_admit` on the check it built decides the forged refusal of enforce mode
  (kind `FORGED`, reason 3, 403 before origin, path and method); `caller_verdict_word` names the verdict in the access
  line.
- `lib/mod/mcpserve` (`mcpserve.serve`): `caller_admit` for every tool call before any argument is read, answering
  `refusal` for `NONE` and `REFUSED`; `caller_name` for the name in `caller.ask`; `caller_refusal_text` for a
  `caller.refused` reason and reason 0 when the server row has no directory.
- `lib/mod/caller` (`caller.directory`): `caller_email_equal` to compare a sign-in email with the directory's.

## Tests

`caller_admit_test` (every row of the decision table, every text byte for byte), `caller_closed_test` (all 256
values of `checked`, `present`, `mode`, `verdict` with every class, `verdict_class`, `identity`; NULL check, NULL
parts, unreadable spans), `caller_email_test`, `caller_name_test`, `caller_words_test`, and the fuzz target
`caller_admit_fuzz` over arbitrary check bytes and parts: a pass only from a well-formed check that today's rule
admits, the email of a pass is the span it came from, every refusal has its text, `caller_name` writes exactly the
expected name or nothing, equality is symmetric, reflexive, case-blind for ASCII letters only and equals the reserved
check.

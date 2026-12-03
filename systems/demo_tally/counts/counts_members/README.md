# counts.members

The sample's caller directory (`plan/wave5/host.md` 5.6, D12, N7): every well-formed email gets the next person number.
It answers each `caller.ask` routed from Front in the same step and adds a member only by folding its own `caller.known`
(rulings AE1, AE6).

| Part | Content |
|---|---|
| module name | `counts.members`; descriptor `counts_members_module` (`src/counts_members_glue.c`) |
| handles | `caller.ask` (with its tail: the email, then the name); `rt.started` |
| emits | `caller.known` (at most 1 per ask, at most 64 per start), `caller.refused` (at most 1 per ask) |
| selector | `counts.members` (`counts_members_book`: `count`, `ignored`, 64 members of 72 bytes, 4,616 bytes), folds `caller.known` |
| reads | `counts.members` |
| state | `counts_members_state`; no scratch |

A well-formed email is 1 to 64 bytes, every byte 0x21 to 0x7E, with exactly one `@` that is neither its first nor its last
byte. Two emails are the same by `caller_email_equal` (ASCII case ignored).

| Input | Rule |
|---|---|
| `caller.ask`, tail not `email_bytes + name_bytes` | nothing (D31; Front's deadline answers the parked call) |
| `caller.ask`, email not well-formed | `caller.refused {conn, email_bytes, CALLER_BAD_EMAIL}` with the email as given |
| `caller.ask`, email held by member `p` | `caller.known {conn, person p}` with the held spelling |
| `caller.ask`, 64 members | `caller.refused {CALLER_FULL}` with the email |
| `caller.ask` otherwise | `caller.known {conn, person count + 1}` with the email; the name part is not kept |
| `rt.started` | `caller.known {conn 0, person, email}` for every member, in book order (N7) |
| fold of `caller.known` | `person` equal to `count + 1`, `count` below 64, email well-formed and not held: appended. The same person with a held email: nothing. Anything else: `ignored` + 1, saturating |

The book is never emptied: members survive a start and are sent again after it. A refused step adds no member, because the
fold is of the module's own record (AE1); Front's parked call is answered from the routed refusal (AE5).

Values read from state are checked before use (ruling T1): `count` is clamped to 64 before it indexes, a member whose
`person` is 0 or whose `email_bytes` is 0 or above 64 is never matched and never sent, the tail is compared with the
declared lengths and never read past, and the fold compares its tail length with `email_bytes` itself.

The module is pure: no writable data, no I/O, no calls to other modules, no scratch.

## Files

| File | Content |
|---|---|
| `counts_members.h` | the book types and the descriptor |
| `src/counts_members_book.c` | the email shape, the held-member checks, the lookup |
| `src/counts_members_on.c` | the handlers of `caller.ask` and `rt.started`, the two emit helpers |
| `src/counts_members_fold.c` | the fold of `caller.known` |
| `src/counts_members_glue.h`, `src/counts_members_glue.c` | the glue of `runtime.md` 5.2 |
| `tests/members_bench.c`, `.h`, `tests/members_direct.c` | the bench on the kit, and a direct harness for a tail the kit refuses to deliver (a test kit) |
| `tests/members_ask_test.c` | new, held and full answers; the name is not kept; a tail unlike its parts |
| `tests/members_email_test.c` | every shape of a bad email, the limits that are good |
| `tests/members_fold_test.c` | the fold: another person number, held emails, the 64th member, saturation, a count past the book |
| `tests/members_start_test.c` | every member sent again after a start, garbage state skipped |
| `tests/members_refused_test.c` | a refused step adds no member (`a_refused_step_adds_no_member`) |
| `tests/members_fuzz.c` | folds up to 8 stored `caller.known` records with extreme persons and emails, then an ask, a start, a fold or a garbage book against a model |

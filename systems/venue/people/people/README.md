# people.people

The domain module of the `people` subsystem of the `venue` system (`plan/wave5/port.md` section 4.3). It decides the
four tools' typed requests, answers Front's caller questions in the same step, and keeps the caller directory of Front
current: it announces every email change and sends the directory again after every start. It replaces the reactor
`people_react`, the caller rules of `caller.c` and the builders of `people_make`.

| Part | Content |
|---|---|
| module name | `people.people`; descriptor `people_module` (`src/people_glue.c`) |
| handles | `people.add`, `people.update`, `people.remove`; `caller.ask`; `rt.started`, `clock.tick`; `people.added`, `people.email_set`, `people.removed` (the announcements) |
| emits | `people.added`, `named`, `email_set`, `removed`, `rejected`, `answered`, `seed_next`; `caller.known`, `gone`, `refused`; `clock.wake` |
| selector | `people.seed` (`people_seed`: `next`, `done`, `wake_s`, 12 bytes), folds `rt.started`, `people.seed_next`, `clock.tick` and `clock.wake` |
| reads | `people.seed`, and the system-scope `venue.people` (`venue_people`, T602b) |
| state | `people_state` (the seed alone); no scratch |

The module is pure: no writable data, no I/O, no calls into another module but the selector functions of
`venue_people`, no allocation, no recursion. The list itself lives in `venue.people`, folded from the external facts.

## Requests

Each request starts with the 32-byte `call_request`; a request whose `call` is outside its catalog ranges (a tool above
159, a caller outside 1 to 3, a reserved byte, a system outside 1 to 16, a slot outside 1 to 5, arguments above 65,472
bytes) is dropped with no answer (ruling AF2). Every other request ends with exactly one `people.answered`, emitted
last, which copies the request's `call` whole. A request whose tail is not its two parts, or a part above 64 bytes, is
refused `BAD_COMMAND` with person 0. The texts are checked as `people_react` checked them: `people_name_ok` (1 to 64
bytes of well-formed UTF-8, no control byte, no space at either end) and `people_email_ok` (3 to 64 bytes in 0x21 to 0x7E
with exactly one `@`, neither first nor last), byte for byte the old rules.

| Request | Rules, in order |
|---|---|
| `people.add` (name, email) | no name and no email: `BAD_NAME`; a name that fails: `BAD_NAME`; an email that fails: `BAD_EMAIL`; an active person holds the email (ASCII case ignored): `EMAIL_TAKEN` with the holder; `n_people` at 128 or more: `FULL`. Else `added` with id `n_people + 1` (a stored count is only compared, never added to before the check); an empty name means the email's local part |
| `people.update` (person, name, email, two given flags) | nothing given: `BAD_COMMAND`; no such person: `NO_PERSON`; removed: `REMOVED`. The email first when given: it fails: `BAD_EMAIL`; another active person holds it: `EMAIL_TAKEN`; the same bytes: nothing; else `email_set` (empty clears; a change of case is a change). A refusal stops. Then the name when given: it fails `BAD_NAME` (the `email_set` stays); the same bytes: nothing; else `named`. Any flag other than 0 is "given" |
| `people.remove` (person) | no such person: `NO_PERSON`; removed: unchanged; else `removed` |

A refusal emits `people.rejected` (person, holder, request kind, reason) and then `people.answered` outcome `REFUSED` with
the reason, the person and the holder; for `EMAIL_TAKEN` the answer's tail is the request's email. A change answers
`CHANGED` with the person (the new id for an add), a request that changed nothing `UNCHANGED`. The answer's `name_given`
and `email_given` are the update request's flags (0 and 0 for the others).

## The caller (`caller.ask`, in its own step)

Email first, name second in the tail. Parts above 254 and 64 bytes are dropped with no answer. In the order of today's
`caller.c`:

1. an active person holds the email: `caller.known` with the holder, the ticket's `conn` and the email as stored;
2. the email fails `people_email_ok`: `caller.refused` reason 1 with the email as given;
3. `n_people` at 128 or more, removed people counted: reason 2;
4. the add's own limits of `people_make_add`: a name above 64 bytes, or the stored name (empty when it equals the local
   part) and the email above 68 bytes together: reason 1 (the reader named `Invoice reader` with an email above 54 bytes);
5. else the add by the rules of `people.add`: a refusal emits `people.rejected` (request kind caller) and `caller.refused`
   reason 3; else `people.added` and `caller.known` with the ticket's `conn`.

Reasons 1 and 2 store no `people.rejected`, so `n_rejected` stays as the old one.

## The directory (ruling N7, the duty of T555)

The handlers of the facts run before the fact is folded (runtime decision 1), so each decides what the list will say
after it. `people.added` with an email that passes `people_email_ok` and for which no other active person with a lower
number holds it (the person `venue_people_by_email` will answer) sends `caller.known` (`conn` 0); a fact the list cannot
place (person 0, above 128 or past `n_people + 1`) sends nothing. `people.email_set` for a known person sends `known` in
the same case and otherwise `caller.gone`; `people.removed` sends `gone`. Person 0 is never sent. So `known(A,e)
known(B,e) gone(B)` cannot happen from this module.

The re-send is a conversation of shape B. The fold of `rt.started` sets `people.seed` to `{next 0, done 0}`; the handler
of `rt.started` sends the first batch and its own `people.seed_next {next, done}`, whose fold stores the position; each
`clock.tick` with `done` 0 sends the next batch. A batch is the 64 list positions from `next`: every active person whose
email passes the check and is the one `venue_people_by_email` answers. `done` is 1 when the batch reaches the end of the
list, `min(n_people, 128)`. A stored `next` past the list sends nothing and ends it; any `done` other than 0 ends it. A
refused step leaves the position as it was, so the next tick sends the same batch.

Wakes (perf-ticks K, P739): the seed is the module's only reason to be woken. After `rt.started`, and after each
`clock.tick` that sends a batch, the handler posts one `clock.wake` of 1 (`clockwake_after_start`, `clockwake_after_tick`)
while the re-send is not done, and none once its `seed_next` says `done`. A batch cut short by a failed emit posts 1 too,
so the same batch goes out at the next asked tick. A tick with `done` already set posts nothing. `wake_s` holds the least
wake since the last tick or start (cleared by both folds, lowered by the `clock.wake` fold). The bench opens with a start,
as every log does, and judges every step against the need: 1 while `done` is 0, none after.

## Values read from state (ruling T1)

`n_people` is compared with 128 before any addition and clamped to 128 before any index; every person number is checked
by `venue_people_exists`; every tail is compared with its declared parts before a byte is read; a stored `seed_next` is
folded as given and checked where it is read.

## Files

| File | Content |
|---|---|
| `people.h` | the seed state, the descriptor, `people_name_ok`, `people_email_ok` |
| `src/people_glue.h`, `src/people_glue.c` | the glue of runtime 5.2 |
| `src/people_text.c` | the name and email rules, the local part, byte equality |
| `src/people_call.c` | the call ranges, the tail split |
| `src/people_answer.c` | the emit helpers: rejected, answered, known, gone, added |
| `src/people_add.c`, `people_update.c`, `people_remove.c` | the three requests |
| `src/people_caller.c` | `caller.ask` |
| `src/people_announce.c` | the handlers of the facts |
| `src/people_seed.c` | the re-send and the seed fold |
| `tests/people_bench.*`, `people_direct.*` | the bench on the kit, with a refusing instance, and a direct harness for tails the kit refuses to deliver (test kits) |
| `tests/people_model.*`, `people_expect*.c` | the model of the fuzz target, in standard C |
| `tests/people_*_test.c` | add, update, remove, values, caller, announce, seed, stored, module, direct, wake cases |
| `tests/people_fuzz.c` | up to 12 stored facts with extreme fields, then up to 3 operations compared with the model, byte for byte |

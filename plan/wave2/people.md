# people: the people of the venue

*2026-11-29 · contract for T200 · state module `systems/club/people/people`, tool module
`systems/club/people/peopletool`*

## 1. Purpose and scope

The list of people of a small venue (staff and owners): an id, a display name, an optional sign-in email and an
active flag. `root` turns the signed-in caller's email into a person id (adding the person on first sight); other
subsystems store person ids and show names. Four tools list, add, update and remove people.

Out of scope: roles and permissions (everyone signed in may call every tool; no role field), phone numbers or other
contact data, erasing a person, reactivating a removed person, merging two people, any outside system (people are
not mirrored anywhere: every change is immediate and stays in `clubd`).

Assumptions: a few dozen people at a time; ids are never reused, so `PEOPLE_CAP` = 128 counts every person ever
added, removed ones included. With about 30 people today and about 15 new ones a year, 128 lasts six years or more.

## 2. Values

| value | rule | function |
|---|---|---|
| person id | `uint32_t`; 1, 2, 3 ... in order of adding; 0 means nobody; never reused | |
| name | 1 to `PEOPLE_NAME_BYTES` = 64 bytes of valid UTF-8 (no overlong form, no surrogate, nothing above U+10FFFF); no byte below 0x20 and no 0x7F; does not start or end with a space (0x20). 64 bytes hold 32 Cyrillic or 64 Latin letters. | `people_name_ok` |
| email | 3 to `PEOPLE_EMAIL_BYTES` = 64 bytes, every byte in 0x21..0x7E (printable ASCII, no space), exactly one `@`, which is neither the first nor the last byte | `people_email_ok` |
| email equality | same length, and bytes equal after mapping `A`..`Z` to `a`..`z`; every other byte compared exactly | |
| local part | the bytes of an email before its first `@` (the whole email when it has no `@`) | |

A value that does not fit is rejected, never truncated. An email belongs to at most one active person; a removed
person keeps the email it had, and that email may then be given to an active person. Emails are stored as given
(case kept) and compared as above.

## 3. Events

Version `PEOPLE_TYPE_VERSION` = 1 and rank 0 in every row. Payloads are little-endian with no implicit padding
(`_Static_assert`ed in `people.h`). A fixed text field (`people_text_t.text`, the slice's `name` and `email`) is
NUL-padded: the value is the bytes before the first NUL, a full field has no terminator, and every byte after the
first NUL is NUL.

| id | name | kind | payload | bytes | emitted by | consumed by |
|---|---|---|---|---|---|---|
| `CLUB_BASE_PEOPLE + 0x00` (0x0200) | `people.add` | command | `people_add_t` | 72 | `peopletool`, `root` (`people_make_add`) | `people_react` |
| `CLUB_BASE_PEOPLE + 0x01` (0x0201) | `people.rename` | command | `people_text_t` (name) | 72 | `peopletool` | `people_react` |
| `CLUB_BASE_PEOPLE + 0x02` (0x0202) | `people.set_email` | command | `people_text_t` (email; empty clears) | 72 | `peopletool` | `people_react` |
| `CLUB_BASE_PEOPLE + 0x03` (0x0203) | `people.remove` | command | `people_ref_t` | 8 | `peopletool` | `people_react` |
| `CLUB_BASE_PEOPLE + 0x40` (0x0240) | `people.added` | fact | `people_text_t` (name) | 72 | `people_react` | `people_fold` |
| `CLUB_BASE_PEOPLE + 0x41` (0x0241) | `people.named` | fact | `people_text_t` (name) | 72 | `people_react` | `people_fold` |
| `CLUB_BASE_PEOPLE + 0x42` (0x0242) | `people.email_set` | fact | `people_text_t` (email; empty: none) | 72 | `people_react` | `people_fold` |
| `CLUB_BASE_PEOPLE + 0x43` (0x0243) | `people.removed` | fact | `people_ref_t` | 8 | `people_react` | `people_fold` |
| `CLUB_BASE_PEOPLE + 0x44` (0x0244) | `people.rejected` | fact | `people_rejected_t` | 12 | `people_react` | `people_fold` |

No signals. Commands are `EV_EPHEMERAL`, facts `EV_DURABLE`.

### Payloads

| `people_add_t` (72) | offset | | `people_text_t` (72) | offset | | `people_rejected_t` (12) | offset |
|---|---|---|---|---|---|---|---|
| `name_len` (0..64) | 0 | | `person` | 0 | | `person` (the command's person; 0 for add) | 0 |
| `email_len` (0..64) | 1 | | `reserved[4]` (zero) | 4 | | `holder` (for `EMAIL_TAKEN`: the active person with that email; else 0) | 4 |
| `reserved[2]` (zero) | 2 | | `text[64]` | 8 | | `command` (the command's type id) | 8 |
| `text[68]`: name bytes, then email bytes, then zeros | 4 | | | | | `reason` (`people_reject_t`) | 10 |
| | | | | | | `reserved` (zero) | 11 |

`people_ref_t` (8): `person` at 0, `reserved` (zero) at 4.

**Why the add command is packed.** One 72-byte payload cannot hold a 64-byte name and a 64-byte email. So
`people.add` carries both in 68 shared bytes (`name_len + email_len <= 68`), and `name_len == 0` with an email
means "the name is the local part of the email". The facts carry each value in a field of its own. Every email
up to 64 bytes therefore fits with the name `root` gives it (the local part), and a tool whose name and email do
not fit together adds by email and renames right after (section 6).

### Rejection reasons

| code | name | meaning |
|---|---|---|
| 1 | `PEOPLE_REJECT_FULL` | `n_people == PEOPLE_CAP`: no id left |
| 2 | `PEOPLE_REJECT_BAD_COMMAND` | a reserved byte is not zero, a length is out of range, bytes after the packed text are not zero, or the command's version does not match its row |
| 3 | `PEOPLE_REJECT_BAD_NAME` | the name breaks the rule of section 2, a text field has a non-NUL byte after its first NUL, or `people.add` has neither name nor email |
| 4 | `PEOPLE_REJECT_BAD_EMAIL` | a non-empty email breaks the rule of section 2, or the field has a non-NUL byte after its first NUL |
| 5 | `PEOPLE_REJECT_EMAIL_TAKEN` | another active person has an equal email; `holder` names that person |
| 6 | `PEOPLE_REJECT_NO_PERSON` | `person` is 0 or above `n_people` |
| 7 | `PEOPLE_REJECT_REMOVED` | the person is removed and cannot be changed |

### Reactor `people_react`

Rank `CLUB_RANK_DOMAIN`, `in` = the four commands, `reads` = {`CLUB_SLICE_PEOPLE`} (it reads `slices[0]` only),
`emits` = the five facts, `max_emit` = `PEOPLE_MAX_EMIT` = 2. Every fact it emits is written with `ev_put` and copies
`corr` and `mono_ms` from the command. NULL `slices`, `slices[0]`, `e` or `out`, and any type that is not one of the
four commands, give nothing. A command whose payload does not decode (`ev_get` fails: wrong version) gives one
`people.rejected` with `BAD_COMMAND`, `person` 0.

Checks run in the order listed; the first failure emits one `people.rejected` and nothing else.

| command | checks in order | on success |
|---|---|---|
| `people.add` | `BAD_COMMAND` (reserved, `name_len > 64`, `email_len > 64`, `name_len + email_len > 68`, a non-zero byte in `text[name_len + email_len ..]`); `BAD_NAME` (both lengths 0, or `name_len > 0` and the name fails `people_name_ok`); `BAD_EMAIL` (`email_len > 0` and the email fails `people_email_ok`); `EMAIL_TAKEN` (an active person has an equal email); `FULL` | `people.added` {`n_people + 1`, the name, or the local part when `name_len == 0`}, then, when there is an email, `people.email_set` {same id, the email} |
| `people.rename` | `BAD_COMMAND` (reserved); `NO_PERSON`; `REMOVED`; `BAD_NAME` (bytes after the first NUL, empty name, `people_name_ok` fails) | nothing when the stored 64 bytes are identical, else `people.named` |
| `people.set_email` | `BAD_COMMAND` (reserved); `NO_PERSON`; `REMOVED`; `BAD_EMAIL` (bytes after the first NUL, or non-empty and `people_email_ok` fails); `EMAIL_TAKEN` (another active person, id not equal to `person`, has an equal email) | nothing when the stored 64 bytes are identical, else `people.email_set` (an empty email clears it; a change of letter case is a change) |
| `people.remove` | `BAD_COMMAND` (reserved); `NO_PERSON` | nothing when already removed, else `people.removed` |

The local part of a valid email is 1 to 62 bytes of printable ASCII without space, so it is always a valid name.

## 4. Slice

Slice id `CLUB_SLICE_PEOPLE` (4), one fold, struct `people_slice_t`, 17416 bytes. Zero bytes are the empty list.

| struct | fields | bytes |
|---|---|---|
| `people_person_t` | `id` (0: slot unused), `active` (1 active, 0 removed), `reserved[3]` (zero), `name[64]`, `email[64]` | 136 |
| `people_slice_t` | `person[PEOPLE_CAP]` (person id n in slot n-1), `n_people` (the highest id given, which is the number ever added), `n_rejected` | 128 x 136 + 8 = 17416 |

Full: `people.add` is rejected with `FULL` once `n_people == 128`; removing people does not free ids. The slice
ids `CLUB_SLICE_PEOPLE + 1 .. + 3` stay unused.

### Fold `people_fold`

`in` = the five facts. NULL arguments, other types and payloads that do not decode change nothing. "Counted" means
`n_rejected` is increased by one, saturating at `UINT32_MAX`.

| fact | effect |
|---|---|
| `people.added` | for `1 <= person <= n_people + 1` and `person <= PEOPLE_CAP`: slot `person - 1` gets `id = person`, `active = 1`, `reserved` zero, `name` = the 64 text bytes; `email` is not touched; `n_people = max(n_people, person)`. Otherwise counted. |
| `people.named` | for `1 <= person <= n_people`: `name` = the 64 text bytes. Otherwise counted. |
| `people.email_set` | for `1 <= person <= n_people`: `email` = the 64 text bytes. Otherwise counted. |
| `people.removed` | for `1 <= person <= n_people`: `active = 0`. Otherwise counted. |
| `people.rejected` | counted. |

Each state fact applied twice gives the same bytes as once. The fold does not re-check text: the reactor is the
only source of facts.

### State of one person

| state | input | output | next |
|---|---|---|---|
| none (id `n_people + 1`) | valid `people.add`, email free, room | `added` (+ `email_set`) | active |
| none | `people.add` with a taken email / no room | `rejected` `EMAIL_TAKEN` / `FULL` | none |
| active | `rename` / `set_email` with new bytes | `named` / `email_set` | active |
| active | `rename` / `set_email` with the stored bytes | nothing | active |
| active | `set_email` equal to another active person's | `rejected` `EMAIL_TAKEN` | active |
| active | `remove` | `removed` | removed |
| removed | `rename`, `set_email` | `rejected` `REMOVED` | removed |
| removed | `remove` | nothing | removed |
| unknown id | `rename`, `set_email`, `remove` | `rejected` `NO_PERSON` | unknown |

## 5. Public functions (`people.h`)

`people_module`: name `"people"`, the nine type rows, the fold and the reactor above.

| function | returns |
|---|---|
| `people_type(id)` | the type row with that id, or NULL |
| `people_by_email(s, email)` | the id of the active person whose email equals `email` (section 2); 0 for a NULL slice, an empty email, an email above 64 bytes, a NULL `ptr` with `len > 0`, or no match |
| `people_exists(s, person)` | true when `1 <= person <= n_people` (removed people included); false for 0 and a NULL slice |
| `people_active(s, person)` | true when the person exists and is active |
| `people_name(s, person)` | the stored name as a view into the slice (removed people included); `len` 0 for 0, an unknown id or a NULL slice. Valid until the slice is next folded. |
| `people_email(s, person)` | the stored email, same rules; `len` 0 when the person has none |
| `people_count(s)` | `n_people`; 0 for NULL. Iterate in id order with `for (id = 1; id <= people_count(s); id++)`. |
| `people_name_ok(name)`, `people_email_ok(email)` | the rules of section 2 (both false for an empty value or a NULL `ptr`) |
| `people_make_add(cmd, email, name)` | builds `people.add` with `ev_put` (header fields zero). The name is stored with `name_len` 0 when it is empty or byte-equal to the local part of `email`. False, and `*cmd` untouched, when `cmd` is NULL, a value has a NULL `ptr` with `len > 0`, `email.len > 64`, `name.len > 64`, both are empty, or the stored name and the email together exceed 68 bytes. Content is not validated: the reactor does that. |
| `people_make_rename(cmd, person, name)` | builds `people.rename`; false for NULL `cmd`, a NULL `ptr` with `len > 0`, or `name.len > 64` |
| `people_make_set_email(cmd, person, email)` | builds `people.set_email`; empty email allowed (clears); false as above |
| `people_make_remove(cmd, person)` | builds `people.remove`; false only for NULL `cmd` |

`people_fold` and `people_react` are public so tests and the module table can name them.

**How `root` (T204) uses it.** For a caller with email `e`: `id = people_by_email(slice, e)`. When 0, call
`people_make_add(&cmd, e, local part of e)` and submit it: `people.added` gives the new id; `people.rejected`
(`BAD_EMAIL`, `FULL`) or a false `people_make_add` (email above 64 bytes) means the call is refused. A removed
person's email is no longer found, so that caller is added as a new person (question 1).

## 6. Tools (`peopletool`)

`peopletool_toolset`: name `"people"`, the four tools in this order, `ctx_bytes = sizeof(peopletool_ctx_t)`,
`bind` copies `*env` into `ctx->env` and returns true (false for NULL arguments). Each call reads the slice with
`club_slice(&ctx->env, CLUB_SLICE_PEOPLE)` and submits with `club_submit` into a buffer of 8 facts.

### Common rules

- Checks run in this order: context or slice NULL; `args` neither absent nor an object; an unknown key; then the
  arguments in schema order. Absent `args` is `{}`.
- `name` and `email` are trimmed of ASCII whitespace (`core_str_trim`) before any check.
- A tool error sets `*is_error` and writes one line without a newline. A refusal by the reactor is not a tool
  error: `*is_error` stays false. `call` returns false only when `text` overflowed.
- After a command, the outcome is: refused when a `people.rejected` fact came back, changed when any other fact
  came back, no change when none came back.
- A person line is `person <id>: <name>; email <email>; active` or with `no email` instead of `email <email>`, and
  `removed` instead of `active`. Every line of the output, the first included, ends with `\n`.
- Refusal lines: `FULL`: `Refused: the list of people is full (128 people, removed ones included).`;
  `EMAIL_TAKEN`: `Refused: the email <email> already belongs to person <holder>.` followed by the holder's line;
  `NO_PERSON`: `Refused: there is no person <id>.`; `REMOVED`: `Refused: person <id> is removed and cannot be
  changed.` followed by the person's line; `BAD_NAME`: `Refused: the name is not valid.`; `BAD_EMAIL`: `Refused:
  the email is not valid.`; any other code: `Refused: the change was not understood.` (`<email>` is the argument
  after trimming.)

| tool error | message |
|---|---|
| context or slice NULL | `the list of people is not available` |
| `args` not an object | `arguments must be an object` |
| `club_submit` not `CLUB_SUBMIT_OK` | `the change could not be recorded` |
| `name` absent (add) | `name is required` |
| `name` not a string | `name must be a string` |
| `name` empty or above 64 bytes | `name must be 1 to 64 bytes (about 32 Cyrillic letters)` |
| `name` fails `people_name_ok` | `name must be valid UTF-8 without control characters` |
| `email` not a string | `email must be a string` |
| `email` above 64 bytes | `email must be at most 64 bytes` |
| `email` non-empty and fails `people_email_ok` | `email must look like name@example.com: printable ASCII, no spaces, exactly one @` |
| `person` absent | `person is required` |
| `person` not an integer from 1 to 4294967295 (a fraction, string, null, bool or out of range) | `person must be an integer from 1 to 4294967295` |
| `include_removed` not a bool | `include_removed must be true or false` |

### `list_people`

- Title `List people`. Flags `MCP_TOOL_READ_ONLY | MCP_TOOL_IDEMPOTENT`. Submits nothing.
- Description: `Lists the people of the venue (staff and owners) in id order, one line each: id, name, email (or
  no email) and whether the person is active or removed. Removed people are left out unless include_removed is
  true. Use the ids with update_person and remove_person. Read-only.`
- Schema: `{"type":"object","properties":{"include_removed":{"type":"boolean","default":false,"description":"Also
  list removed people."}},"additionalProperties":false}`
- Unknown key: `unknown argument; the argument is include_removed`.
- Output without removed: `Active people: <a>.` then the active people. With: `People: <n> (<a> active, <r>
  removed).` then everyone. Largest output: 128 lines of at most 158 bytes, about 20 KB.

```
Active people: 2.
person 1: Ana Example; email ana@example.com; active
person 3: Иван Пример; no email; active
```

### `add_person`

- Title `Add a person`. Flags 0.
- Description: `Adds a person (a staff member or an owner) to the venue's list of people and returns the new id.
  name is required: at most 64 bytes, about 32 Cyrillic letters. email is optional: the address the person signs
  in with, at most 64 ASCII bytes; leave it out for people who never sign in. An email can belong to only one
  active person, whatever the case of its letters. People who sign in for the first time are added automatically,
  so use this for people who do not sign in, or to add someone before their first sign-in. The change is immediate
  and stays inside this server.`
- Schema: `{"type":"object","properties":{"name":{"type":"string","description":"Display name, for example Ana
  Example."},"email":{"type":"string","description":"Sign-in email address; leave out when the person does not sign
  in."}},"required":["name"],"additionalProperties":false}`
- Unknown key: `unknown argument; the arguments are name and email`. An empty `email` (after trimming) means none.
- Commands: `people_make_add(email, name)`. When that is false although both values passed the checks (they do not
  fit together), it submits `people_make_add(email, empty)` and, after its `people.added`, `people_make_rename(id,
  name)`. The outcome is that of `people.add`.
- Output: `Added.` then the new person's line as it now is; or a refusal line.

```
Added.
person 4: Mira Example; email mira@example.com; active
```
```
Refused: the email ana@example.com already belongs to person 1.
person 1: Ana Example; email ana@example.com; active
```

### `update_person`

- Title `Update a person`. Flags `MCP_TOOL_IDEMPOTENT`.
- Description: `Changes the name or the sign-in email of an active person, given by id (see list_people). Give name
  to rename; give email to set the address, or an empty string to clear it; give both to change both. An email can
  belong to only one active person. Removed people cannot be changed. The change is immediate and stays inside this
  server.`
- Schema: `{"type":"object","properties":{"person":{"type":"integer","minimum":1,"description":"The person's
  id."},"name":{"type":"string","description":"New display name."},"email":{"type":"string","description":"New
  sign-in email; an empty string clears it."}},"required":["person"],"additionalProperties":false}`
- Unknown key: `unknown argument; the arguments are person, name and email`. Neither `name` nor `email` given:
  tool error `give name, email or both`.
- Commands: `people.set_email` first when `email` is given; if it is refused, stop. Then `people.rename` when
  `name` is given.
- Output: the first refusal line; otherwise `Updated.` when a command changed something, else `No change.`; then
  the person's line as it now is.

```
Updated.
person 3: Иван Пример; email ivan@example.com; active
```
```
Refused: person 2 is removed and cannot be changed.
person 2: Old Example; email old@example.com; removed
```

### `remove_person`

- Title `Remove a person`. Flags `MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT`.
- Description: `Removes a person, given by id, from the list of active people. The person is not erased: the id
  and the name stay, so older records still show who it was, and list_people shows the person as removed when
  include_removed is true. A removed person cannot be changed or brought back, and their email no longer finds
  them: if they sign in again they are added as a new person. The change is immediate and stays inside this
  server.`
- Schema: `{"type":"object","properties":{"person":{"type":"integer","minimum":1,"description":"The person's
  id."}},"required":["person"],"additionalProperties":false}`
- Unknown key: `unknown argument; the argument is person`.
- Commands: `people.remove`.
- Output: `Removed.` or `Already removed.`, then the person's line; or `Refused: there is no person <id>.`

```
Removed.
person 2: Old Example; email old@example.com; removed
```

## 7. Tests

`people` (through `people.h` only; every fixture value invented):

- layout: size and every offset of the four payloads, `people_person_t` and `people_slice_t`; the type rows (ids,
  classes, sizes, names) pass `ev_table_check`.
- fold, one test per fact: `added` creates the record and raises `n_people`; `added` for `n_people + 2`, for 0 and
  for 129 is counted and changes nothing else; `named`, `email_set` (set and clear), `removed` change one field;
  each of them for an unknown id is counted; `rejected` is counted and saturates; other types, a wrong version and
  NULL change nothing.
- reactor, one test per command and per rejection reason in section 3, in the stated order (a command breaking two
  rules gets the first reason); `add` without name derives the local part; `add` with email emits two facts in
  order; `rename` / `set_email` with the stored bytes and `remove` of a removed person emit nothing; `set_email`
  to the person's own email in other case emits `email_set`; `set_email` to the email of a removed person is
  accepted; `EMAIL_TAKEN` carries `holder`; facts copy `corr` and `mono_ms`; a wrong version gives `BAD_COMMAND`.
- values: `people_name_ok` (64-byte Cyrillic name ok, 65 bytes no, overlong, surrogate, control byte, leading and
  trailing space); `people_email_ok` (3 and 64 bytes ok, 65 no, space, no `@`, two `@`, `@` first or last, a byte
  of 0x80); email equality is case-insensitive on ASCII only.
- selectors: `people_by_email` ignores removed people, finds in other case, returns 0 for empty, NULL and 65-byte
  input; `people_exists` / `people_active` / `people_name` / `people_email` for 0, a removed person and an unknown
  id; iteration in id order.
- builders: `people_make_add` stores `name_len` 0 for the local part, accepts a 64-byte email with its local part,
  refuses both empty, 65-byte values and a 40-byte name with a 40-byte email; the other builders' limits.
- capacity: the 128th add succeeds with id 128, the 129th is `FULL`; removed people still count.
- idempotent set: `named`, `email_set` and `removed` applied twice leave the slice byte-identical.
- replay: the facts produced by a script of adds, renames, email changes, removals and rejections, folded into a
  zeroed slice, give the bytes the live run built.
- runtime: a wiring of `people_module` passes `rxwire_validate`; through `rx`, `add` then `remove` leaves the
  expected slice and logs exactly the facts.
- fuzz (`c_fuzz`): arbitrary 72-byte payloads under each command type through `people_react` and `people_fold`;
  afterwards every stored name and email passes its rule and no two active people have equal emails.

`peopletool` (through `peopletool.h`, with a fake `club_env_t` whose `submit` runs `people_react` and
`people_fold`): each tool's normal output, each refusal line, each tool error in check order, the two-command add
when name and email do not fit together, `update_person` stopping after a refused email, `list_people` with and
without removed people, and the largest list fitting a 32 KB text buffer. A `c_fuzz` target feeds arbitrary
JSON arguments to each of the four tools.

## 8. Implementation tasks

| task | paths | depends on |
|---|---|---|
| people state module | `systems/club/people/people/**` | `kit`, `lib/rt/ev`, `lib/rt/rxwire`, `lib/base/core`; tests also `lib/rt/rx`, `lib/rt/elog`, `lib/rt/rxindex` |
| people tools | `systems/club/people/peopletool/**` | the state module's header (can start on the stub), `kit` (`club_slice`, `club_submit` from T204), `lib/fmt/mcp` with tool flags (T201), `lib/fmt/jdom` |

The tool table needs the `flags` field of T201; until it lands the stub table stays empty (`n_tools` 0).

## 9. Open questions for the lead

1. **A removed person signs in again.** Recommended: their email no longer finds them, so `root` adds a new person
   with a new id (the old records keep the old id and name); keeping people out is the sign-in proxy's job, as
   there are no roles. The alternative, refusing such callers, needs `people_by_email` to see removed people and a
   way to reactivate, which nobody asked for.
2. **A refusal is not a tool error.** Recommended for every subsystem: `Refused: ...` answers keep `isError` false,
   and only bad arguments and failures set it, as section 8 of `wave2.md` separates them. All subsystems should do
   the same.
3. **`people_exists` counts removed people.** Recommended: yes, so records about a removed person still resolve;
   a subsystem that must not take a removed person for new work calls `people_active`.

# lib/edge/tokencheck

The edge's check of the sign-in proxy's identity token: an RS256 signature against the keys of the `signin.keys`
records, then issuer, audience, the time claims and the caller's identity (a person's email or, for a token without
`email`, a service token's client id in `common_name`). It is a copy of `systems/club/access/tokencheck` under the
prefix `edgetoken_`; the changes in behaviour are where the keys come from and how their age is known (see "Differences
from today's module").
Pure: the clock is an argument, no I/O, no allocation, no recursion, no writable static data.

Contract: `plan/wave5/host.md` section 2.2 (the `lib/edge/tokencheck` row), D11, D25, D28, 3.7, 4.5 and 8; rulings
U1 to U4 of `plan/wave5/rulings.md` (the declaration, the issuer match, the key age, the one accepted difference),
AF1 and AG4 (the key age counted by ticks, refused at 86,400 s; task T544b).
Its one caller is `lib/edge/access` (T545).

Dependencies: `lib/fmt/claims` (split, base64url, one member of header or payload), `lib/io/rs256` (the signature),
`lib/fmt/keyset` (`keyset_find`, `keyset_kid_ok`, `keyset_issuer_host`, the 656-byte key record),
`lib/mod/signin/catalog` (`signin_store`, the state of the selector `signin.keys`).

## `edgetoken_run(input, scratch, scratch_cap, out)`

`input` holds the token, the `signin.keys` records (`const signin_store *`, as the edge's keys reader returns them),
the configuration and the clock (`now_utc`, whole seconds). `*out` is zeroed first (when not NULL). Then the first
failing row is the verdict:

| Row | Verdict | Number | Class | When |
|---|---|---|---|---|
| 0a | `EDGETOKEN_E_ARG` | 1 | uncheckable | `input`, `input->keys`, `input->config`, `scratch` or `out` NULL; `scratch_cap < EDGETOKEN_SCRATCH_BYTES`; `!edgetoken_config_ok(input->config)` |
| 0b | `EDGETOKEN_E_CLOCK` | 2 | uncheckable | `now_utc <= 0` |
| 1 | `EDGETOKEN_E_SHAPE` | 3 | forged | `claims_split` refuses the token (over 8,192 bytes, not two dots, a byte outside `A-Z a-z 0-9 - _`, empty header or payload); empty signature; the header is not one JSON object; `alg` twice; a member `crit` of any value |
| 2 | `EDGETOKEN_E_ALG` | 4 | forged | `alg` missing, not a string, or not exactly `RS256` after unescaping |
| 3 | `EDGETOKEN_E_NO_KEYS` | 5 | uncheckable | the records' `issuer_bytes` above 253, or `issuer[0 .. issuer_bytes)` not byte-equal to the host `keyset_issuer_host` takes from `config->issuer`; `store.n_keys` 0 or above 4; `age_known` not 1; `age_s` 86,400 or more |
| 4a | `EDGETOKEN_E_KID_BAD` | 6 | forged | `kid` missing, twice, not a string, over 128 bytes, or not `keyset_kid_ok` |
| 4b | `EDGETOKEN_E_KID_UNKNOWN` | 7 | uncheckable | `keyset_find` finds no record with that `kid` (it skips a record whose `kid_len` is above 128 or whose `key.n_len` is above 512) |
| 5 | `EDGETOKEN_E_SIGNATURE` | 8 | forged | the signature segment does not decode or is over 512 bytes; `rs256_verify` over `header.payload` is `RS256_E_LENGTH`, `_BAD` or `_KEY` (a damaged modulus or exponent of a found record is `_KEY`) |
| 5' | `EDGETOKEN_E_INTERNAL` | 9 | uncheckable | `rs256_verify` is `RS256_E_MEMORY`, `_CRYPTO` or `_ARG` (a defect: the work memory is always `RS256_WORK_BYTES`) |
| 6 | `EDGETOKEN_E_SHAPE` | 3 | forged | the payload is not one JSON object (no payload byte is parsed before the signature holds) |
| 6 | `EDGETOKEN_E_ISSUER` | 10 | forged | `iss` missing, twice, not a string, over 261 bytes, or not byte-equal to `config->issuer` |
| 7 | `EDGETOKEN_E_AUDIENCE` | 11 | forged | `aud` missing, twice, neither a string nor an array of strings, or without `config->audience` |
| 8a | `EDGETOKEN_E_TIMES` | 12 | forged | `exp` missing, twice or not an integer (a string, a fraction, an exponent, above `INT64_MAX`); `nbf` twice or not an integer |
| 8b | `EDGETOKEN_E_NOT_YET` | 13 | stale | `nbf` present and `now_utc < nbf - 60` |
| 8c | `EDGETOKEN_E_EXPIRED` | 14 | stale | `now_utc >= exp + 60` |
| 9a | `EDGETOKEN_E_EMAIL` | 15 | no email | `email` present but twice, not a string, empty, over 254 bytes, a byte below 0x21 or equal to 0x7F, or no `@` (`common_name` is then never read) |
| 9b | `EDGETOKEN_E_EMAIL` | 15 | no email | `email` absent and `common_name` missing, twice, not a string, empty, over 128 bytes, or a byte outside 0x21..0x7E |
| | `EDGETOKEN_OK` | 0 | pass | with `email`: `out->identity` `EDGETOKEN_IDENTITY_EMAIL` (1), `out->email` NUL-terminated, `email_len` bytes; without: `EDGETOKEN_IDENTITY_SERVICE` (2), `out->client_id` NUL-terminated, `client_id_len` bytes, `out->email` empty |

Classes: `EDGETOKEN_PASS` 0, `EDGETOKEN_FORGED` 1, `EDGETOKEN_UNCHECKABLE` 2, `EDGETOKEN_STALE` 3,
`EDGETOKEN_NO_EMAIL` 4; `edgetoken_class` of any value outside 0..15 is `FORGED`. Words (`edgetoken_word`): `ok`,
`arg`, `clock`, `shape`, `alg`, `no_keys`, `kid_bad`, `kid_unknown`, `signature`, `internal`, `issuer`, `audience`,
`times`, `not_yet`, `expired`, `email`, and `unknown` for any other value. Every number is stored in events
(`caller_check.verdict`, `verdict_class`, `identity`, `times`; D11) and is frozen; `edgetoken_numbers_test` pins each
by number and checks the words and classes against `lib/view/caller`.

Values are compared after JSON unescaping, as `claims` reads them. Header members not named here (`typ`, `jku`,
`x5u`, an embedded `jwk`) are ignored: only the records decide which key verifies. `iat` is not read. The time
comparisons cannot overflow: `exp` near `INT64_MAX` and `nbf` near `INT64_MIN` are tested before the 60-second
allowance is added. The key age is a count the store carries, compared as it is, with no arithmetic and no clock.

What leaves the function: the verdict; `out->kid`/`kid_len` from row 4a on when the kid is well formed (also with
`KID_UNKNOWN`); `exp_utc`, `nbf_utc` and the bits of `times` from row 8 on, each as it was read; on `OK` the identity
with the email or the client id (never both). On every other verdict `identity` is `EDGETOKEN_IDENTITY_NONE` (0) and
`email`, `client_id` are all zero. Nothing else of the token.

`times`: bit `EDGETOKEN_HAS_EXP` (1) `exp` was read into `exp_utc`; bit `EDGETOKEN_HAS_NBF` (2) `nbf` was read into
`nbf_utc`. A time whose bit is 0 is 0.

## The key records (`signin.keys`)

The records are `signin_store` (2,904 bytes): the issuer's host (`issuer_bytes`, `issuer[253]`), the key age
(`age_known` at 2, `age_s` at 4) and a `keyset_store_t` (`n_keys`, `fetched_utc`, four 656-byte `keyset_key_t`).
They are stored state (ruling T1), so every length and count is bounds-checked before use: `issuer_bytes` above 253
is `NO_KEYS` and the issuer field is never read past 253 bytes; `n_keys` above 4 is `NO_KEYS`; `keyset_find` reads
only records below `n_keys` and skips a record whose `kid_len` or `key.n_len` is out of bounds; `rs256_verify`
refuses any other damaged key (`RS256_E_KEY`); any `age_known` other than 1 and any `age_s` of 86,400 or more is
`NO_KEYS`.

The issuer match (U2): the stored host is compared byte for byte, no case folding, with the host
`keyset_issuer_host` takes from `config->issuer` (the part after `https://`). That is the form `signin.issuer` and
`signin.keys_fetched` carry (host.md 3.7 and 4.13); `keyset_issuer_host` accepts only lower-case hosts and today's
`keysync` folds no case. `edgetoken_config_ok` refuses any issuer `keyset_issuer_host` refuses, so a running check
always has a host to compare.

The key age (U3 as ruling AF1 revises it): the fold of `signin.keys` (T559) sets `age_s` to 0 and `age_known` to 1
when it takes a fetch, adds `1 + missed` to `age_s` at every `clock.tick` (saturating), and empties the store at
`rt.started`, so a zero store has `age_known` 0. The check trusts the keys only when `age_known` is exactly 1 and
`age_s` is below `EDGETOKEN_KEYS_MAX_AGE_S` (86,400 s); anything else is `NO_KEYS`. No wall-clock stamp is compared:
a clock set back keeps no old key trusted and a clock set forward ends no trust early. `store.fetched_utc` is the
head time of the fetch record, kept for people; the check never reads it.

## Limits and memory

`EDGETOKEN_SKEW_S` 60, `EDGETOKEN_KEYS_MAX_AGE_S` 86,400, a token of at most 8,192 bytes (`claims`), a kid of at
most 128 bytes, an `iss` of at most 261 (`EDGETOKEN_ISSUER_MAX`), an email of at most 254 (`EDGETOKEN_EMAIL_BYTES`
255 with the NUL), a client id of at most 128 (`EDGETOKEN_CLIENT_ID_BYTES` 129), an audience of 1 to 128 bytes of
0x21..0x7E (`EDGETOKEN_AUDIENCE_MAX`), a signature of at most 512 bytes, at most 4 keys.

`EDGETOKEN_SCRATCH_BYTES` (37,376), best aligned to 16:

| Bytes | Use |
|---|---|
| 0 .. 12,288 | `claims` scratch: the decoded segment, then jpull's string scratch |
| 12,288 .. 12,800 | the value room: `alg`, `kid`, the decoded signature, then `iss`, then `email`, then `common_name` |
| 12,800 .. 37,376 | `rs256` work memory (`RS256_WORK_BYTES`) |

After every verdict from row 1 on, `scratch[0 .. EDGETOKEN_SCRATCH_BYTES)` is set to zero before the function
returns, so no decoded segment, claim or signature stays in the caller's memory. For rows 0a and 0b nothing is
written but `*out` (today's README says "from row 0b on"; today's code and tests leave the scratch untouched on
`CLOCK`, and so does this copy). Bytes after `EDGETOKEN_SCRATCH_BYTES` are never written. The token bytes are the
caller's and are not written: zeroing them is the edge's job (host.md 4.5), as today. `edgetoken_result_t` is 536
bytes; the function's own frame holds only pointers and lengths.

## What the caller must guarantee

- `rs256_verify` installs mbedTLS's global allocator hooks: `edgetoken_run` must never run between a `tls_stream`
  connect and its close (`lib/io/rs256/README.md`). The socket driver calls the edge only in its own turn, never
  inside a step and never while an outgoing request is queued (D13).
- `input->keys` points at a whole `signin_store` (2,904 bytes) that does not change during the call, `token.ptr` at
  `token.len` readable bytes, `scratch` at `scratch_cap` writable bytes, and `out` does not overlap any of them.
- The configuration is `ACCESS_ISSUER` and `ACCESS_AUDIENCE`; the clock is the wall clock in whole seconds, 0 or
  below when unknown.

## What the caller must do itself

- Decide by class and mode (`lib/view/caller`, `caller_admit`): only `PASS` admits in enforce mode.
- The unchecked email claim that D11 stores in log mode when the verdict is not `OK` is the edge's to read
  (T545), as it is `caller.c`'s today: this check returns the email only on `OK`.
- Zero the token bytes in its own buffer (host.md 4.5), and ask for keys (`signin.keys_wanted`) on `NO_KEYS` or
  `KID_UNKNOWN` (`signin.check`, T559).

## Differences from today's module

1. The key source: today's `keywire_store_t *keys` argument is the `signin_store` records in `input->keys`; row 3
   also refuses records of another issuer (U2), with today's verdict for an empty store.
2. The prefix and the declaration (U1): `tokencheck_` is `edgetoken_`, `TOKENCHECK_` is `EDGETOKEN_`, and the seven
   arguments of `tokencheck_run` are four: the token, keys, configuration and clock travel in `edgetoken_input_t`; a
   NULL `input` is `E_ARG` like the other NULL arguments.
3. The one accepted difference (U4): a record whose `key.n_len` is above 512 is skipped by `keyset_find`, so the
   verdict is `KID_UNKNOWN` (uncheckable) where today's `keywire_find` returns it and `rs256_verify` says `_KEY`, so
   `SIGNATURE` (forged). Both refuse; today's store cannot hold such a record. Test:
   `a_record_with_a_modulus_length_above_512_is_kid_unknown`.
4. The key age (AF1, AG4, T544b): today compares `now_utc - fetched_utc` with 86,400 and refuses a `fetched_utc` of 0
   or below; this check reads `age_known` and `age_s` instead and never `fetched_utc`. Keys exactly 86,400 s old are
   refused where today trusts them for that one second, and a fetch time of 0 or below no longer refuses keys whose
   age is known (the fold marks unknown keys by `age_known` 0).

Nothing else: every verdict, class, word, bit, limit, field and offset of the result and the order of the checks are
today's, proven by the comparison test below.

Restructured without a change of behaviour, to meet the wave 5 limits: `tokencheck_run` (7 parameters) and its
`arguments_ok` (5) take `edgetoken_input_t`; `tokencheck_read_string` (5) takes the segment, name and room of a
member as one constant `edgetoken_member_t`; `tokencheck_class` (a switch of complexity 10) is a table; the names `rc`,
`nbf_rc`, `at`, `c`, `sig`, `id`, `n` and `dst` became words (`outcome`, `nbf_outcome`, `index`, `byte`, `signature`,
`token`, `count`); `keys_fresh` takes the records (their age, since T544b) and `issuer_named` is new.

## Tests

The fixture (`tests/edgefx*`) is today's: the moduli and the 107 pre-signed tokens of
`systems/club/access/tokencheck/tests` (`tk_moduli.c`, `tk_tokens_*.c`, made by the script in that module's README,
invented values only), copied with the prefix `edgefx_`, and a `signin_store` of the 2048-bit key (kid `5c1f0e7a`),
the 4096-bit key (`9d22a6b1`) and the 2048-bit key again under a kid of 128 bytes, issuer host
`club-team.example.net`, fetched 1,800 s before `nbf`, of known age 2,000 s (`EDGEFX_AGE`, the fetch to `EDGEFX_NOW`).

- `edgetoken_numbers_test`: every enumerator by number, every limit, class and word of every value, and the caller
  view (`caller_admit` in log mode) accepting each verdict with its class and refusing it with any other.
- `edgetoken_table_test`: the table of today's results (verdict, `times`, identity) for every fixture token.
- `edgetoken_order_test`, `edgetoken_config_test`, `edgetoken_wipe_test`: today's tests of the order of the rows, the
  configuration, the scratch and `out`.
- `edgetoken_time_test`: the `nbf` and `exp` edges and the 64-bit extremes; the key age (AF1):
  `a_wall_clock_set_back_does_not_keep_old_keys_trusted` (age 86,400 with `fetched_utc` equal to `now_utc`),
  `a_wall_clock_set_forward_does_not_end_trust_early` (age 10, fetched two days before `now_utc`),
  `keys_of_age_86399_are_trusted`, `keys_of_age_86400_are_not_trusted`, `keys_of_unknown_age_are_never_trusted`
  (`age_known` 0, 2, 128, 255 with age 0 and a fresh `fetched_utc`), `a_fetch_time_of_zero_or_below_is_not_read`,
  `exp_and_nbf_still_follow_the_wall_clock`.
- `edgetoken_keys_test`: the issuer match, `issuer_bytes` above 253, zero, four and more than four keys, a key rotated
  out, damaged records (modulus, exponent, reserved bytes, kid length).
- `edgetoken_closed_test`: no changed byte (three values) of three passing tokens passes, no flipped bit, no cut at
  any length; no changed bit of the signing record, the issuer or `age_known` passes; of the 256 values of
  `age_known` only 1 passes; a changed byte of `age_s` passes exactly when the age is still below 86,400; every byte
  of the records changed gives a defined verdict with the scratch zero; records of all-0xFF and all-zero bytes.
- `edgetoken_token_fuzz`: token bytes (raw, or seeds edited by overwrite, insert, delete, truncate) against stores
  of 0, 1 and 3 keys: a defined verdict (never `ARG`, `CLOCK`, `INTERNAL`), `OK` only for a fixture token, sound
  identity fields, the scratch zero and its canaries intact.
- `edgetoken_records_fuzz`: records with extreme `n_keys`, `age_s`, `age_known`, `fetched_utc` and `issuer_bytes`
  folded first, then any bytes patched at any offset, against four fixed tokens: a defined verdict, the scratch zero,
  and `OK` only when the issuer is intact, `age_known` is 1 and `age_s` below 86,400, and a record holds the token's
  kid with its signing key byte for byte.

The comparison with today's check (`edgetoken_compare_test`) links both modules and so cannot be committed under
`lib/edge` (the border check forbids a dependency on `systems/club`); it was run in both modes and kept outside the
tree. It compares verdict, class, word, the whole result and the scratch for every fixture token against 22 key sets,
at 18 times, under another issuer and audience, with a foreign issuer's records against today's empty store, every
token with every byte changed to five values and cut at every length, and the configuration check. Since T544b it
feeds this check the age today's check computes: `age_s = now_utc - fetched_utc` (saturated at `UINT32_MAX`) where
that is not negative, `age_known` 0 where `fetched_utc` is 0 or below (today's "time unknown"), and the fixture's age
where the age would be negative (today uses such keys); the one difference it accepts besides U4 is an age of exactly
86,400 s (`NO_KEYS` here, AG4), and it requires that case to occur.

## Layout

- `tokencheck.h`: the public header.
- `src/edgetoken_run.c`: `edgetoken_run`, the signature step, the value reader. `src/edgetoken_header.c`: rows 1 to 4.
  `src/edgetoken_payload.c`: rows 6 to 8. `src/edgetoken_identity.c`: row 9. `src/edgetoken_verdict.c`:
  `edgetoken_config_ok`, `edgetoken_class`, `edgetoken_word`. `src/edgetoken_internal.h`: the scratch offsets and the
  job shared by the steps.
- `tests/edgefx.h`, `tests/edgefx.c`, `tests/edgefx_edit.c`: the fixture, its checker with canaries, token edits.
  `tests/edgefx_moduli.c`, `tests/edgefx_tokens.h`, `tests/edgefx_tokens_*.c`, `tests/edgefx_table.c`: the copied keys
  and tokens.

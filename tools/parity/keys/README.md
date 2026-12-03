# tools/parity/keys

The key fixture of the parity proof (`plan/wave5/port.md` 6.1, task T600e) as data: one invented RS256 key as a JWKS
document and tokens pre-signed with it, so the old runner and the new runner sign callers in for real, by the same keys.
Both runners read the files through `c_embed` targets of this package (`//tools/parity/keys:jwks`, `:tokens` and so on,
symbols `parity_jwks`, `parity_tokens`, `parity_emails`, `parity_clock`, `parity_config`, `parity_other_jwks`), so no
runner reads a file at run time.

No private key is kept anywhere. The two keys (2048 bits, exponent 65537) were made with `openssl genpkey` under the
task's scratch directory, every token below was signed with `openssl dgst -sha256 -sign`, and both private keys were
deleted before the commit. A new run of the generator makes new keys and replaces every file of this directory together;
the tokens cannot be extended later, so every odd token the identity cases need is signed here (ruling AJ1).

## Files

| File | Content |
|---|---|
| `jwks.json` | the JWKS the runners serve for the issuer's keys path: one RSA key, `alg` RS256, `use` sig, kid `7e3b19c4` |
| `other_jwks.json` | the public half of the SECOND key (kid `b8d1f2a6`). Never served to the app; it lets a test show that the second key's tokens are genuine signatures that the main JWKS does not hold |
| `tokens.txt` | one token per line: `name window keys token` (window and keys are defined below) |
| `emails.txt` | one line per fixture email: `token-name email`; the token of that name carries exactly that email claim |
| `clock.txt` | `from` and `to`: the interval the case clock stays inside |
| `config.txt` | `issuer`, `audience`, `kid`, `reader_client_id`: the values the runners configure (`ACCESS_ISSUER`, `ACCESS_AUDIENCE`, `ACCESS_READER_CLIENT_ID`) |

Invented names, all under `example` domains: issuer `https://sign-in.example.com`, audience
`3a9f0c71d2e84b65a0f1c3d5e7b92864`, reader client id `9c4e2b7a1d3f58e60a7b4c2d9e1f3a58.access`.
Header of every token: `{"alg":"RS256","kid":...,"typ":"JWT"}`. Payload: `aud` (an array of the audience), `iss`, `iat`,
`nbf`, `exp`, `sub`, and the claims named per token.

## The case clock

`clock.txt` gives the interval of the case clock: `from` 1,700,000,000 to `to` 1,900,000,000 (2023-11-14 to 2030-03-17).
Every case of both runners keeps its simulated wall clock, and every tick it carries, inside that interval, so the
runners may start a case at any instant of it. Windows (the `window` column; the check's allowance is 60 s either way):

| Window | `nbf` | `exp` | Meaning |
|---|---|---|---|
| `covers` | 1,600,000,000 | 2,000,000,000 | valid at every instant of the case clock (and at least 60 s beyond both ends) |
| `past` | 1,500,000,000 | 1,600,000,000 | expired at every instant of the case clock |
| `future` | 2,100,000,000 | 2,200,000,000 | not yet valid at every instant of the case clock |

## The tokens (`keys` is `main` for the key of `jwks.json`, `other` for the second key)

Callers 1 to 16, `keys` main, window covers, email `callerNN@example.org`:

| Name | Purpose |
|---|---|
| `caller01` to `caller16` | the sixteen callers of the cases |

Other emails, `keys` main, window covers:

| Name | Email claim | Purpose |
|---|---|---|
| `email_254` | 242 `a`, then `@example.org`: 254 bytes | the longest email the check accepts |
| `email_255` | 243 `a`, then `@example.org`: 255 bytes | one byte longer: the check refuses it |
| `email_utf8` | `aná+é@example.org` | non-ASCII bytes in an email |
| `email_upper` | `Caller01@Example.org` | the same person as `caller01` in other letter case |
| `reader_54` | 54 bytes, ends in `@service.example.com` | the longest email a reader caller may have (rule 4 of 4.3) |
| `reader_55` | 55 bytes, same shape | one byte more: the reader caller is refused as reason 1 |
| `reader_reserved` | `invoice-reader@service.invalid` | an email claim equal to the reader's own address, reserved for the service |
| `email_not_an_address` | `not-an-address` | an email claim without `@` |
| `email_empty` | empty string | an empty email claim |
| `email_with_space` | `caller 01@example.org` | a byte below 0x21 in the email |
| `email_missing` | none (no `common_name` either) | no email claim and no service name |
| `email_not_a_string` | the number 17 | an email claim that is not a string |
| `email_and_client` | `caller01@example.org`, and `common_name` of the reader | both claims: the email wins |

Service (reader) tokens: no `email` claim, `type` `app`, empty `sub`, `keys` main, window covers:

| Name | `common_name` | Purpose |
|---|---|---|
| `service_reader` | the configured reader client id | the reader, with a usable service email (the reader's address) |
| `service_other` | another valid client id | a service that is not the reader: refused |
| `service_no_name` | none | a service token without a usable email or name |
| `service_empty_name` | empty | the same, with an empty name |
| `service_name_128` | 128 bytes | the longest client id the check accepts (not the reader's) |
| `service_name_129` | 129 bytes | one byte longer: the check refuses it |

Time, key and claim failures (email `caller01@example.org`, otherwise as `caller01`):

| Name | Window, keys | Purpose |
|---|---|---|
| `expired` | past, main | a token whose `exp` has passed |
| `not_yet_valid` | future, main | a token whose `nbf` has not come |
| `second_key_own_kid` | covers, other | the right issuer and audience, signed by the second key under the second key's kid (not in the JWKS: unknown kid) |
| `second_key_main_kid` | covers, other | the same, but under the main key's kid (a signature that does not hold) |
| `wrong_issuer` | covers, main | issuer `https://other.example.com` |
| `wrong_audience` | covers, main | an audience that is not the configured one |

## Tests

`jwks_test` (`the_jwks_holds_one_rs256_key`), `tokens_test` (`every_token_verifies_against_the_jwks`, with
`lib/io/rs256`; the two second-key tokens fail it and pass the second key; every name above is present and unique),
`emails_test` (`every_fixture_email_has_a_token`, callers 1 to 16, the four lengths), `claims_test` (the odd claims are
what the names say; issuer and audience), `clock_test` (`the_validity_covers_the_case_clock`: every token's window
holds for the whole interval), `private_test` (`no_private_key_is_kept`: no PEM block and no private JWK member in any
file of this directory). `tests/keyfx.*` is the test kit that reads the embedded files.

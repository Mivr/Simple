# outside.viva text helper

`viva_text` holds the pure text readers of the Viva connector's answers: decimal digits, money with up to six fraction
digits rounded half away from zero to cents, ISO times with a zone and up to seven fraction digits, cutting a text on a
character boundary, a printable copy, and the 16-byte ids (UUIDs, and wallet account ids as a UUID, 32 hex digits or a
decimal number). It holds no state, no fold and no module rule: a helper of the `viva` subsystem (ruling BU1), used by
`viva.parse`. The rules that need the bank catalog (sale status letters, IBANs) stay in `viva_parse`.

It came out of `viva_parse` in P751, when the module's wakes took it over the 2,000-line package limit; the code and its
named tests moved unchanged apart from the `viva_text_` prefix.

| File | Content |
|---|---|
| `viva_text.h` | the readers and `VIVA_TEXT_ID_BYTES` |
| `src/viva_text.c` | digits, money and times |
| `src/viva_text_cut.c` | cutting and printable copies |
| `src/viva_text_ids.c` | UUIDs and account ids |
| `tests/viva_text_test.c` | the named cases (money, number shapes, times, cuts, accounts, UUIDs) |

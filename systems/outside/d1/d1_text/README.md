# outside.d1 text helper

`d1_text` holds the pure text readers of the D1 connector's answers: ISO times with a `Z` or `+00:00` zone and up to six
fraction digits cut to milliseconds, the 23-byte row keys without a zone, the `HH:MM` arrival times of the outside
check, lower-case UUIDs, the FNV-1a hash of a notes text, and cutting a text on a character boundary. It holds no state,
no fold and no module rule: a helper of the `d1` subsystem (ruling BU1), used by `d1.parse`. The slug rules stay in
`d1_parse`.

It came out of `d1_parse` in P747, when the module's wakes would have taken it over the 2,000-line package limit; the
code and its named tests moved with the `d1_text_` prefix, the digit and hex readers by lookup instead of char
arithmetic.

| File | Content |
|---|---|
| `d1_text.h` | the readers and `D1_TEXT_ID_BYTES` |
| `src/d1_text_time.c` | times, row keys and arrival times |
| `src/d1_text.c` | UUIDs, zero ids, the notes hash and cutting |
| `tests/d1_text_test.c` | the named cases (time shapes, leap years and edges, keys, arrivals, UUIDs, hash, cuts) |

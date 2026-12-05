# credfile: the credentials file parser

Parses the credentials file: the one file from which a server reads the keys and tokens of the outside services it
calls. Pure: it is given the file's bytes and gives back the names and values, or a refusal with a text. It reads
nothing itself, holds no writable static data, and copies no byte of a value: every value is a view into the bytes
the caller gave.

Contract: `plan/wave5/host.md` section 2.3 (the `lib/fmt/credfile` row), D24, D28, 1.2 and 4.4 (`secrets_load`);
rulings J13, P (Q8) and BO (passages, T547c); review finding M9. The driver `lib/drv/secrets` reads the file and calls this library.

**This is a copy** of the parser in `systems/club/root/app/src/credentials.c` (D28: the old code is copied, never
edited). For every file without a `_HOSTS` key it must stay equal to the old parser, input for input: the same lines
accepted and refused, the same names, values and offsets, the same limits and the same texts, byte for byte, until the
old parser is deleted. The only additions are the host lines and, among them, the passages (T547c).

## Interface

| Declaration | What it does |
|---|---|
| `credfile_parse(file, bytes, why)` | Empties `file`, then indexes `bytes`. `CREDFILE_OK`; `CREDFILE_E_ARG` (NULL `file` or `why`, or NULL bytes with a length; nothing is touched); `CREDFILE_E_TOO_LARGE` (over 16,384 bytes); `CREDFILE_E_INVALID` (a refused line). On every refusal the text is appended to `why` and `file` is left empty |
| `credfile_value(file, name)` | The value of the secret `name`, a view into the parsed bytes, or `{NULL, 0}`: no such secret, a host line's key, a NULL name, nothing parsed |
| `credfile_hosts_of(file, name)` | The hosts the secret `name` may be sent to: `count` 0 to 4 and the views `host[0..count)`, in the order of the line; the rest are `{NULL, 0}`. A secret with no host line, or an unknown name, gives `count` 0 |
| `credfile_passage_at(file, position)` | The hosts of the `position`-th passage (below), in file order: `host[0]` the taking host, `host[1..count)` the hosts its taken values may also go to, views into the bytes. `count` 0 past the last passage, for a NULL file and for a corrupt count |
| `credfile_forget(file)` | Zeroes the index (the bytes belong to the caller, who wipes them) |
| `credfile_put_unreadable(why)` | Appends `cannot read the credentials file`, for the driver when the file cannot be read |
| `credfile_put_too_large(why)` | Appends `the credentials file is larger than 16384 bytes`, for the driver when the read says the file is too big |

`credfile` holds the caller's byte pointer and up to 48 entries `{key_at, value_at, value_len, line, key_len, kind}`
(offsets into the bytes, the 1-based line, `CREDFILE_SECRET`, `CREDFILE_HOST_LINE` or `CREDFILE_PASSAGE`): 592 bytes, kept in static
storage by the caller. The bytes must stay unchanged while the index is used. The text is appended to `why` with
`core_buf`'s all-or-nothing appends in the old order (the lead, the line number, the detail, the key, the tail), so a
short `why` keeps exactly the pieces the old code kept.

## File format

| Line | Meaning |
|---|---|
| ends with LF | the last line may lack it; a CR anywhere, a comment included, refuses the file |
| empty | skipped |
| starts with `#` | a comment, skipped |
| `KEY=VALUE` | KEY: 1 to 64 bytes of `A-Z 0-9 _`, the first a letter; VALUE: 1 to 4,096 bytes, any byte but NUL, CR and LF; split at the first `=`; nothing is trimmed |
| `<NAME>_HOSTS=<host>[,<host>]` | a host line: binds the secret `<NAME>` to 1 to 4 hosts; not itself a secret |
| anything else | refuses the file |

Limits: 16,384 bytes, 48 keys (host lines count, they are keys of the file), keys of 64 bytes, values of 4,096 bytes,
4 hosts per secret, hosts of 253 bytes. Names are matched byte for byte.

## Refusal texts

Every text names at most a line number and a key, never a value or other bytes of the line. Lines are counted from 1;
the first refused line wins; within a line the rules apply in the order of this table.

| Case | Text |
|---|---|
| file over 16,384 bytes | `the credentials file is larger than 16384 bytes` |
| a CR in the line | `the credentials file is invalid at line N: the line holds a carriage return; lines end with LF alone` |
| not `KEY=VALUE`, a bad key byte, an empty key, a key over 64 bytes | `the credentials file is invalid at line N: the line is not KEY=VALUE with KEY of A-Z, 0-9 and _ starting with a letter` |
| empty value | `... at line N: the value of KEY is empty` |
| value over 4,096 bytes | `... at line N: the value of KEY is longer than 4096 bytes` |
| NUL in the value | `... at line N: the value of KEY holds a NUL byte` |
| a key given before | `... at line N: the key KEY is given twice` |
| a 49th key | `... at line N: it has more than 48 keys` |
| a host line with more than 4 hosts | `... at line N: KEY names more than 4 hosts` |
| an empty host | `... at line N: KEY names an empty host` |
| a host outside the host rule | `... at line N: KEY names a host that is not 1 to 253 bytes of a-z, 0-9, . and - with no . or - at either end` |
| a host given twice in the line | `... at line N: KEY names a host twice` |
| a host line whose `<NAME>` is not a secret of the file, unless it is a passage | `... at line N: KEY binds a name that is not a secret of the file` |
| a passage whose taking host heads an earlier passage | `... at line N: KEY takes from a host that an earlier passage takes from` |
| a passage that names a host an earlier passage passes to | `... at line N: KEY passes to a host that an earlier passage passes to` |

`cannot read the credentials file` is the driver's, through `credfile_put_unreadable`.

## Host lines

- **A key that ends in `_HOSTS`** and is longer than `_HOSTS` is a host line, always: the secret it binds is the key
  without `_HOSTS`. A secret therefore cannot have a name that ends in `_HOSTS`; such a line is checked as a host line
  and refused unless it binds a secret. `HOSTS` and `XHOSTS` are ordinary secrets.
- **The old rules come first.** A host line is a `KEY=VALUE` line: an empty value, a value over 4,096 bytes, a NUL, a
  repeated key (two host lines for one secret) and the 49th key give the old texts.
- **Then the hosts**, split at every `,`: more than 4 pieces refuses the line (counted before any piece is checked, so
  `a,b,c,d,` is "more than 4"); then, piece by piece from the left, an empty piece, a piece outside the host rule, and
  a piece equal to an earlier one each refuse the line.
- **The host rule** is the issuer host rule of `lib/fmt/keyset` (`keyset_issuer_host`, copied from
  `systems/club/access/keywire`): 1 to 253 bytes of `a-z 0-9 . -`, neither the first nor the last `.` or `-`. No
  upper case, port, scheme, path, user or trailing dot. Since hosts are lower case, "twice" is exact equality and equals
  equality with ASCII case ignored.
- **The binding is checked after every line is read**, so a host line may come before its secret; the first host line
  (in file order) whose secret is missing gives the text, with its own line number. A file refused by a line is
  refused for that line even when a host line before it is unbound.
- **A secret without a host line** is bound to no host: `credfile_hosts_of` gives `count` 0.
- `credfile_value` never returns a host line, and `credfile_hosts_of` of a host line's own key gives nothing.

## Passages (ruling BO, T547c)

- **A host line whose key ends in `_TAKEN_HOSTS` and whose `<NAME>` (the key without `_HOSTS`, so `<LABEL>_TAKEN`)
  is not a secret of the file is a passage**, kind `CREDFILE_PASSAGE`, instead of the unbound refusal. Its first host
  is the taking host; its further hosts (0 to 3) are the hosts that values captured from the taking host may also be
  sent to. `lib/drv/secrets` reads them with `credfile_passage_at`; this library only parses them.
- **When `<LABEL>_TAKEN` is a secret, the line binds it**, as before: every file accepted before passages existed is
  accepted with the same index. Every other host line without its secret is refused as before.
- A passage obeys every host line rule first (value rules, 4 hosts, the host rule, a host given twice: so a passage
  cannot name its taking host again). It counts toward the 48 keys. A one-host passage is accepted and passes nothing.
- **No two passages share a taking host, and no host is passed to by two passages**, so a host has at most one giving
  host. Checked in the same pass as the bindings, in file order, each passage against the earlier ones (the taking
  host first, then the further hosts); the first refused line in file order gives its text, whatever its kind.
  A chain (`a` to `b`, `b` to `c`) and a pair of opposite passages are accepted; the reader does not chain them.
- `credfile_value` of a passage's key or `<NAME>` gives nothing, and `credfile_hosts_of` of its `<NAME>` gives nothing.

## Proof

- `credfile_twin_test`: the ten tests of `app_credentials_test`, one twin each, texts pinned.
- `credfile_refusal_test`: every refusal hides its value and leaves an empty index; appending; a short `why`; the
  order of the rules in a line; keys over 64 bytes; line numbers to 16,384.
- `credfile_hosts_test`: every host line case above.
- `credfile_passage_test`: a passage and its kind; `<LABEL>_TAKEN` with its secret binding as before; other unbound
  lines still refused; the two A1 refusals with their texts and line numbers, values and hosts hidden; a passage naming
  its taking host again; one host; chains and opposite passages; file order of refusals; the host line rules; the 48
  keys; views into the bytes; nothing past the end, without a file or with a corrupt count.
- `credfile_lookup_test`: views, odd value bytes, byte-for-byte names, a corrupt count.
- `credfile_fuzz`: parse and both lookups on any bytes, with the edge cases above and files of 16,384 and 16,385
  bytes as seeds; checks the index stays inside the bytes, lookups agree with the index, and a refusal leaves an empty
  index and a printable text. Every host line binds a secret; every passage ends in `_TAKEN_HOSTS`, binds no secret and
  has 1 to 4 distinct hosts inside the bytes; no two passages share a taking host or a further host (seeds hold both
  refused cases). Repeatable run: `setarch -R <credfile_fuzz__bin> -seed=1 -runs=200000 -reload=0`.
- The comparison with the old parser is not committed (no library depends on `systems`): it linked both parsers and
  compared 400,732 generated files with zero differences (T536 report). T547c compared the parser with passages against
  its own copy as merged before them (uncommitted, renamed copy of the four sources, a libFuzzer target over both): a
  result differs only for a file the earlier copy refused with `<...>_TAKEN_HOSTS binds a name that is not a secret of the
  file`; every other file gives the same result, text and index bytes (the T547c report gives the counts).

## Layout

- `credfile.h`: the interface. `src/credfile_parse.c`: the line pass. `src/credfile_hosts.c`: host lines, bindings,
  `credfile_hosts_of`. `src/credfile_passage.c`: passages, their checks, `credfile_passage_at`. `src/credfile_lookup.c`: `credfile_value`, `credfile_forget`. `src/credfile_texts.c`: every
  text. `tests/credkit.*`: the test kit.

## Departures from the old code

- The old `app_load_credentials` read the file itself into `app_t` and wiped that buffer on a refusal; here the
  caller reads and wipes, and the library only empties its index.
- A NULL name with a length is `{NULL, 0}` without touching the index; the old `get` compared it first.
- A length over 16,384 given to `credfile_parse` gets the too-large text; the old code refused a read longer than its
  buffer (which its port never returns) with no text.

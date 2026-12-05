# secrets: the secrets holder of the server

`lib/drv/secrets` holds every secret the server has: the values of the credentials file, each bound to the hosts it
may be sent to, and the values captured from outside answers (session tokens) in a second namespace. It emits and
reads no event and prints nothing: the stored log holds nothing secret, and this library is where a secret is kept
out of it. It is state that the root (`lib/drv/root`) and the HTTPS driver (`lib/drv/https`) use; it has no turn.

Contract: `plan/wave5/host.md` section 4.4 (`secrets.h` and its rules), 4.3 (the HTTPS driver: lookups, capture, the
echo check, "Short secrets"), 4.11 (`lib/fmt/cred`), 7.2 (the start), D24; rulings J2, J12, J13, Q8, BO (T547c). It depends on
`lib/fmt/credfile` (the file format, its limits and every refusal text) and `lib/base` only.

## The header

`secrets.h` is the section's block byte for byte (the section now gives the merged header whole: include guard and
includes, the forward declaration `typedef struct secrets_store secrets;`, the layout of the store (`secrets_slot`,
`struct secrets_store`) and the `_Static_assert`s that tie `SECRETS_KEYS`, `SECRETS_NAME_MAX`, `SECRETS_VALUE_MAX` and
`SECRETS_HOSTS` to the `CREDFILE_*` values), with the one declaration T547b adds after `secrets_taken`:
`secrets_for_host_at`, and the one T547c adds after it: `secrets_taken_for_host`.

## What it holds and for how long

| Part | Size | Holds | From | Until |
|---|---|---|---|---|
| `bytes` | 16,384 | the file's bytes as read (`CREDFILE_BYTES`) | `secrets_load` | the next `secrets_load` or `secrets_forget` |
| `index` | 592 | `credfile`'s index: offsets into `bytes` | `secrets_load` | as `bytes` |
| `slots` | 8 x 4,422 | captured values: name (64), host (253), value (4,096) and their lengths | `secrets_take` | replaced by a take of the same name and host, the next `secrets_load` or `secrets_forget` |

`sizeof(secrets)` is 52,352 bytes, the same for every file: the root declares one store `static`. Nothing is kept on
the stack or anywhere else; the library allocates nothing, has no writable static data and copies no value except
the captured value `secrets_take` is given.

The club's file (section 4.4, "Keys of a file"): 4 local `ACCESS_*` keys, 12 secrets sent to a host each with a
host line, and 16 configuration values (`VIVA_TILL_TERMINALS`, `VIVA_SALES_FROM`, the six keys `ICASH_BAR_REGISTERS`,
`ICASH_DOOR_REGISTERS`, `ICASH_CARD_PAY_TYPES`, `ICASH_CASH_PAY_TYPES`, `ICASH_TIP_ITEMS`, `ICASH_RECEIPTS_FROM`, and
`D1_BRAND_1` to `D1_BRAND_8`): 4 + 12 + 16 = 32 values and 12 host lines, 44 keys of 48. The arithmetic holds; the
section's words "six `ICASH_*` registers, pay types, tip items and start date" mean six keys in all, not nine. The
club needs the fixed 52,352 bytes and a file of at most 16,384 bytes (test `the_club_file_holds_44_keys_with_4_to_spare`).

## The interface

| Call | Result |
|---|---|
| `secrets_load(store, dir, file, why)` | Forgets the whole store first (file and captured values), then reads `file` from the port `dir` with one `read_all` into `bytes` and parses it with `credfile_parse`. `SECRETS_OK`: loaded; `why` gets one line per short secret (below). `SECRETS_E_FILE`: unreadable, too large or refused; `why` gets the text and the store is forgotten again. `SECRETS_E_ARG`: NULL `store` (nothing touched), or NULL `why`, a port without `read_all`, a NULL name with a length (the store is forgotten) |
| `secrets_local(store, name)` | The value of `name` when it is a secret of the file with **no** host line: the values the host uses itself (`ACCESS_*`) and configuration. Else `{NULL, 0}` |
| `secrets_for_host(store, name, host)` | The value of `name` only when its host line names `host` (the rule below). Else `{NULL, 0}` |
| `secrets_take(store, name, host, value)` | Stores a captured `value` under `name` for `host`. `SECRETS_OK`; `SECRETS_E_FULL` (8 other name and host pairs held: nothing changes); `SECRETS_E_TOO_LONG` (name over 64, host over 253, value over 4,096 bytes); `SECRETS_E_ARG` (NULL store, an empty or NULL view, a host byte outside 0x21 to 0x7E, or a name, host or value that lies inside the store). A failed take changes nothing, also the value it would have replaced |
| `secrets_taken(store, name, host)` | The value captured under `name` from `host`, else `{NULL, 0}`; passages never widen it |
| `secrets_taken_for_host(store, name, host)` | The captured value under `name` that may be sent to `host` (T547c, ruling BO): the value taken from `host` itself if held; else, when a passage of the file names `host` as a further host, the value under `name` taken from that passage's taking host; else `{NULL, 0}` (also for a NULL store, a NULL view with a length, an empty host). It never gives a configured secret |
| `secrets_for_host_at(store, host, position)` | The `position`-th secret held for `host` (T547b, ruling X2): first the configured secrets whose host line names `host`, in the file order of their own lines (not of their host lines), then the captured values `secrets_taken_for_host` can give for `host` (taken from `host`, and taken from its giving host under a name not also taken from `host`), in slot order. `{NULL, 0}` at the count and past it, for a NULL store, an empty or NULL host. The host is compared exactly as `secrets_for_host` and `secrets_taken` compare it (the next section); a secret without a host line is never visited |
| `secrets_forget(store)` | Zeroes the whole store (`credfile_forget` for the index, then every byte). NULL does nothing |

Every returned value is a view into the store, valid until the next `secrets_load`, `secrets_take` or
`secrets_forget`. A name is matched byte for byte. Lookups on a store never loaded, after a failed load or after a
forget give `{NULL, 0}`.

## Walking every secret held for a host

`secrets_for_host_at` lets the HTTPS driver, its one caller, apply the shared-run rule of rulings X2 and AB1 to AB3
(`plan/wave5/host.md` 4.3, "Echo check"): before each exchange it calls `secrets_for_host_at(store, host, p)` for `p`
from 0 until the view is empty, with the request's host, and indexes every value it may fill for that host with
`cred_index_add` of `lib/fmt/cred`, beside the secret forms its fills marked; it seals the index, searches every byte
it would store with `cred_index_finds`, and wipes the index before its turn ends. It visits exactly the values
`secrets_for_host` and `secrets_taken_for_host` would give for that host, each once, as the same views into the store: a
configured value is found through `secrets_for_host` itself, a taken one by the slot test of `secrets_taken` (and, for a
value passed to the host, the giving host's slot whose name the host does not hold itself). The
driver builds the index before the exchange and takes nothing before the search, so no view outlives a
`secrets_take`. The bound: a file holds 48 keys and a secret sent to a host needs its own host line, so at most 24
configured secrets name one host (a passage is a key too); with the 8 slots, which a passage only lets a second host
see, that is at most 32 positions for a host (test
`a_host_holds_at_most_32_secrets`). Each call scans the index from the start (at most 48 entries, each one lookup), so
a whole walk costs at most 33 such scans; building and searching the driver's index dominates by far.

## The host rule

A secret is given only to a host its host line names. Host lines (`<NAME>_HOSTS=<host>[,<host>]`, 1 to 4 hosts, each
lower case `a-z 0-9 . -` of 1 to 253 bytes with no `.` or `-` at either end) are `credfile`'s; a host line whose secret
is missing, a second host line for one secret, a fifth host, an empty, upper-case or malformed host, and a host given
twice in one line refuse the file. **A secret without a host line is never given to any host**: `secrets_for_host`
asks `credfile_hosts_of`, which gives no host for it, so no host can match; it is reachable only through
`secrets_local`, which the HTTPS driver never calls.

The asked host must equal a bound host exactly, with ASCII case ignored (only `A-Z` fold; bytes of 0x80 and above
never fold). For `DELTA_ID_HOSTS=delta.example`:

| Asked host | Given |
|---|---|
| `delta.example`, `DELTA.Example` | yes |
| `delta.example.` (trailing dot), `.delta.example` | no |
| `delta.example:443`, `https://delta.example`, `delta.example/`, `user@delta.example` | no |
| `x.delta.example` (subdomain), `example` (parent), `delta.exampl` | no |
| empty, or a NULL view | no |
| a host of 254 bytes or more (no bound host is longer than 253) | no |
| a host with a NUL, a control byte, a space or 0x7F | no |
| `bücher.example` in UTF-8 when `xn--bcher-kva.example` is bound | no; the A-label is given, in either case |

An internationalised name can only be bound as its A-label: a host line with a UTF-8 host refuses the file.

## The two namespaces

Loaded secrets answer `secrets_local` and `secrets_for_host`; captured values answer `secrets_taken` only. Neither ever
answers for the other, so a captured name never shadows a loaded one, even when it is spelled the same (the HTTPS
driver's lookup passes `cred`'s `taken` flag and calls one or the other). A captured value is bound to the host it was
taken from, compared as above (ASCII case ignored), and to the hosts a passage of the file names for that host, and to
nothing else. The name is the capture rule's field path (`access_token`, `data.session_id`).

## Passages (ruling BO, T547c)

A value captured from host H goes to host G only when the credentials file holds a passage naming H first and G after
it: `<LABEL>_TAKEN_HOSTS=<H>,<G>[,<G2>[,<G3>]]` where `<LABEL>_TAKEN` is not a secret of the file (`credfile`'s README,
"Passages"). For example `VENDOR_TAKEN_HOSTS=login.example,api.example`: a token captured from `login.example` may be the
bearer of calls to `api.example`. Without such a line every captured value goes to its own host alone, as before.

- **Per taking host, one way**: every value taken from H may go to the further hosts; nothing taken from G goes to H
  unless a second passage says so. No chains: a passage is read only from the host a value was taken from.
- **Exact hosts**: the slot's host (stored as captured) must equal H, and the asked host one of the further hosts,
  compared as in "The host rule" (ASCII case ignored, nothing else). A one-host passage changes nothing.
- **The own host first**: `secrets_taken_for_host(name, G)` gives the value under `name` taken from G if held, else the
  one taken from G's giving host. The file has at most one giving host per host (`credfile` refuses two passages to one
  host and two passages from one host), so no answer depends on the order of the takes.
- **The namespaces stay**: a passage widens nothing for a configured secret (`secrets_for_host` never reads one), and a
  captured value never answers `secrets_for_host` or `secrets_local`, nor a configured one `secrets_taken_for_host`.
- **Lifetime**: passages are entries of the loaded file; a load or a forget drops them with the values.
- No memory is added: passages are views into the file's bytes, read through `credfile_passage_at` at each lookup (at
  most 48 entries and 4 hosts each).

Capacity is 8 name and host pairs (`SECRETS_TAKEN`). A take of a pair already held replaces its value (the slot is
zeroed first, then written; the host is stored as given). A take of a new pair uses the first free slot, and with
none free is `SECRETS_E_FULL`: nothing is evicted. Slots are freed only by `secrets_load` and `secrets_forget`.
Captured values live in memory only: after a restart a codec finds its session missing and logs in again.

## Short secrets

A secret that has a host line and is shorter than the echo check's minimum (4.3: 8 bytes; 10 when every byte is a hex
digit; 12 when every byte is a decimal digit) is loaded, not refused. `secrets_load` appends one line per such key
to `why` on success, in file order:

`the secret <NAME> is shorter than the echo check's minimum; answers are not searched for it` and a line feed.

The root prints each line after `<program>: `. The line holds the name and never a byte of the value. Values without
a host line are never sent, so they are not named however short. A line that does not fit in `why` is left out whole
and `why`'s overflow flag is set; the file stays loaded. 24 lines of 64-byte names need 3,600 bytes.

## Every result and text

| Case | Result | `why` |
|---|---|---|
| loaded | `SECRETS_OK` | empty, or the short-secret lines |
| the file is missing or unreadable, or its name is not a valid kfs name | `SECRETS_E_FILE` | `cannot read the credentials file` |
| larger than 16,384 bytes (`read_all` says `TOO_BIG`, or claims more than it was given room for) | `SECRETS_E_FILE` | `the credentials file is larger than 16384 bytes` |
| a refused line or binding | `SECRETS_E_FILE` | `credfile`'s text: `the credentials file is invalid at line N: ...` (its README, "Refusal texts") |
| bad arguments | `SECRETS_E_ARG` | nothing |

Every text names at most a line number and a key, never a value. The library itself logs and prints nothing.

## What is zeroed, and when

- `secrets_load`: the whole store before it reads, and the whole store again on any refusal or read failure, so a
  partial read (`E_IO` leaves a prefix in `bytes`) and a refused file leave nothing; after a successful load every byte
  past the file and every slot is zero.
- `secrets_take`: the slot it writes, before it writes.
- `secrets_forget`: the whole store.

Wipes go through `secrets_wipe`, a store loop through a `volatile unsigned char *` (as `lib/fmt/pct` does in T538c):
every store through a volatile lvalue is an observable side effect the compiler may not remove (C17 5.1.2.3).
`mbedtls_platform_zeroize` is not used because this package's contract lists `lib/fmt/credfile` as its only
dependency and links no mbedTLS. The file's bytes are read straight into the store, so there is no other buffer to
wipe; the port's own buffers are the port's (the production `posix_fs` reads straight into the given buffer).

## What the callers must do

The root:
- calls `secrets_load` before any file is opened or call made (7.2), prints `<program>: ` and `why` for a refusal and
  exits 1 (the server fails closed without its file), and prints each short-secret line after `<program>: `;
- gives `why` room for the longest refusal text and the short-secret lines (4 KiB is enough) and checks its overflow;
- calls `secrets_forget` before it exits, on every path.

The HTTPS driver:
- looks up a value with `secrets_for_host` or `secrets_taken_for_host` for the request's own host, and with nothing
  else;
- captures with `secrets_take` under the host the answer came from, only after the echo check passed;
- never calls `secrets_local`, which gives values that must never leave the host.

Neither ever copies a secret out of the view it is handed (the fill writes into its work area and zeroes it), ever puts
a secret, a part of one or a property of one (its length, its alphabet) into an event or an operator line, or holds a
view across a `secrets_take`, `secrets_load` or `secrets_forget`.

## Tests

- `secrets_load_test`: loading, every class of refusal with `credfile`'s text, arguments, the short-secret lines
  (`short_secret_loads_and_is_named`, the three minimums one below and at each, against `CRED_ECHO_*`), the club's
  file shape, the store size.
- `secrets_hosts_test`: every secret of a fixture against every host of a list (the lookup gives the value exactly
  when a host line binds it), and one named test per host case of the table above; two secrets with one name, a host
  line without its secret, a repeated host line, four hosts and a fifth.
- `secrets_taken_test`: the namespaces, host binding, 8 slots and a ninth, replacement, every limit at and one past,
  refused arguments, values from inside the store.
- `secrets_walk_test`: the order and contents of the walk for each host of a fixture (secrets bound to two hosts, a
  local `ACCESS_*` key and a configuration value never visited, taken values after configured ones), the walk equal to
  the views the lookups give for every host of the fixture against a model built in the test, positions past the end,
  every walked view inside the store, a NULL store.
- `secrets_walk_change_test`: the host comparison of the lookups (case, empty, NULL, 253 and 254 bytes, control and NUL
  bytes, a trailing dot, a port), a take and a load changing the walk, a replaced taken value walked with its new value,
  nothing walked after a forget, a refused file or a missing one, and 24 configured plus 8 taken values for one host.
- `secrets_passage_test` (BO3): a taken value reaches a host the file names and no other (case, trailing dot, subdomain,
  port, empty and NULL views); one way; a configured secret gains no host and the namespaces stay; a reload, a forget
  and a refused file drop passages and values; the walk at the second host lists the passed value; the own host first;
  no chains; the two load refusals.
- `secrets_passage_limits_test`: a file without passages behaves as before (the merged tests' files, 8 takes and a
  replacement: `secrets_taken_for_host` equals `secrets_taken` for every name and host, the walk lists exactly the own
  slots); the taking host matched exactly; a passage to the taking host itself; 12 passages of four 253-byte hosts in
  48 keys with 8 takes (one of a 64-byte name and a 4,096-byte value), a ninth `E_FULL`, a 49th key refused; the same
  takes in two orders give the same answers and walks.
- `secrets_wipe_test`: the whole store scanned for every fixture value after a failed load, a refused file, a too
  large file, a reload, a replacement and a forget; every returned text scanned for the values.
- `secrets_fuzz`: file bytes and a script of lookups, takes, forgets and reloads. After every load it checks the store
  against a model built by its own parser of the documented format (`tests/secrets_fuzz_model.c`): every lookup on
  names and hosts drawn from the file and variants of them (upper case, trailing dot, port, subdomain, one byte short)
  agrees with the model, and every take and captured lookup agrees with a model of the slots. For each host of the pools, after every load, take
  and lookup step, the walk `secrets_for_host_at` gives the views the model allows for that host, in its order (a
  configured value at the same offset in the store as in the file, a taken value with the same bytes), then empty, at
  most 32 of them, and nothing at position 65,535. `secrets_taken_for_host` agrees with the model's passages for every
  pair, and after each take for the taken name at the first 48 pooled hosts and, with the walk, at every host a passage
  names; after each accepted load the model finds no two
  passages sharing a taking or a further host; at the end of each case the slots are taken again in reverse order into
  a second store loaded from the same file, which must give the same answers and walk lengths. A refused load must leave
  the whole store zero, which holds no run of a value's bytes (a value of NUL bytes aside, as zero is what a wipe
  writes).

The load runs over `lib/sim/simfs`. The library writes no file, so there is no crash point to test. `simfs` cannot
fail a read with partial output, and a faulting kfs fake needs a five-parameter `read_all`, over the limit of four;
the partial-read path is the same code as every other read failure (forget the whole store), which the tests cover.

Repeatable fuzz run: `setarch -R <secrets_fuzz__bin> -seed=1 -runs=200000 -reload=0`.

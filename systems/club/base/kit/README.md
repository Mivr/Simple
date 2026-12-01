# kit: shared contracts of the club system

`kit.h` holds what every club subsystem shares: type-id and slice-id bases, the root event types and their payloads,
the export structs of state modules (`club_module_t`), tool modules (`club_toolset_t`) and adapters
(`club_adapter_t`), the environment a tool sees (`club_env_t`), and a few helpers. The contract in words is
`plan/wave2.md` sections 3 and 4; this file states the helpers exactly. Pure: no allocation, no globals written, no
I/O.

## Type and slice bases

Each subsystem owns 256 type ids from its `CLUB_BASE_*` (commands at `+0x00`, facts at `+0x40`, signals at `+0x80`)
and four slice ids from its `CLUB_SLICE_*`. The type ranges never overlap, nor do the slice ranges, and the 16 slice
ranges fill the 64 slice ids exactly (`tests/kit_bases_test.c`).

| Subsystem | Type base | Slices |
|---|---|---|
| calendar .. invoices | `0x0100` .. `0x0E00`, one `0x0100` step each | 0 .. 55, four each |
| books | `CLUB_BASE_BOOKS` = `0x1000` | `CLUB_SLICE_BOOKS` = 56 .. 59 |
| root | `CLUB_BASE_ROOT` = `0x0F00` | `CLUB_SLICE_ROOT` = 60 .. 63 |

## Root types (`club_root_types`, 5 rows, version 1)

| id | name | class | payload |
|---|---|---|---|
| `0x0F00` | `club.tick` | ephemeral | `club_tick_t`, 16 bytes |
| `0x0F01` | `club.sync_now` | ephemeral | `club_sync_now_t`, 8 bytes |
| `0x0F02` | `club.net_done` | ephemeral | `club_net_done_t`, 72 bytes |
| `0x0F40` | `club.called` | durable | `club_called_t`, 16 bytes |
| `0x0F80` | `club.net_wanted` | ephemeral | `club_net_wanted_t`, 72 bytes |

## Ids from numbers

`club_id_from_u32(id, n)` writes `n` little-endian into bytes 0..3 and zero into bytes 4..15, whatever `id` held.
`n = 0` gives the all-zero id. A NULL `id` writes nothing.

Such an id is never a version-4 or version-8 UUID: RFC 9562 puts the version in the high nibble of byte 6 and the
variant in the two high bits of byte 8 (`10` for every RFC UUID, so byte 8 is `0x80..0xBF`). Here byte 6 and byte 8
are always zero: version nibble 0 and variant `00`, which no random (v4) or custom (v8) UUID can have. A
mirrored UUID and a counter born in `clubd` therefore never collide.

`club_id_to_u32(id, &n)` is true, and sets `n`, exactly when bytes 4..15 are all zero and the number in bytes 0..3
is not zero. Any other id (a UUID, the zero id) and a NULL argument give false and leave `n` unchanged. So
`club_id_to_u32` accepts exactly the ids `club_id_from_u32` makes for `n != 0`.

## UUID text

The text form is the canonical 36 bytes `xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx`: 32 hex digits for bytes 0..15 in
order (high nibble first), with `-` at offsets 8, 13, 18 and 23.

- `club_id_from_uuid_text(id, text, len)` reads exactly `len` bytes (no NUL needed). It is true only for `len` 36,
  a `-` at each of the four offsets and a hex digit (`0-9`, `a-f`, `A-F`) everywhere else. Everything else is
  refused: other lengths, 32 digits without dashes, braces, `urn:uuid:`, spaces, NUL or any other byte. On refusal
  `id` is unchanged; NULL `id` or `text` is refused.
- `club_id_to_uuid_text(id, text, cap)` writes the 36 bytes in lower case and a NUL, and returns 36. It needs
  `cap >= 37`; with less room, or NULL `id` or `text`, it returns 0 and writes nothing.

Every id survives `to_text` then `from_text`; every accepted text survives `from_text` then `to_text` up to letter
case. `kit_uuid_fuzz` checks both on random input.

## Environment helpers

- `club_slice(env, slice)` returns `env->slices.slice(env->slices.ctx, slice)`, or NULL when `env` or the callback
  is NULL.
- `club_submit(env, command, facts, cap, n_facts)` returns `env->sink.submit(env->sink.ctx, command, facts, cap,
  n_facts)` with every argument passed unchanged (NULL ones too: the sink checks them). When `env` or the callback
  is NULL it returns `CLUB_SUBMIT_FAILED` and sets `*n_facts` to 0 if `n_facts` is not NULL.

The sink a tool gets from the hub is described in `systems/club/base/hub/README.md`.

## Tests

`kit_id_test`, `kit_uuid_test`, `kit_env_test` (release and san), `kit_uuid_fuzz` (fuzz mode).

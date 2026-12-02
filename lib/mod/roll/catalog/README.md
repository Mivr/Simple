# roll library catalog

The `roll` library catalog (`EV_SCOPE_LIBRARY`): the announcement a generic `roll` module emits on every start. It
defines no kind numbers; a subsystem catalog that lists the entry gives it a kind. The entry is external and
consumed. The fixed part is the struct of `roll_catalog.h`. Section 4.7 of `plan/wave5/runtime.md` is the contract.

| Index | Entry | Fixed part | Tail (most) |
|---|---|---|---|
| 0 | `roll.present` | 16 bytes (`roll_present`) | text, 32 |

## roll.present

Emitted by `roll.call` through its slot 0, one per instance on every start; the kind it carries is the kind the
instance's subsystem gave the entry. The payload names the instance's system and scope base so that one subsystem's
folds can tell announcements apart even when several instances announce into one kind.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `starts` | u64 | start counter of the `rt.started` that caused it |
| 8 | `system` | u16, 1..16 | system number of the announcing instance |
| 10 | `base` | u16 | scope base (`scope * 4096`) of the announcing instance |
| 12 | `label_bytes` | u16, 0..32 | tail part 0 |
| 14 | `reserved` | u16 | zero |

Tail: one text part, the label, `label_bytes` bytes, at most 32.

## Files

`roll.lock` holds the hash and the head, produced by `python3 -I -B tools/evlock.py write lib/mod/roll/catalog`.
`tests/roll_lock_test.c` is the C lock test through `lib/rt/evcat`; `tests/roll_rows_test.c` pins the rows against
the struct; `tests/roll_payload_test.c` pins the layout and value rules of the payload.

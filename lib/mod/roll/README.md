# roll

`roll` is the first generic pure module. One instance per subsystem that lists the `roll` library catalog; on every
`rt.started` the instance announces itself with one `roll.present` carrying the start count, its system number, its
scope base and a label. Section 4.7 of `plan/wave5/runtime.md` is the contract; the layout is that of sections 4.2
and 5.2.

| Part | Content |
|---|---|
| module name | `roll.call`; descriptor `roll_module` |
| handles | `rt.started` |
| emits | `roll.present` through slot 0, at most 1 per call |
| selector | `roll.label` (constant): the label from the instance's `initial` object |
| reads | `roll.label` |
| state | `roll_state`: one `roll_label` (`len` u16, `reserved` u16, `text[32]`) |

Behaviour: a label longer than 32 bytes emits nothing; a label of 0 to 32 bytes emits one `roll.present` whose tail
is the label. `roll.present` has the kind the instance's subsystem catalog gave it: the same module code announces
under different kinds in different subsystems.

The module is pure: no writable data, no I/O, no calls to other modules, no scratch.

## Files

| File | Content |
|---|---|
| `roll.h` | the label and state types, the descriptor |
| `src/roll_on.c` | `roll_on_started` |
| `src/roll_glue.h`, `src/roll_glue.c` | the glue of section 5.2: thunk, tables, descriptor, read accessor, emit function |
| `catalog/` | the library catalog (its own README) |
| `tests/roll_test.c` | behaviour on the bench: the announcement, its exact bytes, labels of 0, 32, 33 and 65,535, `stored`, the constant selector |
| `tests/roll_relocation_test.c` | two subsystems and a foreign catalog: the same module, different kinds |
| `tests/roll_fuzz.c` | arbitrary `rt.started` payloads, `stored` on and off, labels of every length through `initial` |

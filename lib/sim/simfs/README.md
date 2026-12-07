# simfs: a simulated directory with a durability model and scripted faults

`simfs` is an in-memory `ports_kfs_t` (one directory, `lib/base/ports/ports.h`) over storage the caller hands in.
Every file has a visible state and a durable state, and every table call walks the steps its kfs contract
promises (write, fsync, rename, fsync). A scripted fault or a crash can land between two steps, so a test can
check what a file format leaves on disk at every write point. No allocation, no globals, no clock, no randomness:
the same calls and the same faults give the same results.

The storage, the steps of each call, the argument rules and the faults `NO_SPACE`, `FSYNC_IO`, `RENAME_IO`,
`TORN_APPEND` and `CRASH` are specified in `simfs.h`. This file adds the dead-process fault `DIE` and
`simfs_revive` (task T513, `plan/wave5/runtime.md` sections 2.3, 8.9 and 13; rulings M4 and Q2).

## `CRASH` and `DIE`

| | `SIMFS_FAULT_CRASH` k | `SIMFS_FAULT_DIE` k |
|---|---|---|
| models | a failure the process survives: the call fails, the caller keeps running | a power loss or a killed process: nothing after the crash runs |
| at the k-th step after arming | the step completes, the crash drops every non-durable effect, the call returns `E_IO` | the same, so the durable state is byte for byte the one `CRASH` k leaves |
| later calls | work normally, so the caller can clean up (truncate, remove, write again) | every table call returns `E_IO`, with no effect and no step, until `simfs_revive` |

A test of a writer that must survive a crash uses `DIE`, because with `CRASH` the writer's own clean-up after the
failure succeeds and hides what the crash left. `CRASH` stays for the cases where the expected outcome is "the
caller noticed and repaired".

## How a test uses `DIE`

1. Arm it: `simfs_fault(fs, &(simfs_fault_t){SIMFS_FAULT_DIE, k})`.
2. Run the code under test until it fails. From the k-th step on, every call it makes returns `E_IO`.
3. `simfs_revive(fs)`: the directory is again usable and shows the durable state the crash left.
4. Reopen with fresh state of the code under test (a fresh guard, a fresh host), as a new process would, and
   check what it recovers.

To run every write point, take K = `simfs_steps` of a clean run and repeat the above for k = 1..K on a fresh simfs.

## Rules

- **Arming.** `arg` is the step count k and must be at least 1; `arg` 0 is refused (`simfs_fault` returns false
  and arms nothing). The count runs across calls: `DIE` armed before one call can fire in a later one. A call
  that fails before its first step (`E_ARG`, `E_NAME`, `NOT_FOUND`, `NO_SPACE`) counts no step, so `DIE` stays
  armed. Arming `DIE` again replaces its count. `SIMFS_FAULT_NONE` disarms an armed `DIE`, as every other fault.
- **The step.** Every step counts, the torn step of `TORN_APPEND` included. When `DIE` fires on the last step
  of a call, the call's effect is durable (as for `CRASH`) and the call still returns `E_IO`. When `DIE` and
  another fault hit the same step, which wins is unspecified, as for every other pair of faults.
- **Torn appends.** `TORN_APPEND` j with `DIE` 2 behind it: the torn append counts as step 1, and the caller's
  truncate back dies at its own first step (step 2), so the torn bytes stay durable and are there after revive.
- **Dead.** Every table call (`read_all`, `read_at`, `list`, `free_bytes`, `replace`, `append_sync`, `truncate`,
  `remove`) returns `E_IO`, before any argument check, touches no output and counts no step. A NULL or
  uninitialised context is still `E_ARG`. `simfs_fault` arms nothing and returns false for every kind,
  `SIMFS_FAULT_NONE` included, so `NONE` does not revive. `simfs_steps`, `simfs_fsyncs` and `simfs_mode` still
  answer: they inspect the simulation, they are not calls of the process that died.
- **Revive.** `simfs_revive(fs)` clears the dead state, disarms every fault (also a `NO_SPACE` limit) and returns
  true. The files, their modes and the step and fsync counters are kept. On a simfs that is not dead it only
  disarms every fault and returns true. It returns false for NULL or an uninitialised simfs.
- **Init.** `simfs_init` starts over and clears the dead state with everything else.

## Named calls

`simfs_read_all`, `simfs_append_sync`, `simfs_truncate`, `simfs_remove` and `simfs_free_bytes` are the table's
calls by name (task T704b, ruling CB2): the same steps, faults and results as the table entry, for a test wrapper that
forwards to the simulation directly instead of through a pointer of the wrapper's own type. `simfs_read_all` takes
its buffer, capacity and byte count in a `simfs_read` and refuses a NULL one with `E_ARG`.

## Tests

| File | Proves |
|---|---|
| `tests/simfs_die_crash_test.c` | `DIE` k and `CRASH` k leave the same files, modes and bytes, and the same step and fsync counts, for every k of `replace` (existing and new name), `append_sync` (existing file and creating one), `truncate` and `remove` |
| `tests/simfs_die_test.c` | dead calls fail with no effect and no step; arming rules; `NONE`; revive; init; `DIE` 2 after a torn append |
| `tests/simfs_named_test.c` | each named call does what its table entry does |
| the other files under `tests/` | the behaviour specified in `simfs.h`, unchanged by `DIE` |

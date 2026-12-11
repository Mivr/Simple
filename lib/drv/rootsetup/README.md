# rootsetup: the composition root's memory, lines and start checks

A part of the composition root (`lib/drv/root`), split from it under the gate's driver cap of 1,000 lines (P723).
It holds the root's types and the checks that run before any data directory is touched. External names keep the
`root_` prefix because they are the root's (the merged tests and `lib/sim/hostsim` read them unchanged).

| File | What it holds |
|---|---|
| `rootsetup.h` | the exit codes, the sizes, the places; `root_words`, `root_args`, `root_world`, `root_console`, `root_access`, `root_memory`, `root_crew`; the calls |
| `rootsetting.h` | `root_setting`, `root_setting_job`, `root_setting_fn` and the verdicts (`SAME`, `POST`, `REFUSED`): the application's configuration rows, read by `lib/drv/root` and `lib/drv/rootserve` (T679a) |
| `src/rootsetup_args.c` | `serve --dir D --port P [--origin O]... [--credentials PATH]`; anything else is false |
| `src/rootsetup_access.c` | `root_credentials_load` (directory and name split at the last `/`), `root_access_take` (the `ACCESS_*` checks and the edge's values) |
| `src/rootsetup_console.c` | the console driver (`io.line` to the world's `say`), `root_state_named` |
| `src/rootsetup_say.c` | `<program>: ` lines, `root_fail`, `root_fail_on`, `root_say_lines`, `root_host_rc_name` |

`root_crew {world, memory, program}` is what every part below `lib/drv/root` works with: the root's job without its
`root_config` (whose type is the root's public header and stays there). The root builds a crew from its job at each
call; `memory->crew` keeps one for the HTTPS driver's line sink, which outlives a call.

The texts and their order are those of `lib/drv/root/README.md` ("The start, in order", steps 1 and 2).

## Tests

Through the root: `root_args_test`, `root_args_fuzz`, `root_access_test`, `root_check_test`, `root_console_test` in
`lib/drv/root/tests`.

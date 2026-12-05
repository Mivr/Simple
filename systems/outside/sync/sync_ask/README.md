# sync.ask

The argument module of Outside's `sync` subsystem (`plan/wave5/port.md` 4.1, 4.5, D20 and the T675a row of 11.5;
`plan/wave5/host.md` 5.1 its shape; `plan/wave5/arguments.md` "sync" its order and texts). It reads the raw arguments of
a `call.asked` with `lib/view/args` and `lib/view/argpick` in the order and with the texts of the old `synctool`
(`systems/club/root/synctool`, read-only), asks for the chosen syncs and closes every call with one `sync.answered`,
which `sync.view` (T675b) turns into the reply.

| Part | Content |
|---|---|
| module name | `sync.ask`; descriptor `sync_ask_module` (`src/sync_ask_glue.c`) |
| handles | `call.asked` (`SYNC_CALL_ASKED`, with its tail: the arguments object) |
| emits | `sync.run_wanted` (at most 3), `signin.fetch_now` (at most 1), `sync.answered` (exactly 1 per call that is not dropped, always last) |
| state, selector, reads | none; scratch `sync_ask_scratch` (arena 262,144 and text 256 bytes, 262,400) |
| tool index | `call.ticket.tool` is the row of `sync_table` (catalog): 0 `get_sync_status`, 1 `sync_now` |

## The tools of the family

The sync family has two tools, `get_sync_status` and `sync_now`, and both are this module's: `sync` has one ask
module, so every tool of the family is answered by exactly one ask module, this one (no second ask module exists to
test against; `every_tool_of_the_sync_table_is_answered_here` checks the two rows of `sync_table` and that a third
index is broken).

## Order of checks

1. A `call.asked` whose fixed part is outside the ranges `sync.answered` accepts (`ticket.tool` above 159, a caller
   outside 1..3, a non-zero reserved byte, a system outside 1..16, a slot outside 1..5, `args_bytes` above 65,472) is
   dropped without an answer (ruling AQ1, AF2, as `people.ask` and `calendar.ask`). Only a stored record can carry one.
2. No scratch or a smaller one, a tool of 2 or more, a tail not as long as `args_bytes`, or arguments that are not a
   JSON object (not JSON, a duplicate key, invalid UTF-8, another JSON type): the broken answer, `sync.answered
   {BAD_ARGUMENTS}` with the old tool's own failure text `Failed: the sync status is not available.` as its tail (see
   the choices below). Front sends only objects, so this is a defect path. The module reads no state, so there is no
   missing-read check.
3. `get_sync_status`: any member at all, `Bad argument <first key>: get_sync_status takes no arguments.` (the first key
   in source order). Otherwise `sync.answered {STATUS}`.
4. `sync_now`: the members in source order, each checked fully before the next, as the old `read_arguments`: a key
   other than `system`, `Bad argument <key>: sync_now takes only system.`; `system` not a string (`null` included),
   `Bad argument system: it must be a string.` So `{"x":1,"system":2}` answers the key and `{"system":2,"x":1}` the
   type. Then the name (`argpick_ascii_word`, rule 53): equal to `pos`, `access`, `website` or `viva` ignoring ASCII case,
   no trim, else `Bad argument system: no outside system is named "<system>"; the names are pos, access, website,
   viva.` An unknown key therefore comes before an unknown name, as today.

Every echoed key or name is the given bytes cut to 64 and then back over UTF-8 continuation bytes (`ARGS_ECHO_RAW`, the
old `synctool_put_echo`); control bytes are kept. The longest text is 157 bytes, within the tail's 256. A refusal is
`sync.answered {BAD_ARGUMENTS}` with the text as its tail, no newline (the old texts have none).

## Outputs

`sync_now` asks for each chosen system in the old registry order (pos, access, website, viva) and then answers:

| System | Bit of `systems` | Record |
|---|---|---|
| `pos` | 1 | `sync.run_wanted {adapter 1}` (iCash, `icash_sync`) |
| `access` | 2 | `signin.fetch_now {reason 5}` (manual; Front's key fetch, routed to `mcp`) |
| `website` | 4 | `sync.run_wanted {adapter 2}` (d1, `d1_sync`) |
| `viva` | 8 | `sync.run_wanted {adapter 3}` (Viva, `viva_sync`) |

Then `sync.answered {REQUESTED, systems}`: the named system's bit, or 15 when `system` is absent. Asking again asks
again. Every answer starts with the `call.asked` fixed part copied whole; `reserved` is zero; `systems` is 0 except for
`REQUESTED`. No catalog entry was added: `sync.run_wanted` and `signin.fetch_now` are what the merged design defines.

## Choices where the design is silent

- **The broken answer has no outcome of its own.** `sync.answered` has three outcomes (T670d) and its range is fixed by
  the lock, so a broken call answers `BAD_ARGUMENTS` with `Failed: the sync status is not available.`, the old tool's
  text for an unbound tool and the text `sync.view` prints for a broken stored answer. The client sees the same bytes
  with `isError` either way.
- **The scratch check comes first.** The old `sync_now` checked the arguments before "not bound"; without its scratch
  this module cannot read the arguments at all, so a missing scratch answers the broken text whatever the arguments
  (`unbound_fails_before_submitting`). It cannot happen in a wired system.
- **The access system is the key fetch.** The old adapter `access` is asked through `signin.fetch_now`, not
  `sync.run_wanted` (D20, T670d).

## Old cases

Ported by name (`synctool_now_test.c` into `tests/sync_ask_now_test.c`, `synctool_status_test.c` into
`tests/sync_ask_status_test.c`), with the argument texts as expected strings and the four real system names in place
of the old fixture names `till`, `doors`, `shop`: `one_system_named_in_another_case`, `all_systems_in_registry_order`,
`empty_arguments_sync_all`, `asking_again_asks_again`, `system_must_be_a_string`, `unknown_system_lists_the_names`,
`unknown_system_is_cut_in_the_answer`, `a_name_that_differs_by_more_than_case_is_unknown`,
`another_key_is_refused_first`, `unbound_fails_before_submitting`, `bad_call_arguments_return_false` (both files: the
broken answer), `status_submits_nothing`, `any_argument_is_refused_by_name`, `a_long_argument_name_is_cut_on_a_character`,
`unbound_fails` and `null_context_fails` (no or a short scratch).

Not ported here: the reply and status-line cases (`status_line_shows_an_unavailable_system` and the status tests'
lines) are `sync.view`'s; `no_adapters_is_refused`, `a_failed_submit_stops_the_rest`,
`too_many_facts_is_a_failed_submit`, `bad_command_is_a_failed_submit`, `text_too_small_returns_false` and
`text_too_small_returns_false_after_asking` cannot occur (the four systems are fixed, nothing is submitted through a
sink that can fail, the text buffer holds the longest text); `synctool_table_test.c` is the catalog's
(`sync_table_test`).

## Files

| File | Content |
|---|---|
| `sync_ask.h` | `sync_ask_scratch` and the descriptor |
| `src/sync_ask_on.c` | the handler: envelope, scratch, tool and tail checks, the reader, the broken and refused answers |
| `src/sync_ask_tools.c` | the two readers, the key walk, the system names and the requests |
| `src/sync_ask_glue.h`, `src/sync_ask_glue.c` | the glue of `runtime.md` 5.2 |
| `tests/sync_ask_bench.c`, `.h`, `tests/sync_ask_direct.c` | the bench (the sync catalog with this instance on the kit, Outside as system 3) and a direct harness for what the kit cannot deliver (a tail unlike `args_bytes`, no or a small scratch) |
| `tests/sync_ask_now_test.c`, `tests/sync_ask_status_test.c` | the old argument cases by name |
| `tests/sync_ask_order_test.c` | the key walk's order, the echo rule, the longest key and the longest text |
| `tests/sync_ask_call_test.c` | one record per system, the answer last, the table's two tools, the call prefix, stored calls, dropped envelopes, the descriptor |
| `tests/sync_ask_broken_test.c` | scratch, tool index, tail, non-objects and non-JSON: the broken answer |
| `tests/sync_ask_model.c`, `.h`, `tests/sync_ask_fuzz.c` | a model of the old order in standard C and the fuzz target |

## Fuzz

`sync_ask_fuzz` sends arbitrary fixed parts and tails (checking the outputs' layout, the known text shapes and that
the requests match `systems`), and arguments built from tables of keys and values (escaped keys, duplicate keys, long
and cut keys and names, names in any case, every JSON type) in any order and number, compared byte for byte with the
model. The module has no state and no fold, so nothing is preset or folded before delivery. The repeatable command:
`setarch -R <binary> -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048`.

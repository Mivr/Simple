# demo.root: the sample binary and the phase 2 exit check

`demo` is the served sample application as a server process (`plan/wave5/host.md` section 9, the T565 row of section
10). `main.c` is one call: `root_main(&demo_root_config, count, words)`. `demo_root.h` declares the configuration,
`demo_root.c` defines it: the template `demo_served_host`, the bindings `demo_served_bindings`, the start check
`demo_served_check`, program `demo`, front system `DEMO_SERVED_FRONT`, issuer kind `MCP_SIGNIN_ISSUER`, the selectors
`signin.keys` and `endpoints.table`.

```
demo serve --dir D --port P [--origin O]... [--credentials PATH]
```

## The exit tests (section 9), on `lib/sim/hostsim`

Every test runs the binary's own `demo_root_config` (or a variant of it, below) through `hostsim`: the real root,
host and drivers, scripted clients on the simulated listener, the scripted HTTPS transport serving the key fixture
`tools/parity/keys`. Answers are compared byte for byte with what today's `mcp_handle` writes over an `mcp_server_t`
built by hand from 5.6's rows and texts (`tests/kit_oracle.c`).

| Item | Target | Tests |
|---|---|---|
| 1 | `served_test` | `tools_list_equals_todays_answer`, `initialize_equals_todays_answer`, `a_counter_call_equals_todays_answer` (the key fetched from the transport after the start), `a_call_before_the_keys_are_fetched_is_no_keys` |
| 2, 10 | `table_test` | `every_row_of_5_6s_table_is_served`, `a_new_caller_is_added_once_for_two_parallel_calls` |
| 3 | `crash_points_1_test` to `crash_points_8_test` | `a_counter_add_has_28_write_points`; a `DIE` at each of the 28 write points of a first counter add, three per target (the last target from 22): one answer or none, never two; the total 0 or 5; at most one member; no key exchange more than once per start; at most one `http.received` and `http.send`; the file replays `SAME` |
| 4 | `idle_test` | `an_idle_server_appends_only_asked_ticks_and_hourly_fetches` (7,230 s: only `clock.tick` and the fetch's records, two hourly fetches, no spinning wait; under the asked clock exactly 7 ticks, Front's at seconds 3,601 to 3,603 and 7,203 to 7,205 around the hourly fetches and Tally's at its 60 s due second, where the dense clock gave at least 2 a second) |
| 5 | `endpoint_test` | `front_holds_only_declarations`, `a_get_of_mcp_is_405_from_the_endpoint_row`, `a_post_to_another_path_is_404`, `a_query_string_is_served_as_its_path`, `a_front_declaring_other_serves_mcp_there` |
| 6 | `space_test` | `low_space_takes_no_request_and_loses_none` |
| 7 | `bytes_test` | the stored bytes per kind of request, below |
| 8 | `keys_test` | `tokens_are_refused_when_the_keys_are_a_day_old`, `a_wall_clock_set_back_keeps_no_old_key_trusted` |
| 9 | `echo_test` | `an_answer_echoing_part_of_a_configured_secret_stores_nothing`, `an_escaped_echo_stores_nothing`, `an_upper_case_hex_echo_stores_nothing`, each inline and bound for a blob |
| 10 | `call_test`, `variant_test` | `a_counter_add_is_served_end_to_end` (the ten records of the chain, in order), `a_counter_show_reads_the_total`, `an_argument_error_is_answered_with_its_text`, `a_full_counter_is_refused`; `a_refused_tally_step_is_answered_with_the_internal_failure_text`, `a_call_tally_never_answers_ends_at_100_seconds` |

## Stored bytes per kind of request (item 7, J9)

The sum of the records a request caused (frame, head and payload as `rawfile` counts them; `clock.tick` records and
group commits not counted), measured on the simulated host and pinned by `bytes_test`. Since P736 each request in
these runs also stores two `clock.wake` records of 56 bytes (three for a new caller's first `counter add`); for a
checked request `signin` posts 1 as its access-log window opens and 60 at the next tick. Since P737 two more come from
`signin.fetch`, which posts its period wake at each tick step of the run. Since P738 each `tools/call` stores one more:
`mcpserve` posts 1 as the call opens. Since the asked clock (P751), Front is not ticked during a request when nothing
is due, so the two `clock.wake` records that each Front tick step re-posts for its pending wakes (in these runs 59 s and
3,597 s ahead, the hourly fetch's; 112 bytes a tick) are gone: 4 fewer records for the rows the dense clock ticked twice, 2 fewer for the counter
rows it ticked once. The dense clock (the config fallback) still gives 8, 8, 23, 17, 17, 16, 8, 8 and 7 records.

| Request | Records | Bytes |
|---|---|---|
| `tools/list` | 4 | 1,576 |
| `initialize` | 4 | 920 |
| a new caller's first `counter add` | 21 | 2,424 |
| `counter add` | 15 | 1,864 |
| `counter show` | 15 | 1,752 |
| `counter add` with an argument error | 14 | 1,808 |
| `POST /other` (404) | 4 | 464 |
| `GET /mcp` (405) | 4 | 488 |
| a request without a token | 3 | 1,400 |

## Test applications (`tests/variant_*.c`)

Built at run time from the merged declarations, so they cannot drift: `variant_tally_root` replaces tally's
`counts.ask` instance with a module whose handler, for an argument `"counter":62`, emits `counts.add` (a kind its
descriptor does not declare, so the step is refused), for `"counter":63` emits nothing, and otherwise calls
`counts.ask`'s own handler. `variant_front_root` replaces the `initial` table of Front's `declare.rows` with one whose
endpoint is `/other`. `variant_refusing_front_root` (`variant_http.c`) replaces the `http.refused` handler of Front's `http.route`
with one that emits `io.line`, a kind its descriptor does not declare, so a refused request's step is refused and the client gets
the bare 500 (`a_refused_front_step_on_http_refused_gets_a_bare_500`).

## Choices where the contract is silent

- 16 clients per `hostsim` run: `every_row_of_5_6s_table_is_served` runs the six calls that make 5.6's starting state
  and the five rows that need it in one run, then the nine argument rows in a second run.
- The replay after each test runs `evreplay` with the kit's own memory (6 MiB): `hostsim_replay` uses the template's
  memory, which `demo_served_host` sizes for the host (one group) while replay needs two group slots, so it answers
  `EVREPLAY_MEMORY` for this template.
- The idle test does not replay: replay checksums every state after every step, and an hour of ticks takes more than
  ten seconds to replay.
- Item 9 checks the stored file, the blob directory, the records and the lines `hostsim` captures. The HTTPS driver
  writes its operator lines to file descriptor 2 itself, not through the root's `say`, so the refusal line
  (`https: <host>: answer refused (<n> bytes): ...`) is not captured and not checked here.
- Item 9's captured-secret and Basic-form cases need a request with capture rules or a Basic authorization; the
  served application makes no such request (its one outgoing call is the key fetch), so they are not here.

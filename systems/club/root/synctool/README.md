# synctool: status and "sync now" for the outside systems

A tool module over the adapters of `clubd` (`club_adapter_t`, `systems/club/base/kit`). It exports
`synctool_toolset` with two tools, `get_sync_status` and `sync_now`. The contract is `plan/wave2/platform.md`
section 7 with the rulings of `plan/wave2.md` section 11 (12, 13, 16, 26, 28, 30); this file states what the tests
pin, including where the rulings changed the section.

## Binding

- `synctool_toolset.bind(ctx, env)` copies `*env` into the `synctool_ctx_t`; false for a NULL argument. It leaves
  the adapter list and `bound` alone.
- `synctool_use_adapters(ctx, list, n)` copies the `n` pointers in order, clears the other slots and sets `bound`.
  False, with the context unchanged, for: NULL `ctx`; `list` NULL with `n > 0`; `n > SYNCTOOL_ADAPTERS_MAX`; a NULL
  adapter, or one with NULL `name` or `status`; two names equal under ASCII case folding. `n = 0` (any `list`) is
  accepted: bound, no adapters.
- Not bound (also a NULL tool context): both tools answer `Failed: the sync status is not available.` as a tool
  error, after the argument checks below.

A tool returns false (an internal error for `lib/fmt/mcp`) only for NULL `text` or `is_error`, arguments that are
neither absent nor a JSON object, or `text` overflowing.

## Status line

The status comes from `adapter->status(club_slice(env, adapter->sync_slice), &st)` on a zeroed `st`; the tool
reads nothing else (sync bookkeeping lives in the adapter's sync slice, ruling 26). Every line ends with LF.

```
<name>: last successful pull <time|never>; last failure <failure>; waiting changes <w>; failed changes <f>[; skipped records <s>]; <idle|a call is running now>.
<name>: status unavailable.
```

- `status unavailable` when the slice is missing (no fold writes that id) or `status` returns false.
- `<time>` is local time `YYYY-MM-DD HH:MM` (`lib/fmt/eutime`, `CLUB_UTC_OFFSET_S`; ruling 13 replaces the UTC form
  of the section). Time 0 is `never`. A time below 0 is shown as 0 would be (`1970-01-01 02:00`), one after the
  last minute eutime knows as `2199-12-31 23:59`.
- `<failure>`: `none` when `last_failure_utc` is 0, else `<time>: <words>`. One exception (ruling 28): when the
  outcome is `CLUB_NET_NOT_CONFIGURED` and there is no failure time, it is `not configured`, so the reason is never
  hidden.
- Words for `last_outcome`: refused by the outside system, could not reach the outside system, timed out, the
  answer could not be read, the answer was too large, the credentials were refused, the outside system asked to
  slow down, not configured; any other value (also `CLUB_NET_OK`) `unknown outcome N`.
- `; skipped records <s>` only when `skipped_records` is not 0 (ruling 30).
- `in_flight` not 0 means a call is running.

## `get_sync_status`

Flags `MCP_TOOL_READ_ONLY` alone (ruling 12); submits nothing. Output: `No outside systems are connected.`, or
`1 outside system.` / `N outside systems.` followed by one status line per adapter in registry order. Any argument:
`Bad argument <key>: get_sync_status takes no arguments.` for the first key.

## `sync_now`

Flags `MCP_TOOL_IDEMPOTENT`. Checks, in this order, before anything is submitted (all tool errors):

1. each member in source order: a key other than `system`: `Bad argument <key>: sync_now takes only system.`;
   `system` not a string: `Bad argument system: it must be a string.`
2. not bound: `Failed: the sync status is not available.`
3. no adapters: `Refused: no outside systems are connected.`
4. `system` matching no adapter name under ASCII case folding: `Bad argument system: no outside system is named
   "<value>"; the names are <name>, <name>.`

Then one `CLUB_SYNC_NOW {adapter = id}` per chosen adapter (the named one, or all), in registry order, through
`club_submit` with room for `SYNCTOOL_FACTS_CAP` (2) facts; a sync reactor normally answers with signals only.
The first result other than `CLUB_SUBMIT_OK` (also `TOO_MANY_FACTS`) stops: `Failed: the sync request for <name>
could not be recorded; nothing more was requested.` Otherwise: `Requested a sync of <name>[, <name>]...; it runs
in the background.` and the status line of each chosen adapter as it is after the requests.

## Limits

- At most `SYNCTOOL_ADAPTERS_MAX` (4) adapters. Client text echoed in an error (a key, a `system` value) is cut to
  `SYNCTOOL_ECHO_BYTES` (64) bytes on a UTF-8 character boundary, so the answer stays far below the 24,000-byte
  budget of ruling 16 and is valid UTF-8 (jdom hands over valid UTF-8 only).
- No allocation, no statics written, no I/O; the sink is the only effect.

## Layout

- `synctool.h`: the public header. `src/synctool_impl.h`: shared internals.
- `src/synctool.c`: tool table, texts, `bind`, `synctool_use_adapters`. `src/synctool_tools.c`: both tools and
  their argument checks. `src/synctool_status.c`: status line, outcome words, local time. `src/synctool_text.c`:
  text helpers and case-folded names.
- `tests/stfx.c`: three invented adapters (`till`, `doors`, `shop`) whose sync modules fold a status fact and
  answer `CLUB_SYNC_NOW` for their own id with `CLUB_NET_WANTED`, composed through `hub` and seen through
  `hub_memlog_t.signals`; plus `mute` (status refused), `lost` (slice missing), `TILL` (a case twin), and a sink
  wrapper that counts submits and can fail them. `tests/synctool_table_test.c`, `tests/synctool_status_test.c`,
  `tests/synctool_now_test.c`: one test per rule, outputs compared as whole text.
- `tests/synctool_args_fuzz.c` (`c_fuzz`): the first byte picks the tool and 0 to 4 adapters, the rest is parsed
  as JSON arguments; asserts a true return exactly for absent or object arguments, an answer of 1 to 24,000 bytes
  of valid UTF-8, nothing submitted with a tool error, and nothing ever submitted by `get_sync_status`.

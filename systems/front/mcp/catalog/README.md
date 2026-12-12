# front.mcp catalog (the club's Front)

The subsystem catalog of the `mcp` subsystem of the `front` system of the club application (Front, system 3,
scope 1, kinds from 4096): Front's serving catalog. `plan/wave5/host.md` section 2 (the module table), section 3 and
section 7.1 are the contract. It has no entries of its own. It lists the ten library catalogs whose generic modules
Front's `mcp` instantiates, in the order of section 7.1, so each library entry has a kind in Front.
The order fixes the kind numbers. The lead's ruling lists ten libraries in the order of section 7.1, `outcall` last
(Front has an `outcall.queue` instance and an `outcall.request` outlet).

| Index | Kind | Entry | Library |
|---|---|---|---|
| 0 | `MCP_CLOCK_TICK` 4096 | `clock.tick` | `clock` |
| 1 | `MCP_IO_LINE` 4097 | `io.line` | `io` |
| 2 | `MCP_IO_BLOB_PART` 4098 | `io.blob_part` | `io` |
| 3 | `MCP_IO_BLOB_CLOSE` 4099 | `io.blob_close` | `io` |
| 4 | `MCP_IO_BLOB_STORED` 4100 | `io.blob_stored` | `io` |
| 5 | `MCP_HTTP_RECEIVED` 4101 | `http.received` | `http` |
| 6 | `MCP_HTTP_REFUSED` 4102 | `http.refused` | `http` |
| 7 | `MCP_HTTP_CLOSED` 4103 | `http.closed` | `http` |
| 8 | `MCP_HTTP_SEND` 4104 | `http.send` | `http` |
| 9 | `MCP_CALL_REQUEST_1` 4105 | `call.request_1` | `call` |
| 10 | `MCP_CALL_REQUEST_2` 4106 | `call.request_2` | `call` |
| 11 | `MCP_CALL_REQUEST_3` 4107 | `call.request_3` | `call` |
| 12 | `MCP_CALL_REQUEST_4` 4108 | `call.request_4` | `call` |
| 13 | `MCP_CALL_REQUEST_5` 4109 | `call.request_5` | `call` |
| 14 | `MCP_CALL_REQUEST_6` 4110 | `call.request_6` | `call` |
| 15 | `MCP_CALL_REQUEST_7` 4111 | `call.request_7` | `call` |
| 16 | `MCP_CALL_REQUEST_8` 4112 | `call.request_8` | `call` |
| 17 | `MCP_CALL_REQUEST_9` 4113 | `call.request_9` | `call` |
| 18 | `MCP_CALL_REQUEST_10` 4114 | `call.request_10` | `call` |
| 19 | `MCP_CALL_REQUEST_11` 4115 | `call.request_11` | `call` |
| 20 | `MCP_CALL_REQUEST_12` 4116 | `call.request_12` | `call` |
| 21 | `MCP_CALL_REQUEST_13` 4117 | `call.request_13` | `call` |
| 22 | `MCP_CALL_REQUEST_14` 4118 | `call.request_14` | `call` |
| 23 | `MCP_CALL_REQUEST_15` 4119 | `call.request_15` | `call` |
| 24 | `MCP_CALL_REQUEST_16` 4120 | `call.request_16` | `call` |
| 25 | `MCP_CALL_ASKED` 4121 | `call.asked` | `call` |
| 26 | `MCP_CALL_REPLY` 4122 | `call.reply` | `call` |
| 27 | `MCP_DECLARE_ROW` 4123 | `declare.row` | `declare` |
| 28 | `MCP_ENDPOINTS_VERDICT` 4124 | `endpoints.verdict` | `endpoints` |
| 29 | `MCP_CALLER_ASK` 4125 | `caller.ask` | `caller` |
| 30 | `MCP_CALLER_KNOWN` 4126 | `caller.known` | `caller` |
| 31 | `MCP_CALLER_GONE` 4127 | `caller.gone` | `caller` |
| 32 | `MCP_CALLER_REFUSED` 4128 | `caller.refused` | `caller` |
| 33 | `MCP_MCPSERVE_PENDING` 4129 | `mcpserve.pending` | `mcpserve` |
| 34 | `MCP_MCPSERVE_RESUMED` 4130 | `mcpserve.resumed` | `mcpserve` |
| 35 | `MCP_SIGNIN_ISSUER` 4131 | `signin.issuer` | `signin` |
| 36 | `MCP_SIGNIN_KEYS_WANTED` 4132 | `signin.keys_wanted` | `signin` |
| 37 | `MCP_SIGNIN_FETCH_NOW` 4133 | `signin.fetch_now` | `signin` |
| 38 | `MCP_SIGNIN_FETCH_STATUS` 4134 | `signin.fetch_status` | `signin` |
| 39 | `MCP_SIGNIN_KEYS_FETCHED` 4135 | `signin.keys_fetched` | `signin` |
| 40 | `MCP_OUTCALL_WANT` 4136 | `outcall.want` | `outcall` |
| 41 | `MCP_OUTCALL_GO` 4137 | `outcall.go` | `outcall` |
| 42 | `MCP_OUTCALL_RESULT` 4138 | `outcall.result` | `outcall` |
| 43 | `MCP_OUTCALL_DONE` 4139 | `outcall.done` | `outcall` |
| 44 | `MCP_OUTCALL_REQUEST` 4140 | `outcall.request` | `outcall` |
| 45 | `MCP_OUTCALL_ANSWERED` 4141 | `outcall.answered` | `outcall` |

`http.received` carries `headers` at offset 47 (`u8`, range 0..7, `range field headers 0 7` in `mcp.lock`): one bit per MCP
header line present, `HTTP_HEADER_VERSION` 1, `HTTP_HEADER_METHOD` 2, `HTTP_HEADER_NAME` 4, whatever the value's length.
A part longer than 0 bytes with its bit clear is refused by the reader. `mcpserve.pending` (kind 4129) carries the same
byte as `headers` at offset 34 (`u8`, range 0..7, a second `range field headers 0 7` in `mcp.lock`, after its
`email_bytes` line), followed by one reserved byte at 35; the record is still 40 bytes. The kind table above is unchanged.

Totals: 10 libraries, 48 entries (limits: 16 libraries, 4,095 entries, 4,096 kinds per scope).

## `clock.wake`

`clock.wake` (`MCP_CLOCK_WAKE` 4142, index 46) is appended after the last entry, so no kind listed before it moves;
`clock.tick` is now 16 bytes (`at_s`, `asked_s`), so its line and the head of `mcp.lock` changed and the lock was
produced again with `tools/evlock.py write`. `tests/mcp_wake_test.c` checks both against `tests/mcp_before_wake.lock`,
this catalog's lock before the wake (`no_listed_kind_moves`, `every_listing_lock_is_produced_again`). No module emits or
folds the wake yet.

## `signin.hold`

`signin.hold` (`MCP_SIGNIN_HOLD` 4143, index 47, P767) is appended after the wake, so no kind moves; the lock grew by
its line and a new head. It is an input of Front: the root posts it as a setting and `signin.fetch` folds it into
`signin.pace` `hold_slots`.

## Files

| File | Content |
|---|---|
| `mcp_catalog.h`, `mcp_catalog.c` | the kind constants, the entry list and the catalog |
| `mcp.lock` | produced by `python3 -I -B tools/evlock.py write systems/front/mcp/catalog` |
| `tests/mcp_lock_test.c` | layout and the lock against the catalog through `lib/rt/evcat` |
| `tests/mcp_catalog_test.c` | name, scope, order, every kind number pinned, pointer equality, no collision, limits, lock lines and head |
| `tests/mcp_table_test.c` | walks the ten libraries: each entry's pointer, name, fixed size, tail and lock line |

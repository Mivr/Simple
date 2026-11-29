# lib/fmt/jsonrpc: JSON-RPC 2.0 codec

Parses one request or notification and writes result and error responses. Generic: it knows nothing about MCP or
HTTP. Parsing goes through `jdom` (the DOM lives in the caller's arena); writing goes through the streaming writer
`jw`. No malloc, no globals, no recursion, no I/O, no state between calls (re-entrant).

Dependencies: `//lib/base/core:core`, `//lib/fmt/jdom:jdom`, `//lib/fmt/jw:jw` (all three exported: the header
includes them). First user: `lib/fmt/mcp`.

## `jsonrpc_parse(scratch, body, out)`

Accepts exactly one request (with an `id`) or one notification (without).

| Result | Code | When |
|---|---|---|
| `JSONRPC_OK` | 0 | `*out` is filled |
| `JSONRPC_PARSE_ERROR` | -32700 | not JSON, a jdom limit exceeded, the arena too small, or a NULL argument |
| `JSONRPC_INVALID_REQUEST` | -32600 | JSON, but not a single request or notification |

The non-zero results are the JSON-RPC error codes, so they can be passed to `jsonrpc_error` as `code`.

Checks, in this order:

1. The body is JSON by jdom's grammar (RFC 8259, strict UTF-8, no BOM, nothing after the root). A repeated member
   key anywhere in the body (`{"id":1,"id":2}`, or inside `params`) is not JSON for jdom, so it is PARSE_ERROR,
   never "last one wins".
2. The root is an object. A JSON array (a batch) or a scalar is INVALID_REQUEST.
3. `id`, if present, is a string or an integer. An integer is a JSON integer literal `-?(0|[1-9][0-9]*)` with no
   fraction and no exponent, in `[INT64_MIN, INT64_MAX]`; `-0` is 0. `null`, `true`/`false`, an object, an array,
   a fraction (`1.5`, even `1.0`), an exponent (`1e2`) or an integer out of range is INVALID_REQUEST. No `id`:
   `out->id.kind` is `JSONRPC_ID_NONE` (a notification).
4. `jsonrpc` is a string that decodes to exactly `2.0`.
5. `method` is a string (any string, the empty one included; deciding it names nothing is the caller's business).
6. `params`, if present, is an object or an array. `out->params` is NULL when it is absent.

Unknown members are ignored. Member names and values are compared by their decoded bytes (`"jsonrpc"` is
`jsonrpc`). A string id or method is kept decoded: it may be empty and may hold NUL bytes; jdom guarantees it is
valid UTF-8, so writing it back always works and re-escapes it.

Limits: jdom's defaults (`json_limits_default()`): nesting depth 64 (the root object counts 1, so `params` may nest
63 deep), body 8 MiB, any decoded string or key 1 MiB, 1,048,576 values. In practice the size of `scratch` is the
binding limit. Exceeding any of them is PARSE_ERROR, even for a body that would otherwise be INVALID_REQUEST: the
parse fails before the shape is looked at.

Arguments: NULL `out` is PARSE_ERROR and touches nothing. NULL `scratch`, or `body.ptr == NULL` with
`body.len > 0`, is PARSE_ERROR.

`*out` after a result other than OK (with `out` non-NULL): `method` is `{NULL,0}`, `params` is NULL and `id` is kind
NONE, except for an INVALID_REQUEST whose root is an object with a valid `id` member: `out->id` then holds that id,
so the caller can echo it in the error response as JSON-RPC 2.0 asks (kind NONE is echoed as `"id":null`).

Memory: the DOM and every decoded string (`out->id.s`, `out->method`, `out->params`) live in `scratch`. On
PARSE_ERROR the arena is rewound to exactly its state before the call. On OK and on INVALID_REQUEST the DOM stays in
it (`out->id.s` may point there); the caller rewinds to a mark it took before the call.

Complexity: `json_parse` on the body (linear in its length) plus three member lookups on the root object.

## Writers

- `jsonrpc_result_begin(w, id)` writes `{"jsonrpc":"2.0","id":<id>,"result":` and leaves the writer positioned for
  the result value; the caller writes exactly one JSON value and calls `jsonrpc_result_end(w)`, which closes it.
- `jsonrpc_error(w, id, code, message, data_supported, n_supported)` writes one complete error response.

Wire format, compact, members in this order:

```
{"jsonrpc":"2.0","id":7,"result":<value>}
{"jsonrpc":"2.0","id":"a\"b","error":{"code":-32022,"message":"m","data":{"supported":["x","y"]}}}
```

- The id is echoed with its type, the same rule for both writers: kind INT as a JSON integer (decimal,
  `-9223372036854775808` included), kind STR as a JSON string escaped by jw (`"` and `\` escaped, bytes < 0x20 as
  `\u00xx`, UTF-8 verbatim). A NULL id, kind NONE or any other kind value writes `null` (a result with a null id
  is the caller's error; the writer does not refuse it).
- `data` is written only when `data_supported` is non-NULL and `n_supported > 0`; an empty list is never written.
- Each response is one JSON value: on a fresh writer it is the root (`json_w_done` holds afterwards); inside an
  open array it is an element. Where a value is not allowed (an object awaiting a key, after a root value) the
  writer enters its error state.
- The writers return nothing. Failure (a NULL or failed writer, invalid UTF-8 in `message` or a supported string,
  an overflowed buffer) shows in the writer's sticky state: `json_w_ok` / `json_w_done` are false.
- Overflow: jw appends whole tokens through `core_buf` (all-or-nothing, sticky overflow), so the buffer then holds a
  prefix of the response that is not valid JSON and later writes do nothing. The caller discards it: re-initialise
  the buffer and the writer (`core_buf_init`, `json_w_init`; truncating is not enough, overflow stays set) before
  writing a shorter response.
- Cost: O(bytes written).

## Layout

- `jsonrpc.h`: the public header.
- `src/jsonrpc.c`: parser and writers.
- `tests/parse_test.c`: acceptance and every rejection rule. `tests/id_test.c`: id range, types and strings.
  `tests/limits_test.c`: depth, input, string and arena limits. `tests/write_test.c`: every writer output parsed
  back with jdom. `tests/echo_test.c`: parsed ids echoed back, overflow. `tests/parse_fuzz.c` (`c_fuzz`): arbitrary
  bytes into the parser with a 64 KiB arena; every accepted id is echoed in an error and a result response, and
  both must parse back with jdom carrying the same id.

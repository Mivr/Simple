# mcp: the MCP server protocol layer

`mcp_handle` turns one HTTP request (the body plus the values of the headers `MCP-Protocol-Version`, `Mcp-Method`
and `Mcp-Name`) into one HTTP status and one response body. It serves both protocol eras on the same entry point,
as [docs/mcp-clients.md](../../../docs/mcp-clients.md) ("Requirements") specifies. That document is the authority;
this file says how it was implemented and what was decided where it is silent.

Generic: the server identity, its toolsets (each a const table of tools with its own context) and an optional
admission callback are handed in by the caller. No malloc, no globals, no
recursion, no I/O, no state between calls. Re-entrant as far as the caller's tools are.

Not here (they belong to the composition root): the HTTP method, the path, `Origin`, `405`, `413`, the well-known
OAuth paths, `Content-Type`, `Mcp-Session-Id`. Header values arrive already trimmed; the HTTP layer matches header
names case-insensitively.

Dependencies: `//lib/base/core:core` and `//lib/fmt/jdom:jdom` (exported, the header includes them),
`//lib/fmt/jsonrpc:jsonrpc` and `//lib/fmt/jw:jw` (private).

## The call

`mcp_handle(srv, in, scratch, text_scratch, body, out)`

- `in->protocol_version`, `in->method`, `in->name`: a header that is absent is `{NULL, 0}`. A header that is present
  but empty has a non-NULL pointer and length 0.
- `scratch`: the parsed request, each tool schema while it is listed, and a 64-entry stack (1 KiB on 64-bit) to
  re-emit a schema. Rewound to its mark on entry before returning, whatever happens.
- `text_scratch`: the text a tool writes. Passed to the tool as `text`.
- `body`: the response. The caller sends it with `Content-Type: application/json` when `out->has_body`.

`body` and `text_scratch` must be fresh: initialised with `core_buf_init`, empty and not overflowed, and distinct.
The caller initialises both before every call.

| Return | When | `*out` | `body` |
|---|---|---|---|
| `true` | a response was produced | `status` 200, 202, 400, 404 or 500; `has_body` false exactly for 202 | one complete JSON object, or empty for 202 |
| `false` | invalid arguments (below) | `{500, false}` when `out` is not NULL | emptied when not NULL |
| `false` | `body` overflowed: too small for the response, and therefore for any response | `{500, false}` | emptied (its overflow flag stays set) |

Invalid arguments: `srv`, `in`, `scratch`, `text_scratch`, `body` or `out` NULL; `text_scratch == body`; a buffer
that is not fresh; `srv->toolsets` NULL with `n_toolsets > 0`; a toolset with `tools` NULL and `n_tools > 0`; a tool
whose `flags` is not 0, `MCP_TOOL_READ_ONLY`, `MCP_TOOL_DESTRUCTIVE`, `MCP_TOOL_IDEMPOTENT` or both of the last two
(read-only stands alone: it implies idempotent and not destructive); two tools with the same name (byte comparison)
anywhere in the server, in one toolset or across two; any slice in `in`, `srv` or a tool with a NULL pointer and a
non-zero length. The server is checked on every call (at most a few thousand short name comparisons).

Why `false` on a small `body`: `core_buf` overflow is sticky and only `core_buf_init` clears it, which needs the
storage the caller owns. So a truncated body is never left behind and never paired with a status: the caller answers
`500` with no body. The test `body_one_byte_larger_than_the_response_is_enough` pins the boundary: a response of
`n` bytes needs a `body` of capacity `n + 1` (the NUL `core_buf` keeps).

## Eras

"Modern" is protocol `2026-07-28`. "Legacy" is `2025-11-25`, `2025-06-18` and `2025-03-26` (the revisions the
document names; `2024-11-05` is not served). Served versions, in this order (also `supportedVersions` and
`data.supported`): `2026-07-28`, `2025-11-25`, `2025-06-18`, `2025-03-26`.

Which rules a request gets, first match wins (the document's order, minus the HTTP step):

| # | Condition | Answer |
|---|---|---|
| 1 | the body is not JSON (`-32700`), or is JSON but not one request or notification: an array (a batch), a scalar, a bad `jsonrpc`, `method` or `params`, an `id` that is null, fractional or not a string or integer (`-32600`) | 400 with that error; `id` echoed when the root object holds a valid one, else `null` |
| 2 | no `id` (a notification, any method, any headers, either era) | 202, no body |
| 3 | method `initialize` | legacy handshake; headers and `_meta` are ignored |
| 4 | `params._meta` has the member `io.modelcontextprotocol/protocolVersion` (any type) | modern rules |
| 5 | the `MCP-Protocol-Version` header is present and is not a legacy version | modern rules |
| 6 | otherwise (header absent, meaning `2025-03-26`, or a legacy version) | legacy rules |

Rule 5 is how a legacy request with an invalid or unsupported header gets its `400`: it is judged by the modern
admission below and gets `-32022` (header `1999-01-01`) with the supported list.

### Modern admission, in this order

| Check | Failure |
|---|---|
| `MCP-Protocol-Version` header present | 400, `-32020` |
| that header is a served version | 400, `-32022`, `data.supported` |
| `Mcp-Method` present; for a body method `tools/call` also `Mcp-Name` | 400, `-32020` |
| `Mcp-Method` equals the body `method` byte for byte; for `tools/call`, `params.name` is a string and `Mcp-Name` names it | 400, `-32020` |
| `params._meta` is an object whose `io.modelcontextprotocol/protocolVersion` is a string and `io.modelcontextprotocol/clientCapabilities` is an object | 400, `-32602` |
| `_meta` version equals the header | 400, `-32020` |
| that version is `2026-07-28` | 400, `-32022`, `data.supported` |

`Mcp-Name`: a value of the form `=?base64?<b64>?=` is decoded (RFC 4648 standard alphabet, padded, canonical: the
unused bits of the last quantum must be zero) and the bytes are compared with `params.name`; malformed base64 is a
mismatch. Any other value is compared as raw bytes, so a UTF-8 name sent raw also matches. `Mcp-Name` is not looked
at for other methods.

## Methods

| Era | Method | Result |
|---|---|---|
| modern | `server/discover` | `supportedVersions`, `capabilities: {"tools": {}}`, `_meta["io.modelcontextprotocol/serverInfo"]: {name, version}`, `instructions` when set, `resultType: "complete"`, `ttlMs: 3600000`, `cacheScope: "public"` |
| modern | `tools/list` | `tools`, `resultType: "complete"`, `ttlMs: 300000`, `cacheScope: "public"` |
| modern | `tools/call` | `content`, `isError`, `resultType: "complete"` |
| legacy | `initialize` | `protocolVersion`, `capabilities: {"tools": {}}`, `serverInfo: {name, version}`, `instructions` when set |
| legacy | `ping` | `{}` |
| legacy | `tools/list` | `tools` |
| legacy | `tools/call` | `content`, `isError` |

`initialize` never fails: a requested legacy version is answered with itself; any other value (unknown, `2026-07-28`,
absent, not a string, `params` absent or an array) is answered with `2025-11-25`. `notifications/initialized` is a
notification (rule 2). `ping` and `initialize` do not exist in the modern era; `server/discover` does not exist in the
legacy era: both are "method not found". Optional strings (`instructions`, a tool's `title` and `description`) are
left out when empty. `listChanged` is never sent. `ttlMs` and `cacheScope` are this module's choice (the document's
examples; the data is public and the server has no auth).

## Tools

`tools/list` lists toolset 0's tools in table order, then toolset 1's, and so on; an empty toolset lists nothing.
Each entry is `name`, `title` and `description` when set, `inputSchema`, and `annotations`, the same text in every
served version (annotations exist since `2025-03-26`):

| `flags` | `annotations` |
|---|---|
| `MCP_TOOL_READ_ONLY` | `{"readOnlyHint":true}` |
| 0 | `{"readOnlyHint":false,"destructiveHint":false,"idempotentHint":false}` |
| `MCP_TOOL_DESTRUCTIVE` | `{"readOnlyHint":false,"destructiveHint":true,"idempotentHint":false}` |
| `MCP_TOOL_IDEMPOTENT` | `{"readOnlyHint":false,"destructiveHint":false,"idempotentHint":true}` |
| both | `{"readOnlyHint":false,"destructiveHint":true,"idempotentHint":true}` |

`destructiveHint` is always written for a write tool because the protocol's default for it is `true`. Every call parses each `input_schema` with jdom and re-emits the DOM
through the writer (compact, members in source order, numbers verbatim, strings re-escaped). A schema that is not
JSON, not exactly one value, has a repeated key, is not an object whose `type` is the string `"object"`, or nests
deeper than 60 levels (64, the writer's limit, minus the four levels around it) makes the whole `tools/list` a 500.
Tool names are not checked against the document's SHOULD (1 to 128 of `A-Z a-z 0-9 _ - .`): they are the table's
business, and must be valid UTF-8 like every other table string.

`tools/call`, after admission:

| Case | Answer |
|---|---|
| `params.name` absent or not a string | `-32602` (modern: header mismatch first, see admission) |
| no tool has that name (byte comparison, case-sensitive) | `-32602` "Unknown tool" |
| `arguments` present and not an object (`null` included) | `-32602`; the tool is not called |
| `srv->admit` set and it overflows `text_scratch` (whatever it answers) | 500, `-32603`; the tool is not called |
| `srv->admit` returns false | 200, its text with `"isError":true` (+ `resultType` modern); the tool is not called; text that is not UTF-8 is 500, `-32603` |
| the tool's `call` is NULL, returns false, or overflows `text_scratch` | 500, `-32603` |
| the text is not valid UTF-8 | 500, `-32603` |
| otherwise | 200, `{"content":[{"type":"text","text":<text>}],"isError":<is_error>}` (+ `resultType` modern) |

Admission: after the name is found and `arguments` is absent or an object, `admit(admit_ctx, toolset, tool,
text_scratch)` is called with the indices of the tool (its toolset in `srv->toolsets`, the tool in that table).
True: `text_scratch` is emptied and the tool runs. `admit` NULL admits every call. `admit` is called for no other
method and for no call that failed before it.

`call` gets its own toolset's `ctx`, `arguments` (NULL when absent; the DOM lives in `scratch` and is valid during the call)
and `text_scratch`. `tools/call` does not read the tool's schema and does not validate the arguments against it.

## Families

`srv->families` / `n_families` (after `admit_ctx`) switch the server to family mode. With `n_families` 0 nothing
changes, byte for byte. A family (`mcp_family_t`: `name`, `title`, `summary`, `actions`) is one listed tool that runs
one of several tools: each action (`mcp_action_t`: `name`, `summary`, `tool`) names the tool it runs, in any toolset.
Contract: `plan/wave3/families.md` section 3.

Validity in family mode, on every call (otherwise `mcp_handle` returns false with `{500, false}`): `families` not
NULL; every family with a non-empty name, valid strings and at least one action; every action with a non-empty name,
a valid summary and a `tool` that names a tool of the server; no two families with one name, no two actions of one
family with one name; every tool of every toolset is the tool of exactly one action.

`tools/list` lists the families only, in table order: `name`, `title` (when set), the composed description, the
merged schema and the annotations of the union flags.

- Description: the summary, a newline, `Give action and that action's arguments; others are refused. Answers may
  name an action by its old tool name, shown in parentheses.`, then per action a newline and `- <action> (<tool>):
  <summary> Arguments: <p1>, <p2> (required).` (the tool schema's `properties` in source order, ` (required)` for
  those in its `required`), or ` No arguments.`.
- Schema: `{"type":"object","properties":{"action":{"type":"string","enum":[<actions>],"description":"What to do:
  one of the actions in the tool description."},<merged>},"required":["action"],"additionalProperties":false}`.
  Properties in order of first appearance. A property used by several actions takes the first use's members in its
  order; the uses must serialise identically without `description`, `enum`, `minimum`, `maximum` and `default`
  (otherwise the whole `tools/list` is a 500). `enum`: the union in order of first appearance when every use has one,
  else left out. `minimum` / `maximum`: the least / greatest when every use has an integer, the common text when all
  are equal, else left out. `default`: kept when every use has the same text. `description`: the uses grouped by equal
  text, each group `<action>, <action>: <text>` (or `<action>.` without text), joined by a space after a `.` and by
  `; ` otherwise.
- Flags: read-only when every tool is; otherwise destructive when any tool is, idempotent when every tool is
  read-only or idempotent.

`tools/call` in family mode, after the name check: a name that is not a family but is the tool of an action is a tool
error `Unknown tool <tool>: it is now the tool <family> with action <action>.`; any other unknown name is `-32602`;
`arguments` not an object is `-32602`; a missing `action` is the tool error `action: required; give one of <a>, <b>.`
and an `action` that is not one of the family's names (or not a string) is `action: give one of <a>, <b>.` None of
these calls `admit` or a tool. Otherwise the arguments without the top-level `action` are rewritten into `scratch`
(a buffer of three times the request body plus two bytes, then parsed again; never NULL, `{}` when only `action` was
given), `admit` gets the indices of the action's tool, and that tool runs with its own toolset's `ctx`. A `scratch`
too small for the rewrite is a 500 and runs nothing.

## Statuses and error codes

| Code | Message | Modern | Legacy |
|---|---|---|---|
| `-32700` | Parse error | 400 | 400 |
| `-32600` | Invalid Request | 400 | 400 |
| `-32020` | Header mismatch: ... | 400 | (only via rule 5) |
| `-32022` | Unsupported protocol version, `data.supported` | 400 | 400 (via rule 5) |
| `-32601` | Method not found | 404 | 200 |
| `-32602` | Invalid params: ... / Unknown tool | 400 | 200 |
| `-32603` | Internal error | 500 | 500 |
| none | notification | 202, no body | 202, no body |

Error objects are `{"code", "message"}` plus `data` only for `-32022`. `-32603` echoes the request id when the request
was parsed, `null` otherwise. A response that cannot be written for a reason other than overflow (a table string or a
tool text that is not UTF-8, a bad schema) is replaced whole by the `-32603` response.

## Limits

- Request: jdom's defaults through `jsonrpc_parse` (depth 64, 8 MiB, strings 1 MiB). Over a limit: `-32700`, 400.
- `scratch` too small to parse the request: 500 `-32603` with `id` null (it is the server's limit, not the client's
  error; told apart from bad JSON by parsing once more on that path). Too small for a schema or its re-emit stack:
  500 `-32603` with the id. Any arena size gives a complete response (`every_arena_size_answers_a_complete_response`).
- `text_scratch` too small: the tool's problem by contract (it returns false), answered 500.
- `body`: see "The call". A `tools/call` response is at most about `6 x text + 6 x id + 120` bytes (control bytes are
  escaped as `\u00xx`); a `tools/list` response is fixed for a given table.
- Cost: linear in the body plus the schema texts; a tool lookup is linear in the number of tools; the duplicate
  name check is quadratic in it; a `_meta` lookup is linear in
  the members of `params` and `_meta`.

## Inherited points that are inferred or unverified

1. The era order (rules 3 to 6) is the document's inferred reading of the dual-era rule.
2. HTTP 400 for `-32700`, `-32600` and a batch is the document's choice, not the specification's.
3. The legacy status for JSON-RPC errors is not specified: 200 was chosen (the error is in the body; legacy clients
   read it there).
4. The status for an unknown tool is not specified in either era: 400 modern (like the other `-32602`), 200 legacy.
5. Parse errors answer `"id": null` (JSON-RPC 2.0); the MCP text says "no id". The document leaves both open.
6. The order of the modern checks is not specified; the one above makes an unsupported version always visible as
   `-32022` and a missing header as `-32020`. A header version that differs from `_meta` while both are served is
   `-32020`; when the header version is not served it is `-32022` (the conformance script accepts either).
7. A `_meta` version that is a legacy version under modern rules is `-32022` although `data.supported` lists it:
   legacy versions are served only through `initialize`-era requests.
8. Modern fields are not mixed into legacy results (document point 11).
9. The base64 form of `Mcp-Name` is decoded strictly; the specification's exact grammar was not available.
10. No client is known to honour `ttlMs`; the values are the document's examples.

## Layout

- `mcp.h`: the public header.
- `src/internal.h`: the call context and the functions shared by the sources.
- `src/mcp.c`: arguments, parsing, era choice, dispatch, the final answer. `src/era.c`: era rules and modern
  admission. `src/name.c`: `Mcp-Name` comparison and base64. `src/version.c`: the served versions.
  `src/methods.c`: `initialize`, `server/discover`, `ping`, `tools/list`. `src/call.c`: `tools/call`.
  `src/emit.c`: schema validation and DOM re-emission. `src/valid.c`: the server's validity (strings, toolsets,
  flags, unique names). `src/write.c`: writer and error helpers. `src/famvalid.c`: the validity of families.
  `src/famlist.c`: one family in `tools/list` and its flags. `src/famtext.c`: its description. `src/famschema.c`:
  its merged schema. `src/famcall.c`: `tools/call` of a family.
- `tests/fixture.c`: fake tools (`echo` echoes its arguments, `lookup` with a tool-level error, `café` with a
  non-ASCII name and escaped text, `broken` returns false, `garbled` writes invalid UTF-8), buffers and a path
  reader that parses every body back with jdom. `tests/legacy_test.c`, `tests/modern_test.c`,
  `tests/headers_test.c`, `tests/rpc_test.c`, `tests/tools_test.c`, `tests/limits_test.c`,
  `tests/annotations_test.c`: one test per rule. `tests/setfx.c`: servers of two or three toolsets whose tools answer
  the label of the context they get, duplicate names, and an admission callback that records its indices;
  `tests/toolsets_test.c` and `tests/admit_test.c` use it. `tests/famfx.c` (header `tests/famfx.h`): a server
  in family mode over two toolsets (tools echo their label and arguments), its broken variants and a recording
  admission; `tests/families_test.c` (listing, description, schema, flags, validity) and `tests/famcall_test.c`
  (dispatch, the rewrite, the three tool errors, admission indices, modern `Mcp-Name`, every arena size) use it.
  `tests/handle_fuzz.c` (`c_fuzz`): arbitrary bytes as the body, the three headers picked by the first two bytes from
  fixed lists (the top bit of the second byte picks the same toolsets in family mode, one family over all three
  tools), two fixed toolsets (each tool checks it gets its own toolset's context and runs only when admitted),
  an admission callback that refuses every third call, and fixed buffers; asserts a true return, a known status, `has_body` exactly when not
  202, an empty body for 202, a rewound arena, and that every body parses with jdom as one response object.

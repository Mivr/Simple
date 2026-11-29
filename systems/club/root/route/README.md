# route: the HTTP rules of the club MCP endpoint

One pure function from a parsed request (`httpsrv_req_t`), the `Origin` allow list and an `mcp_server_t` to a
reply: a status, at most one response header and a body. It owns the HTTP-level rules that
[docs/mcp-clients.md](../../../../docs/mcp-clients.md) ("Transport") gives to the composition root; everything
inside the JSON-RPC body is `lib/fmt/mcp`'s business. No allocation, no globals, no I/O.

Dependencies: `//lib/fmt/httpsrv`, `//lib/fmt/mcp`, `//lib/base/core` (all exported: the header uses their types).

## Rules, in this order (first match wins)

| # | Request | Reply |
|---|---|---|
| 1 | an argument is NULL, or the allow list has a NULL array with a non-zero count | `500`, no body |
| 2 | an `Origin` header is present and its value is not byte for byte one of the allowed origins (an empty value, `null` and a prefix of an allowed origin are not allowed) | `403`, no body |
| 3 | the path (the target up to `?`) is not exactly `/mcp` (covers every `/.well-known/...` OAuth and OpenID path and `/register`) | `404`, no body |
| 4 | the method is not `POST` (`GET`, `DELETE`, `HEAD`, `OPTIONS`, anything else) | `405` with `Allow: POST`, no body |
| 5 | `POST /mcp` | `mcp_handle` with the values of `MCP-Protocol-Version`, `Mcp-Method` and `Mcp-Name` (names matched case-insensitively by `httpsrv_header`; absent is `{NULL, 0}`) and the request body |

An absent `Origin` is allowed (clients call from their back ends). The `Origin` check comes first so that a
foreign page learns nothing, not even which paths exist.

Outcome of rule 5: a `mcp_out_t` with a body becomes that status with `Content-Type: application/json` and the
body; one without a body (`202`) has no body and no header. `mcp_handle` returning false (the body buffer is too
small, or an argument it refuses) becomes `500` with no body: `mcp` never hands back a truncated body.

`route_parse_error(rc)` is the reply to a request `httpsrv_parse` refused: `httpsrv_status_of(rc)` (`400`, `411`,
`413`, `431`, `501`, `505`) with no body; `NEED_MORE` and `DONE` are not errors and give `500`.
`route_bare(status)` is a reply with only a status.

`route_write(reply, out)` appends the reply as HTTP/1.1 through `httpsrv_write_response`, always with
`Connection: close` and `Content-Length`. It is false when the writer refuses (see `lib/fmt/httpsrv`: `out` too
small, a status it cannot express) or an argument is NULL.

## Memory

`route_work_t` is the caller's storage for one call: the `mcp` scratch arena, the tool text buffer and the body
buffer (both re-initialised on every call, as `mcp_handle` requires). The reply's body and header views point into
that storage and into static strings; they are valid until the next call with the same storage. `route_reply_t` is
small enough for the stack; `httpsrv_req_t` (about 1.6 KiB) is not, and stays in the caller's memory.

## Layout

- `route.h`: the public interface. `src/route.c`: the rules and the writer.
- `tests/route_test.c`: one test per rule, the writer's exact bytes, and a real `initialize` and `tools/list`
  round trip through `mcp_handle` whose response is parsed with `jdom`. The tool table is an invented one-tool
  table; the club's own tools are exercised in `systems/club/root/app`.

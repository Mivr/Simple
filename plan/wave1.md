# Wave 1: the first running system (an MCP server that lists calendar events)

*2026-11-29 · contracts for parallel tasks · orchestrator document*

## Goal

A single static binary, `clubd`, that:

1. replays a durable event log at start and folds it into a calendar slice;
2. listens on loopback and answers MCP requests over HTTP/1.1 (the public HTTPS address is a tunnel in front);
3. serves one read-only tool, `list_upcoming_events`, from the slice.

Client requirements are in [docs/mcp-clients.md](../docs/mcp-clients.md). The target architecture is
[docs/architecture.md](../docs/architecture.md); this wave builds on the event runtime that exists in `lib/rt`
(events `ev`, wiring `rxwire`, runtime `rx`, in-memory log `elog`).

## Rules for every task

- [AGENTS.md](../AGENTS.md) and `gate/AGENTS.md` apply in full. One task, one worktree, one branch `task/T<NNN>`.
- Touch only the paths your task lists. The public headers below are the contract: names, types and signatures are
  fixed. If one cannot work, stop and report; do not change it on your own.
- Static memory, no allocation, no recursion, functions at most 50 lines, files at most 500 lines, every return
  value checked. Pure modules reference only `memcpy`, `memset`, `memcmp`, `memchr` and their declared deps.
- Every module: one public header with a full contract comment in the style of `lib/rt/ev/ev.h`, `src/`, `tests/`
  (through the public header only, `ctest`), one `BUCK` using only `@gate//rules:c.bzl` macros.
- Code that reads outside input (T101, T102, T103) also ships a `c_fuzz` target.
- This repository is public: no real hostname, address, name or business data in code, tests or fixtures.
- Done means: `gate/tools/buck2 build //<your paths>/... ` passes in `toolchains//:linux_release` and
  `toolchains//:linux_san`, every result line is `pass`, and the whole `//lib/...` still passes in both.

## Module map

| Task | Module | Kind | Depends on |
|---|---|---|---|
| T100 | all headers below, with stub sources | contracts | - |
| T101 | `lib/fmt/httpsrv` | pure | `lib/base/core` (may use `httpdef`, `httphdr`, `httpchunk`) |
| T102 | `lib/fmt/jsonrpc` | pure | `lib/base/core`, `lib/fmt/jdom`, `lib/fmt/jw` |
| T103 | `lib/fmt/mcp` | pure | T102, `lib/fmt/jdom`, `lib/fmt/jw` |
| T104 | `lib/rt/dlog` | pure over a port | `lib/rt/ev`, `lib/base/ports` (kfs); tests with `lib/sim/simfs` |
| T105 | `lib/io/posix_listen` (change) | adapter | - |
| T106 | `systems/club/calendar/cal` | pure | `lib/rt/ev`, `lib/rt/rxwire` |
| T107 | `systems/club/calendar/caltool` | pure | T103, T106, `lib/fmt/jw` |
| T110 | `lib/io/posix_listen` (`plis_wait`) | adapter | T105 |
| T108 | `systems/club/root` (binary `clubd`) | composition root | all of the above, `lib/rt/rx`, `lib/io/*` |

T100 lands first. T101 to T107 then run in parallel. T108 starts when they are merged.

## T100: contracts

Create every public header below exactly as written (add the contract comments), a `BUCK` per module, and stub
sources whose functions compile and return the failure value (`false`, an error code, an empty string). No tests.
Do not touch `lib/io/posix_listen` (T105 owns it). The whole tree must build in both modes.

## T101: `lib/fmt/httpsrv/httpsrv.h`: HTTP/1.1 server-side codec

Parses one request from an accumulating byte buffer and writes one response. Generic: it knows nothing about MCP.

```c
#define HTTPSRV_MAX_HEAD 8192u    /* request line plus headers, bytes */
#define HTTPSRV_MAX_HEADERS 48u

typedef enum {
    HTTPSRV_GET = 1, HTTPSRV_POST, HTTPSRV_DELETE, HTTPSRV_OPTIONS, HTTPSRV_HEAD, HTTPSRV_OTHER
} httpsrv_method_t;

typedef enum {
    HTTPSRV_NEED_MORE = 0, /* the buffer does not hold a whole request yet */
    HTTPSRV_DONE,          /* *req is filled; *consumed bytes belong to this request */
    HTTPSRV_BAD_REQUEST,   /* 400 */
    HTTPSRV_LENGTH_REQUIRED, /* 411 */
    HTTPSRV_BODY_TOO_LARGE,  /* 413 */
    HTTPSRV_HEAD_TOO_LARGE,  /* 431 */
    HTTPSRV_NOT_IMPLEMENTED, /* 501: a transfer coding other than chunked */
    HTTPSRV_VERSION          /* 505 */
} httpsrv_rc_t;

typedef struct { core_str_t name, value; } httpsrv_hdr_t;

typedef struct {
    httpsrv_method_t method;
    core_str_t target;  /* the request-target as sent */
    core_str_t path;    /* the target up to, not including, '?' */
    uint8_t minor;      /* 0 or 1 */
    bool keep_alive;    /* what the request asks for */
    httpsrv_hdr_t hdr[HTTPSRV_MAX_HEADERS];
    uint8_t n_hdr;
    core_str_t body;    /* the decoded body; a view into buf */
} httpsrv_req_t;

/* buf[0..len) holds every byte received so far on the connection. Chunked bodies are decoded in place, so buf is
 * mutable and a call that returns HTTPSRV_DONE may have rewritten bytes inside [0, *consumed). */
httpsrv_rc_t httpsrv_parse(char *buf, size_t len, size_t max_body, httpsrv_req_t *req, size_t *consumed);

/* First header named `name` (ASCII case-insensitive), or {NULL, 0}. */
core_str_t httpsrv_header(const httpsrv_req_t *req, core_str_t name);

/* The HTTP status for an error code; 0 for NEED_MORE and DONE. */
uint16_t httpsrv_status_of(httpsrv_rc_t rc);

/* Writes status line, the given headers, Content-Length, Connection, a blank line and the body. False (and an
 * overflowed or untouched `out`) if it does not fit or an argument is invalid. */
bool httpsrv_write_response(core_buf_t *out, uint16_t status, const httpsrv_hdr_t *hdrs, size_t n_hdrs,
                            core_str_t body, bool keep_alive);
```

Required behaviour: RFC 9112 grammar, strictly. No obsolete line folding. `Host` required for 1.1.
`Content-Length` digits only; repeated with different values is 400. `Transfer-Encoding: chunked` only; a request
with both `Content-Length` and `Transfer-Encoding` is 400 (request smuggling). Chunk extensions ignored, trailers
skipped. More than `HTTPSRV_MAX_HEADERS` headers is 431. A body is allowed on any method. Header names and values
are views into `buf`, values trimmed of optional whitespace.

## T102: `lib/fmt/jsonrpc/jsonrpc.h`: JSON-RPC 2.0 codec

```c
typedef enum { JSONRPC_ID_NONE = 0, JSONRPC_ID_INT, JSONRPC_ID_STR } jsonrpc_id_kind_t;

typedef struct {
    jsonrpc_id_kind_t kind; /* NONE: a notification */
    int64_t i;
    core_str_t s;           /* decoded string id; lives in the scratch arena */
} jsonrpc_id_t;

typedef struct {
    jsonrpc_id_t id;
    core_str_t method;            /* decoded; lives in the scratch arena */
    const json_value_t *params;   /* NULL when absent; an object or an array otherwise */
} jsonrpc_req_t;

typedef enum {
    JSONRPC_OK = 0,
    JSONRPC_PARSE_ERROR = -32700,     /* not JSON, or the arena is too small */
    JSONRPC_INVALID_REQUEST = -32600  /* JSON, but not a single request or notification */
} jsonrpc_rc_t;

jsonrpc_rc_t jsonrpc_parse(core_arena_t *scratch, core_str_t body, jsonrpc_req_t *out);

/* {"jsonrpc":"2.0","id":<id>,"result": ... } : begin leaves the writer positioned for the result value. */
void jsonrpc_result_begin(json_writer_t *w, const jsonrpc_id_t *id);
void jsonrpc_result_end(json_writer_t *w);

/* A complete error response. id == NULL or kind NONE writes "id":null. `data_supported` (may be NULL, n 0) adds
 * "data":{"supported":[...]} for version errors. */
void jsonrpc_error(json_writer_t *w, const jsonrpc_id_t *id, int32_t code, core_str_t message,
                   const core_str_t *data_supported, size_t n_supported);
```

Required behaviour: `jsonrpc` must be the string `"2.0"`. `method` must be a string. `id` is an integer or a
string; `null`, a fraction, an object or an array is INVALID_REQUEST. A JSON array body (batch) is INVALID_REQUEST.
`params`, if present, must be an object or an array. Unknown members are ignored.

## T103: `lib/fmt/mcp/mcp.h`: MCP server protocol

One call turns one HTTP request body plus three header values into one HTTP status and one response body.
Implements both protocol eras exactly as [docs/mcp-clients.md](../docs/mcp-clients.md) specifies ("Requirements"):
`2026-07-28` (`server/discover`, `tools/list`, `tools/call`, header and `_meta` checks) and `2025-11-25` and
earlier (`initialize`, `notifications/initialized`, `ping`, `tools/list`, `tools/call`).

```c
/* A tool. `call` writes the text of the result to `text` and sets *is_error for a tool-level failure.
 * It returns false only when `text` overflowed (the server then answers with an internal error). */
typedef bool (*mcp_tool_fn)(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);

typedef struct {
    core_str_t name, title, description;
    core_str_t input_schema; /* a JSON object, as text; written into tools/list as is */
    mcp_tool_fn call;
} mcp_tool_t;

typedef struct {
    core_str_t name, version, instructions; /* serverInfo and instructions */
    const mcp_tool_t *tools;
    size_t n_tools;
    void *tool_ctx;                         /* passed to every tool call */
} mcp_server_t;

typedef struct {
    core_str_t protocol_version; /* MCP-Protocol-Version header, or {NULL,0} */
    core_str_t method;           /* Mcp-Method header, or {NULL,0} */
    core_str_t name;             /* Mcp-Name header, or {NULL,0} */
    core_str_t body;
} mcp_in_t;

typedef struct {
    uint16_t status; /* 200, 202, 400, 404, 500 */
    bool has_body;   /* false for 202 */
} mcp_out_t;

/* `scratch` holds the parsed request for the duration of the call; `text_scratch` holds a tool's text before it is
 * escaped into the response. False only for invalid arguments; protocol errors are responses. */
bool mcp_handle(const mcp_server_t *srv, const mcp_in_t *in, core_arena_t *scratch, core_buf_t *text_scratch,
                core_buf_t *body, mcp_out_t *out);
```

Required behaviour: every tool is listed with `annotations.readOnlyHint: true`. A tool result is
`{"content":[{"type":"text","text":<text>}],"isError":<bool>}`. Every response body must be valid JSON: tests parse
each one back with `jdom`. HTTP concerns (method, path, `Origin`, 405, 404 for well-known paths) are NOT here; they
belong to the composition root.

## T104: `lib/rt/dlog/dlog.h`: the durable event log

An append-only file of framed `ev_t` records behind the `kfs` port of `lib/base/ports/ports.h`.

```c
#define DLOG_MAGIC 0x31474F4C44u /* "DLOG1", little-endian, in the file header */
#define DLOG_HDR_BYTES 32u
#define DLOG_REC_BYTES 104u      /* a 96-byte ev_t followed by an 8-byte trailer */

typedef enum { DLOG_OK = 0, DLOG_ARG, DLOG_IO, DLOG_CORRUPT, DLOG_SEQ } dlog_rc_t;

typedef struct {
    ports_kfs_t fs_;
    core_str_t name_;
    uint64_t next_seq_; /* the seq the next appended event must carry */
    uint64_t bytes_;    /* the valid length of the file */
    bool open_;
} dlog_t;

/* Called once per replayed event, in order. Returning false stops the replay with DLOG_ARG. */
typedef bool (*dlog_visit_fn)(void *ctx, const ev_t *e);

/* Opens or creates the log `name`, then replays every valid record through `fn` (may be NULL). `io` is scratch of
 * at least DLOG_REC_BYTES. A torn tail (a partial last record, or a last record whose trailer does not match) is
 * cut off with the port's truncate and its size reported in *torn_bytes; damage before the last record is
 * DLOG_CORRUPT and nothing is truncated. first_seq is the seq of the first event of a new log. */
dlog_rc_t dlog_open(dlog_t *l, ports_kfs_t fs, core_str_t name, uint64_t first_seq, void *io, size_t io_cap,
                    dlog_visit_fn fn, void *ctx, uint64_t *n_events, uint64_t *torn_bytes);

/* Appends one event durably (the port's append_sync). e->h.seq must equal dlog_next_seq (else DLOG_SEQ). */
dlog_rc_t dlog_append(dlog_t *l, const ev_t *e);

uint64_t dlog_next_seq(const dlog_t *l);
uint64_t dlog_bytes(const dlog_t *l);
```

Required behaviour: the trailer holds a checksum of the 96 record bytes (state the algorithm in the header; no
table larger than 1 KiB) and the low 32 bits of the seq. Sequence numbers are contiguous. Tests use `simfs`,
including its torn-append fault: for every cut point of the last record, reopening yields exactly the events
before it, and a second reopen reports no torn bytes. Round trip: replaying after N appends yields the same N
events byte for byte.

## T105: `lib/io/posix_listen`: a fixed bind port

`plis_listen(plis_t *p, uint16_t *port)` becomes in-out: on entry `*port` is the port to bind (0 = let the kernel
pick, the behaviour today); on return it is the bound port. Still loopback only. Existing tests must keep passing
with `*port == 0` on entry; add tests for a fixed port and for a port already in use (a defined error, no crash).

## T110: `lib/io/posix_listen`: waiting for work

The server loop must sleep until a connection can be accepted or bytes can be read, instead of spinning.

```c
/* Blocks until the listener has a connection to accept or an accepted connection is readable, or until
 * timeout_ms passed (0 returns at once). PLIS_OK: something is ready. PLIS_AGAIN: the timeout passed or the wait
 * was interrupted. PLIS_NET: the wait failed. PLIS_ARG: p is NULL or not listening. */
plis_rc_t plis_wait(plis_t *p, uint32_t timeout_ms);
```

One new seam function carries it (a `poll` over the listener fd and the accepted fds). The scripted seam of the
tests gains the same function. Existing behaviour and tests are unchanged.

## T106: `systems/club/calendar/cal/cal.h`: calendar events, fold, import reactor

All payloads are little-endian, fixed layout, no implicit padding, `_Static_assert`ed. Strings are UTF-8,
NUL-padded; a full field has no terminator.

```c
#define CAL_EVENTS_CAP 512u
#define CAL_BRANDS_CAP 8u
#define CAL_TEXT 56u

/* Type ids. 0x0100..0x010F: commands in (class EV_EPHEMERAL). 0x0110..0x011F: facts (class EV_DURABLE). */
enum {
    CAL_PUT_EVENT = 0x0100, CAL_PUT_NAME, CAL_PUT_SLUG, CAL_PUT_BRAND, CAL_DROP_EVENT,
    CAL_EVENT_SET = 0x0110, CAL_EVENT_NAMED, CAL_EVENT_SLUGGED, CAL_BRAND_SET, CAL_EVENT_REMOVED, CAL_REJECTED
};

typedef struct {            /* CAL_PUT_EVENT and CAL_EVENT_SET: 40 bytes */
    uint8_t id[16];
    int64_t start_utc, end_utc; /* Unix seconds */
    uint8_t brand;          /* 1..CAL_BRANDS_CAP */
    uint8_t extra_brands;   /* bit n-1 set: brand n co-organizes */
    uint8_t status;         /* 0 draft, 1 published, 2 completed, 3 cancelled, 4 hidden */
    uint8_t kind;           /* 0 none, 1 party, 2 social, 3 education */
    uint8_t flags;          /* bit 0 sold out */
    uint8_t reserved[3];    /* zero */
} cal_event_core_t;

typedef struct { uint8_t id[16]; char text[CAL_TEXT]; } cal_event_text_t; /* NAME/NAMED, SLUG/SLUGGED: 72 bytes */

typedef struct {            /* CAL_PUT_BRAND and CAL_BRAND_SET: 72 bytes */
    uint8_t brand;          /* 1..CAL_BRANDS_CAP */
    uint8_t reserved[3];
    char name[28];
    char url_base[40];      /* for example "https://events.example/e/"; the slug is appended */
} cal_brand_t;

typedef struct { uint8_t id[16]; } cal_event_id_t;                       /* DROP_EVENT, EVENT_REMOVED: 16 bytes */
typedef struct { uint8_t id[16]; uint8_t reason; uint8_t reserved[7]; } cal_rejected_t; /* 24 bytes */
enum { CAL_REJECT_FULL = 1, CAL_REJECT_BAD_BRAND = 2, CAL_REJECT_BAD_TIME = 3, CAL_REJECT_BAD_TEXT = 4 };

typedef struct {
    cal_event_core_t core;
    char name[CAL_TEXT];
    char slug[CAL_TEXT];
    bool used;
} cal_entry_t;

typedef struct {            /* the slice; zero-initialised is the empty calendar */
    cal_entry_t ev[CAL_EVENTS_CAP];
    cal_brand_t brand[CAL_BRANDS_CAP]; /* index brand-1; brand == 0 means unset */
    uint32_t n_events;
    uint32_t n_rejected;
} cal_slice_t;

extern const ev_type_t cal_types[];
extern const size_t cal_n_types;

void cal_fold(void *slice, const ev_t *e);   /* rx_fold_fn: applies the six fact types */
void cal_import_react(const void *const *slices, const ev_t *e, rx_emit_t *out); /* rx_react_fn, rank 1 */

/* Published entries with end_utc >= now_utc and, when brand != 0, that brand as organizer or co-organizer; ordered
 * by start_utc then id; at most `cap`. Returns the count written to out[]. */
size_t cal_upcoming(const cal_slice_t *s, int64_t now_utc, uint8_t brand, const cal_entry_t **out, size_t cap);
```

Required behaviour: the reactor reads the slice and emits a fact only when the command changes something (so
importing the same data twice appends nothing). A command for an unknown id when the calendar is full emits
`CAL_REJECTED` with `CAL_REJECT_FULL`; the fold counts rejections. Invalid data (brand out of range, end before
start, text that is not valid UTF-8 or has bytes after the first NUL) is rejected with its reason. The fold is
idempotent and never fails. Provide a wiring fragment test: a wiring made of `cal_types`, `cal_fold` and
`cal_import_react` passes `rxwire_validate`.

## T107: `systems/club/calendar/caltool/caltool.h`: the MCP tools of the calendar

```c
typedef struct {
    const cal_slice_t *cal;
    int64_t now_utc; /* set by the caller before each request */
} caltool_ctx_t;

extern const mcp_tool_t caltool_tools[];
extern const size_t caltool_n_tools;
```

One tool, `list_upcoming_events`. Arguments (all optional): `limit` (integer 1 to 50, default 20) and `brand`
(string; matched against brand names, ASCII case-insensitive). Result text: a JSON object
`{"now_utc":"...","count":N,"events":[{"name","start_utc","end_utc","brand","kind","sold_out","url"}]}` with times
as ISO 8601 UTC (`2026-12-05T20:00:00Z`) and `url` = the brand's `url_base` followed by the slug (omitted when
either is empty). An unknown brand or a bad `limit` is a tool error (`*is_error = true`) with a one-line message.
The description must say that times are UTC.

## T108: `systems/club/root`: the composition root and the binary `clubd`

Starts after T101 to T107 are merged. One `static` memory block, the wiring table validated at start
(`rxwire_validate`), `dlog` replay into `rx`, then a single-threaded loop: accept, read, `httpsrv_parse`, route,
respond, close.

- `clubd serve --dir D --port P --origin O...` (HTTPS is a reverse proxy in front; `clubd` binds loopback only): `POST /mcp` goes to `mcp_handle`; `GET` and `DELETE` on `/mcp` are
  405 with `Allow: POST`; every other path is 404 (this covers the well-known OAuth paths); a present `Origin` not
  in the allow list is 403; body cap 64 KiB.
- `clubd import --dir D FILE`: FILE names a file inside D. It is a sequence of 96-byte `ev_t` records holding `CAL_PUT_*` and
  `CAL_DROP_EVENT` commands. Each is pushed through `rx`; every durable event the runtime produces is appended to
  the log. Prints counts (commands, facts appended, rejected). Never runs while `serve` holds the log.
- The wall clock is read by the root once per request and passed to the tools through `caltool_ctx_t`.

Acceptance adds: `tools/mcp-conformance.sh http://127.0.0.1:<port>/mcp` passes against a running `clubd`.

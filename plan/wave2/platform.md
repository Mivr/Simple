# Wave 2 platform: hub, claims, the MCP toolsets, the new composition root, runtime limits, synctool

*2026-11-29 · contract for parallel tasks · designer T200-platform*

**Purpose.** Turn `clubd` from one read-only module behind one tool table into a host for many state modules, many
tool modules and the adapters to outside systems. `hub` composes the modules into one runtime; `claims` reads who
is calling; `mcp` serves several toolsets; `app` resolves the caller, writes, ticks and runs outside calls;
`synctool` shows and starts syncs.

**Out of scope.** The HTTPS client (`lib/io/httpsx`, another task: only the port `root` needs is fixed here), JWT
signature checks (a later task; its needs are listed in section 2), the adapters' wire and sync modules
(`plan/wave2/adapters.md`), every subsystem's events and tools.

[plan/wave2.md](../wave2.md) sections 2, 3, 4, 7, 8 and 9 apply. Section 10 of this file lists what departs from it.

| Task | Paths | Section |
|---|---|---|
| T20B-rt | `lib/rt/rxwire/**`, `lib/rt/rxindex/**`, `lib/rt/rx/**` | 6 |
| T201-mcp | `lib/fmt/mcp/**`, `systems/club/root/app/app.h`, `systems/club/root/app/src/open.c`, `systems/club/calendar/caltool/src/caltool.c` | 3 |
| T201-claims | `lib/fmt/claims/**` | 2 |
| T204-hub | `systems/club/base/hub/**` | 1 |
| T20S-synctool | `systems/club/root/synctool/**` | 7 |
| T204-app | `systems/club/root/app/**`, `systems/club/root/clubd/**` | 4 |
| T205-app | `systems/club/root/app/**`, `systems/club/root/clubd/**` | 5 |

Order and dependencies: section 9. Memory: section 8.

---

## 1. `systems/club/base/hub` (T204-hub)

Pure, no I/O, no allocation. It builds one validated `rx` runtime from a list of `club_module_t`, owns the slice
memory (carved from caller storage), runs one input to completion and hands its effects to the caller, replays one
fact with every output discarded, and gives `club_slices_t` and `club_sink_t` over itself. Tool-module and
state-module tests use it directly with their own modules and an in-memory fact list (`hub_memlog_t`); they never
need `root`.

The header `hub.h` in the tree is the contract. Names, types, constants and signatures are fixed.

### 1.1 Limits

| Constant | Value | Meaning, and why |
|---|---|---|
| `HUB_MAX_MODULES` | 24 | state modules in one hub; wave 2 has 8 domain modules and up to 3 sync modules |
| `HUB_MAX_TYPES` | 256 | rows of the composed type table, `club_root_types` included; also never above `RXW_MAX_TYPES` (256 after T20B-rt, 128 before) |
| `HUB_MAX_FOLDS` | 40 | module folds (= module slices); the hub adds one fold of its own |
| `HUB_MAX_SLICES` | 41 | dense runtime slices: the module slices plus the hub's outbox slice |
| `HUB_MAX_REACTORS` | 40 | module reactors |
| `HUB_MAX_READS` | 320 | `reads` entries summed over all reactors (each reactor at most `RX_MAX_READS` 16) |
| `HUB_MAX_OUTPUTS` | 16 | distinct output types (below) |
| `HUB_SLICE_MAX_BYTES` | 524288 | one slice; 256 KiB is the design target, the cap leaves room for one justified exception |
| `HUB_SLICE_ALIGN` | 64 | every slice starts at a multiple of 64 in the caller's memory |
| `HUB_INDEX_BYTES` | 8192 | dispatch index storage (`rxwire_index_bytes` = 16 + 10 types + 2 `in` entries, rounded to 8: room for 257 rows and 2803 `in` entries) |
| `HUB_QUEUE_CAP` | 1 | one input per `hub_run` / `hub_replay` |
| `HUB_LOG_CAP` | 1 | the runtime's in-memory log ring; the durable log belongs to the caller |
| `HUB_NO_MODULE` | 0xFFFF | `hub_report_t.module` when no module is at fault |

Per instant the runtime holds at most `RX_EFFECTS_CAP` (16) effects; `hub_open` refuses a set of modules that could
exceed it (fan-out check below), so `RX_F_CASCADE_FULL` and `RX_F_EFFECTS_FULL` cannot happen in a hub.

### 1.2 Composition

`hub_open(h, modules, n, mem, cap, report)` with `modules` an array of `n` pointers to `club_module_t` (the registry
writes `static const club_module_t *const k_modules[] = {&cal_module, &people_module, ...}`):

1. The composed type table is `club_root_types` (always first) followed by every module's `types`, in module order.
2. Folds: every module fold, in module order then fold order. Their sparse slice ids (`CLUB_SLICE_*` values,
   0..63) are numbered densely in that same order: the first fold gets runtime slice 0, the next 1, and so on.
   `reads` lists are copied into the hub's own storage translated to dense numbers; `in` and `emits` lists are not
   copied (they stay in the module's const tables, which outlive the hub).
3. **Outbox fold.** An *output* is a type that some reactor emits, whose class is `EV_EPHEMERAL`, and that no
   module fold or reactor lists in `in` (for example `CLUB_NET_WANTED`). `rxwire_validate` refuses an emitted type
   with no consumer (`RXW_NO_CONSUMER`), so the hub adds one fold of its own, last, on a slice of its own (8 bytes
   inside `hub_t`, dense number = number of module folds), whose `in` is the list of outputs and whose function
   changes nothing. Outputs stay effects (the runtime makes an event an effect when no *reactor* consumes it).
   A durable type that is emitted and never consumed is still `RXW_NO_CONSUMER`: every fact must have a fold.
4. The slice memory: each module slice is carved from `mem` in dense order, at offsets rounded up to
   `HUB_SLICE_ALIGN`, and zeroed. A zeroed slice is the empty state of every module (rule for module designers).
   `hub_memory_bytes(modules, n)` is the sum over module folds of `bytes` rounded up to 64 (0 when the input fails
   check 1, 3 or 5 of the table below).
5. `rx_init` with: the composed wiring, `n_slices` = folds + 1, queue of 1, log of 1, the index storage inside
   `hub_t`, versions by call (`RX_VERSIONS_BY_CALL` of T20B-rt, so no scratch and no slice copies).

Checks, in this order; the first failure is returned, written to `report->rc`, with `report->module` the index (in
`modules`) of the module at fault or `HUB_NO_MODULE`, and `report->wiring` the `rxwire_report_t` for
`HUB_E_WIRING` (all fields `RXW_NONE` otherwise). The hub is not ready after any failure.

| # | Code | When |
|---|---|---|
| 1 | `HUB_E_ARG` | `h` NULL; `modules` NULL with `n > 0`; `n > HUB_MAX_MODULES`; a module pointer NULL; a module with a table NULL and its count > 0; a fold or reactor with `fn` or `name` NULL, or a list NULL with its count > 0; `mem` NULL or not 64-byte aligned while the modules have at least one fold |
| 2 | `HUB_E_ROOT` | a module declares a type id in `CLUB_BASE_ROOT .. CLUB_BASE_ROOT + 0xFF`; a module fold or reactor lists `CLUB_CALLED` in `in`; a reactor lists `CLUB_TICK`, `CLUB_SYNC_NOW`, `CLUB_NET_DONE` or `CLUB_CALLED` in `emits` (of the root types only `CLUB_NET_WANTED` may be emitted); a fold `slice` or a `reads` entry in `CLUB_SLICE_ROOT .. CLUB_SLICE_IDS - 1` |
| 3 | `HUB_E_SLICE_ID` | a fold `slice` or a `reads` entry `>= CLUB_SLICE_IDS` |
| 4 | `HUB_E_TOO_MANY` | composed types above `HUB_MAX_TYPES` or `RXW_MAX_TYPES`; folds above `HUB_MAX_FOLDS`; reactors above `HUB_MAX_REACTORS`; one reactor with `n_reads > RX_MAX_READS`; reads above `HUB_MAX_READS`; outputs above `HUB_MAX_OUTPUTS`; `rxwire_index_bytes` above `HUB_INDEX_BYTES` |
| 5 | `HUB_E_SLICE_BYTES` | a fold with `bytes` 0 or above `HUB_SLICE_MAX_BYTES` |
| 6 | `HUB_E_TYPE_TWICE` | a type id declared twice (within a module or across); `module` = the later declarer |
| 7 | `HUB_E_SLICE_TWICE` | two folds with the same sparse slice id; `module` = the owner of the later fold |
| 8 | `HUB_E_NO_SLICE` | a `reads` entry names a sparse id that no fold writes |
| 9 | `HUB_E_FACT_FROM_FACT` | a reactor lists a durable type in `in` and a durable type in `emits` (wave2.md section 3 rule 2) |
| 10 | `HUB_E_WIRING` | `rxwire_validate` of the composed wiring is not `RXW_OK`; `module` = owner of the fold or reactor the report names, if any |
| 11 | `HUB_E_FANOUT` | for some type t, W(t) > `RX_EFFECTS_CAP`, where W(t) = sum over reactors r listing t in `in` of `r.max_emit` x (1 + max over u in `r.emits` of W(u)), and W(t) = 0 when no reactor consumes t; `report->wiring.type` = the first such id in table order |
| 12 | `HUB_E_MEMORY` | `cap < hub_memory_bytes(modules, n)` |
| 13 | `HUB_E_RUNTIME` | `rx_init` refused (a defect) |

W(t) bounds the internal events of one instant that starts with t, so 16 bounds both the effects and the pending
cascade. Examples: a command whose reactor has `max_emit` 8 gives 8; `CLUB_TICK` consumed by three sync reactors
with `max_emit` 2 each gives 6; three with `max_emit` 6 give 18 and are refused. `report` may be NULL. Calling
`hub_open` on a ready hub starts over (slices zeroed).

### 1.3 Rules the hub states for module designers

- A zeroed slice is the empty state.
- Folds and reactors read only `h.type` and the payload of an event. `h.seq`, `h.corr` and `h.mono_ms` differ
  between the live run and the replay (the runtime numbers events itself; `root` stamps the durable numbers).
- Payloads of facts carry everything a fold needs; nothing about a fact depends on the order of effects inside its
  instant beyond emission order.

### 1.4 Running one input

`hub_run(h, input, out, ran)`:

| Result | When | What happened |
|---|---|---|
| `HUB_E_NOT_READY` | `hub_open` did not succeed | nothing |
| `HUB_E_ARG` | `input` or `out` NULL, `out->facts` or `out->signal` NULL | nothing |
| `HUB_E_TYPE` | the input's type is not a row | nothing |
| `HUB_E_KIND` | the input's type is `EV_DURABLE` (facts never enter live; they are emitted) | nothing |
| `HUB_E_SINK` | `out->facts` returned false | the slices include the facts; no signal was delivered |
| `HUB_E_FAULT` | the instant reported runtime fault flags (a reactor emitted more than `max_emit`, or a type outside its `emits`) | facts and signals were delivered as below; `ran->flags` holds the flags |
| `HUB_OK` | done | as below |

Delivery after the instant: when it produced at least one fact (a durable effect), `out->facts(ctx, facts, n)` is
called exactly once with all of them in emission order (`n` 1..16); then `out->signal(ctx, s)` once for each
non-durable effect, in emission order. The events handed over are copies valid during the call; their `h.seq` and
`h.corr` are the runtime's and must be overwritten by the caller before it stores them. `ran` (may be NULL) gets the
counts and the flags. Every fact handed to `out->facts` has already been folded: a caller that cannot store it must
stop using the hub (the root stops the process).

`hub_replay(h, fact)` pushes one stored fact as an input and runs its instant with every output discarded (no
callback exists; signals that reactors emit while reacting to facts are dropped; runtime fault flags are ignored,
because nothing a reactor emits during replay is used). `HUB_E_NOT_READY`, `HUB_E_ARG` (NULL), `HUB_E_TYPE`,
`HUB_E_KIND` (the type is not `EV_DURABLE`), else `HUB_OK`. `CLUB_CALLED` is a valid fact here: a root type with no
consumer.

### 1.5 Access

- `hub_type(h, id)`: the composed row, or NULL (not ready, unknown id).
- `hub_slice(h, slice)` / `hub_slice_bytes(h, slice)`: by sparse id; NULL / 0 for an id no fold writes, an id
  `>= CLUB_SLICE_IDS`, or a hub that is not ready.
- `hub_slices(h)`: a `club_slices_t` whose `slice` is `hub_slice` (const memory; tools never write slices).
- `hub_sink(s)`: a `club_sink_t` over `s->hub` and `s->out`. `submit(ctx, command, facts, cap, n_facts)`:

| Result | When |
|---|---|
| `CLUB_SUBMIT_FAILED` | `n_facts` NULL, or `facts` NULL with `cap > 0` (nothing run); `hub_run` gave `HUB_E_NOT_READY`, `HUB_E_ARG`, `HUB_E_SINK` or `HUB_E_FAULT` |
| `CLUB_SUBMIT_BAD_COMMAND` | `command` NULL, or `hub_run` gave `HUB_E_TYPE` or `HUB_E_KIND` (nothing run) |
| `CLUB_SUBMIT_TOO_MANY_FACTS` | the command produced more facts than `cap`; all are in the log; the first `cap` are copied |
| `CLUB_SUBMIT_OK` | the facts are in the log; all copied |

`*n_facts` is set to 0 first, then to the number produced whenever the command ran. The copies carry the payloads
exactly; their `seq` and `corr` are unspecified. A tool learns its outcome from the copied payloads (a new id, a
`*_REJECTED` reason). Any ephemeral type may be submitted, root commands included (`synctool` submits
`CLUB_SYNC_NOW`).

### 1.6 In-memory fact list for tests

`hub_memlog_t` (caller arrays): `hub_memlog_out(m)` gives a `hub_out_t` whose `facts` copies the batch to
`m->facts[n_facts..]`, setting each copy's `h.seq` to its 1-based position, and returns false (storing none of the
batch) when it does not fit `facts_cap`; whose `signal` stores to `m->signals` or counts `signals_lost` when full.
`hub_memlog_replay(h, m)` replays `m->facts[0 .. n_facts)` in order with `hub_replay` and returns the first failure.
A tool test:

```c
static hub_t g_hub;
static _Alignas(64) unsigned char g_mem[300000];
static ev_t g_facts[64];
static hub_memlog_t g_log = {g_facts, 64, 0, NULL, 0, 0, 0};
static hub_sink_t g_sink;
static club_call_t g_call = {7, 1764964800};
static const club_module_t *const k_modules[] = {&people_module};

hub_open(&g_hub, k_modules, 1, g_mem, sizeof g_mem, NULL);
g_sink = (hub_sink_t){&g_hub, hub_memlog_out(&g_log)};
club_env_t env = {hub_slices(&g_hub), hub_sink(&g_sink), &g_call};
peopletool_toolset.bind(ctx_memory, &env);
```

### 1.7 Tests (T204-hub)

Through `hub.h` only, with small invented modules in `tests/hubfx.c`:

- open: no modules (only root types, every root id has `hub_type`); each limit at its value and one above
  (modules, types, folds, reactors, reads per reactor, reads in total, outputs, slice bytes, index bytes) with the
  code and `report->module`; `mem` unaligned; `cap` exactly `hub_memory_bytes` and one byte less; `report` NULL.
- dense numbering: two modules with sparse ids 4 and 24 get their own memory, 64-aligned and zeroed although `mem`
  was filled with 0xA5; `hub_slice` of an id without fold, of 60 and of 64 is NULL; reads are translated (a
  reactor that reads slice 24 sees that slice's memory).
- every check of the table in 1.2, one test each, including a rank cycle reported as `HUB_E_WIRING` with the
  `rxwire_report_t`; fan-out exactly 16 accepted, 18 refused.
- outbox: a reactor emitting an ephemeral type nobody consumes opens, and the type arrives through `out->signal`.
- run: facts in one batch in emission order; a command that changes nothing calls neither callback; facts before
  signals; a durable input is `HUB_E_KIND`; unknown type `HUB_E_TYPE`; `out->facts` false gives `HUB_E_SINK` and no
  signal; a reactor over its `max_emit` gives `HUB_E_FAULT` with the kept facts delivered; not ready.
- replay: the facts of a run, replayed into a fresh hub, give byte-identical slices (`hub_memlog_replay`); a
  reactor that turns a fact into a signal emits nothing visible during replay; ephemeral and unknown types refused.
- sink: each row of the table in 1.5, `n_facts` on each path.
- memlog: seq numbering, full facts list, lost signals.

---

## 2. `lib/fmt/claims` (T201-claims)

Pure, generic. Reads one string member of the header or the payload of a compact JWT (`header.payload.signature`,
each segment base64url without padding, header and payload each one JSON object) into caller storage. It does
**not** check the signature, the algorithm, `exp`, `aud` or `iss`. Deps: `//lib/base/core:core` (exported),
`//lib/fmt/jpull:jpull` (private; the JSON reading).

### 2.1 Limits

| Constant | Value | Meaning |
|---|---|---|
| `CLAIMS_TOKEN_MAX` | 8192 | longest token (the HTTP head limit of `httpsrv`); one byte more is `CLAIMS_E_TOO_LONG` |
| `CLAIMS_SEGMENT_MAX` | 6144 | longest decoded segment (3/4 of the token limit) |
| `CLAIMS_SCRATCH_BYTES` | 12288 | scratch `claims_string` needs: the decoded segment, then the string scratch of `jpull` |

### 2.2 Functions

`claims_split(token, parts)`:

| Result | When |
|---|---|
| `CLAIMS_E_ARG` | `parts` NULL; `token.ptr` NULL with `len > 0` |
| `CLAIMS_E_TOO_LONG` | `token.len > CLAIMS_TOKEN_MAX` |
| `CLAIMS_E_SHAPE` | not exactly two `.`; the header or payload segment empty; a byte outside `A-Z a-z 0-9 - _` in any segment (so `=` padding is a shape error) |
| `CLAIMS_OK` | `parts->header`, `payload`, `signature` (may be empty) view the segments; `signed_part` views `token[0 .. header.len + 1 + payload.len)`, the ASCII bytes a signature covers |

`claims_decode(text, out, cap, len)`: base64url (RFC 4648 section 5) without padding.

| Result | When |
|---|---|
| `CLAIMS_E_ARG` | `len` NULL; `out` NULL with `cap > 0`; `text.ptr` NULL with `len > 0` |
| `CLAIMS_E_BASE64` | a byte outside the alphabet (`=` included); `text.len % 4 == 1`; non-zero unused bits in the last group |
| `CLAIMS_E_TOO_SMALL` | the decoded length exceeds `cap` (`out` unspecified) |
| `CLAIMS_OK` | `*len` decoded bytes in `out`; empty text gives 0 |

`claims_string(token, segment, name, scratch, scratch_cap, out, cap, len)`: `*len` is set to 0 first whenever
`len` is not NULL. Checks in this order:

| Result | When |
|---|---|
| `CLAIMS_E_ARG` | `len`, `out` or `scratch` NULL; `cap == 0`; `scratch_cap < CLAIMS_SCRATCH_BYTES`; `segment` not `CLAIMS_HEADER` or `CLAIMS_PAYLOAD`; `name` empty or NULL |
| any `claims_split` result | the token's shape |
| `CLAIMS_E_BASE64` | the chosen segment does not decode |
| `CLAIMS_E_JSON` | the decoded bytes are not exactly one JSON value that is an object (jpull's grammar: valid UTF-8, depth at most 64, nothing but whitespace after it) |
| `CLAIMS_E_TWICE` | two or more top-level members have the key `name` (keys compared after unescaping; the whole object is read first) |
| `CLAIMS_E_MISSING` | no top-level member has the key (a member of a nested object does not count) |
| `CLAIMS_E_NOT_STRING` | the member's value is not a string |
| `CLAIMS_E_TOO_SMALL` | the unescaped value needs more than `cap - 1` bytes |
| `CLAIMS_OK` | `out[0 .. *len)` holds the unescaped UTF-8 value and `out[*len]` is 0 |

The value may hold any Unicode, `\u0000` included (the caller decides what it accepts). Example (invented): the
payload `{"email":"ana@example.org","iss":"https://team.example.org"}` with header `{"alg":"RS256","kid":"k1"}`
gives `ana@example.org` for `(CLAIMS_PAYLOAD, "email")` and `k1` for `(CLAIMS_HEADER, "kid")`.

### 2.3 What the signature task will need

The later verification task needs, and gets from this header: the signed bytes (`claims_parts_t.signed_part`), the
signature bytes (`claims_decode(parts.signature, ...)`: 64 bytes for ES256, 256 for RS256 with a 2048-bit key),
`kid` and `alg` (`claims_string(token, CLAIMS_HEADER, ...)`). It will add to this module, in its own task,
`claims_i64` (an integer member such as `exp`, `nbf`, `iat`) and `claims_has_string` (a member that is a string or
an array of strings containing a given value, for `aud`), with the same check order. Nothing else.

### 2.4 Tests and fuzz (T201-claims)

- `claims_split_test`: zero, one and three dots; empty header, empty payload, empty signature (accepted); a `=`;
  a space; the token at 8192 bytes and at 8193; `signed_part` bytes.
- `claims_decode_test`: the RFC 4648 vectors (`""`, `f`, `fo`, `foo`, `foob`, `fooba`, `foobar`) in the url alphabet
  without padding; `-` and `_` decode to 62 and 63; length 5 refused; `Zh` refused (unused bits); cap exact and
  one less.
- `claims_string_test` (tokens built in the test with its own base64url encoder): found in payload and header;
  escaped key and value (`"email"`, `@`); missing; nested only; twice; number, null, object values;
  payload an array; trailing bytes; invalid UTF-8; depth 64 and 65; `cap` exactly `len + 1` and `len`;
  `scratch_cap` one below the constant; a decoded segment of exactly 6144 bytes.
- `claims_fuzz` (`c_fuzz`): input byte 0 picks (segment, name) from (payload, `email`), (header, `kid`), (header,
  `alg`), (payload, `sub`); the rest, cut at 9000 bytes, is the token. Asserts: the result is one of the enum values;
  `CLAIMS_OK` implies `*len < cap`, `out[*len] == 0` and valid UTF-8; `claims_split` OK implies all four views lie
  inside the token and `signed_part` ends right before the second dot; canary bytes after `out` and after `scratch`
  never change.

---

## 3. The change to `lib/fmt/mcp` (T201-mcp)

### 3.1 New `mcp.h`

Everything not shown stays as it is (`mcp_in_t`, `mcp_out_t`, `mcp_handle`).

```c
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"

enum { MCP_TOOL_READ_ONLY = 1, MCP_TOOL_DESTRUCTIVE = 2, MCP_TOOL_IDEMPOTENT = 4 };

typedef bool (*mcp_tool_fn)(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);

typedef struct {
    core_str_t name, title, description;
    core_str_t input_schema;
    mcp_tool_fn call;
    uint8_t flags;
} mcp_tool_t;

typedef struct {
    const mcp_tool_t *tools;
    size_t n_tools;
    void *ctx;
} mcp_toolset_t;

typedef bool (*mcp_admit_fn)(void *ctx, size_t toolset, size_t tool, core_buf_t *text);

typedef struct {
    core_str_t name, version, instructions;
    const mcp_toolset_t *toolsets;
    size_t n_toolsets;
    mcp_admit_fn admit;
    void *admit_ctx;
} mcp_server_t;
```

### 3.2 Rules

- **Validity** (added to the "invalid arguments" of `mcp_handle`, which then returns false and the caller answers
  500): `toolsets` NULL with `n_toolsets > 0`; a toolset with `tools` NULL and `n_tools > 0`; a tool whose `flags`
  is not one of 0, 1, 2, 4, 6 (`MCP_TOOL_READ_ONLY` stands alone; read-only implies idempotent and not
  destructive); **two tools with the same name** (byte comparison) anywhere in the server, in one toolset or across
  two. Checked on every call (at most a few thousand short comparisons); `root` also checks once at open.
- **Order.** `tools/list` lists toolset 0's tools in table order, then toolset 1's, and so on. An empty toolset
  lists nothing.
- **Context.** A tool is called with its own toolset's `ctx`.
- **Admission.** For `tools/call`, after the name is found and `arguments` is absent or an object, and before the
  tool runs: when `admit` is not NULL, `admit(admit_ctx, toolset, tool, text)` is called with the indices of the
  tool and the fresh `text` buffer. True: `text` is truncated to 0 and the tool runs as today. False: the tool is not
  called and the answer is the ordinary tool result with `admit`'s text and `"isError":true` (200, and
  `"resultType":"complete"` in the modern era); an overflowed or non-UTF-8 text is 500 `-32603` like a tool's.
  `admit` NULL admits every call. `admit` is never called for any other method.

### 3.3 Annotations, exact JSON

The member follows `inputSchema` as today; the same text in every served version (tool annotations exist since
`2025-03-26`, and `2026-07-28` keeps them):

| `flags` | `annotations` |
|---|---|
| `MCP_TOOL_READ_ONLY` | `{"readOnlyHint":true}` |
| 0 | `{"readOnlyHint":false,"destructiveHint":false,"idempotentHint":false}` |
| `MCP_TOOL_DESTRUCTIVE` | `{"readOnlyHint":false,"destructiveHint":true,"idempotentHint":false}` |
| `MCP_TOOL_IDEMPOTENT` | `{"readOnlyHint":false,"destructiveHint":false,"idempotentHint":true}` |
| both | `{"readOnlyHint":false,"destructiveHint":true,"idempotentHint":true}` |

`destructiveHint` is always written for a write tool because the protocol's default for it is `true`.

### 3.4 Callers changed in the same task

- `systems/club/calendar/caltool/src/caltool.c`: `.flags = MCP_TOOL_READ_ONLY` on `list_upcoming_events` (one
  line; its `tools/list` output stays byte-identical).
- `systems/club/root/app/src/open.c`: `set_server` builds one `mcp_toolset_t {caltool_tools, caltool_n_tools,
  &a->tool_ctx_}` held in `app_t` and passes `admit` NULL. `app.h` gains the field `mcp_toolset_t toolset_`.
- the mcp tests' fixture and fuzz target move to toolsets.

### 3.5 Tests to add

`annotations_test`: each of the five flag values in legacy and modern `tools/list`, compared as text; flags 3, 5,
7 and 8 make `mcp_handle` return false. `toolsets_test`: two toolsets listed in order; each tool gets its own
toolset's ctx; an empty toolset in the middle; a duplicate name within a toolset and across toolsets is refused;
`toolsets` NULL with a count. `admit_test`: the indices passed for a tool in the second toolset; admit false gives
`isError:true` with its text in both eras and the tool is not called; admit true with text written leaves the
tool's text alone; admit overflow and non-UTF-8 give 500; admit not called for an unknown tool, bad arguments,
`tools/list`. The fuzz target serves two toolsets and an admit that refuses every third call.

---

## 4. The new `systems/club/root/app`, part 1 (T204-app)

Uses `hub`, the registry, the caller's identity and the toolsets. Nothing outside the process is called yet.

### 4.1 Registry

One file, `src/registry.c`, with `src/registry.h`:

```c
extern const club_module_t *const app_modules[];
extern const size_t app_n_modules;
extern const club_toolset_t *const app_toolsets[];
extern const size_t app_n_toolsets;
extern const club_adapter_t *const app_adapters[];
extern const size_t app_n_adapters;
```

Rows are pointers to the modules' exported constants, in a fixed order: domain modules (calendar first), then sync
modules; toolsets in the same subsystem order, `synctool_toolset` last. **The index of a toolset in
`app_toolsets` and of a tool in its table are written into `CLUB_CALLED`, so both lists are append-only:** a new
row goes at the end; a removed toolset leaves its row (a toolset with `n_tools` 0). Each row added is one line here
and one dep in `BUCK`. T204-app adds the rows of what is merged when it starts (at least `cal`/`caltool` and
`people`/`peopletool`); later rows are added as section 9 says.

### 4.2 Memory and open

`app_t` loses `cal_`, `undo_`, `scratch_`, `wiring_`, `slice_`, `rx_`, `fx_`, `queue_`, `log_`, `index_` and
`tool_ctx_`, and gains:

| Field | Size |
|---|---|
| `hub_t hub_` | `sizeof(hub_t)`, about 24 KiB |
| `_Alignas(64) unsigned char slices_[APP_SLICE_BYTES]` | `APP_SLICE_BYTES` = 10,551,296 (40 x 256 KiB + 64 KiB) |
| `_Alignas(64) unsigned char toolctx_[APP_TOOLCTX_BYTES]` | 16,384 |
| `mcp_toolset_t toolsets_[APP_TOOLSETS_MAX]` | `APP_TOOLSETS_MAX` = 16 |
| `club_call_t call_`, `club_env_t env_`, `hub_sink_t sink_` | small |
| `unsigned char claims_[CLAIMS_SCRATCH_BYTES]`, `char email_[APP_EMAIL_MAX + 1]` | 12,288 + 255 (`APP_EMAIL_MAX` = 254, RFC 5321) |

`APP_TOOLS_MAX` = 64 tools in total. `app_open` keeps its signature in T204; new `app_rc_t` values at the end:
`APP_E_HUB` (hub_open refused), `APP_E_BIND` (a toolset's `bind` returned false or its context does not fit),
`APP_E_TOOLS` (too many toolsets or tools, a duplicate tool name, or the self-test below). Steps:

1. `hub_open(&a->hub_, app_modules, app_n_modules, a->slices_, sizeof a->slices_, &report)`; failure `APP_E_HUB`
   (`clubd` prints the code and the module's `name`).
2. Replay: `dlog_open` with a visitor that calls `hub_replay`; anything but `HUB_OK` stops the replay with
   `APP_E_REPLAY`. Nothing else runs during replay (no tool, no tick, no outside call, no person added).
3. Bind: for each toolset in registry order, carve `ctx_bytes` rounded up to 64 from `toolctx_` (zeroed), call
   `bind(ctx, &a->env_)` once, where `env_ = {hub_slices(&a->hub_), app's sink, &a->call_}`, and fill
   `toolsets_[i] = {t->tools, t->n_tools, ctx}`. Then `synctool_use_adapters(synctool's ctx, app_adapters,
   app_n_adapters)` (the one toolset the root knows by name, found by pointer equality with `&synctool_toolset`;
   absent before T20S-synctool merges).
4. Server: name `simple-club`, version `0.2.0`, instructions "Runs one venue: its events, people, feedback,
   reservations, money, staff and point of sale, some of them mirrored from outside systems. Every tool says
   whether a change is immediate or waits for an outside system. Times are UTC unless a tool says otherwise.",
   `admit` = the caller check below.
5. Self-test: one `tools/list` (legacy, no headers) through `mcp_handle` with the app's buffers must answer 200;
   otherwise `APP_E_TOOLS` (a bad schema, a duplicate name, or a list larger than `APP_BODY_CAP`).

### 4.3 The caller

Per request `app_serve` (before `route_request`): read the header `Cf-Access-Jwt-Assertion` with
`httpsrv_header`; when present, `claims_string(value, CLAIMS_PAYLOAD, "email", a->claims_, ..., a->email_,
sizeof a->email_, &len)`; keep the email only on `CLAIMS_OK`. The signature is not checked yet (section 10).

`admit(ctx, toolset, tool, text)`, called by `mcp` for every `tools/call` only:

1. No email kept for this request: refuse with the text
   `Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in proxy.`
2. `person = people_by_email(people slice, email)` (slice `CLUB_SLICE_PEOPLE` through `hub_slice`; no people
   module registered means every call is refused with `Refused: this server has no people list.`).
3. `person == 0`: `people_make_add(&cmd, email, local part)` where the local part is the bytes before the last `@`
   (the whole email when there is none). False: refuse with `Refused: the sign-in email cannot be used here.`
   True: run `cmd` through the hub with the plain root output (facts appended with `corr` 0, no `CLUB_CALLED`: the
   person did not call anything yet), then look the email up again; still 0 (for example the people list is full):
   refuse with `Refused: the caller could not be added to the people list.`
4. Set `call_ = {person, wall seconds of this request}`, the current toolset and tool, "no `CLUB_CALLED` yet",
   and admit.

A refusal is HTTP 200 with a tool result (`isError` true) and nothing written. Why not 401 or a JSON-RPC error:
401 tells an MCP client to start OAuth discovery, which `clubd` does not serve, so the client would fail without
words; the request itself is valid JSON-RPC, so a protocol error would be wrong; a tool error reaches the model
and the person in plain words, and `initialize`, `server/discover` and `tools/list` keep working so a client can
connect and see the tools. `tools/mcp-conformance.sh` still passes (it only warns on `isError` for `{}`).

### 4.4 Writes and `CLUB_CALLED`

The tools' sink is the app's own `club_sink_t` wrapping `hub_sink` with an output whose `facts` callback does,
per batch:

1. If this tool call has not written yet: append `CLUB_CALLED {person, toolset, tool, now_utc}` with `seq =
   dlog_next_seq` and `corr = (uint32_t)seq` (unique per call without any stored counter; it repeats only after
   2^32 events), remember that `corr`, mark the call as written. `CLUB_CALLED` is not pushed into the hub (nothing
   may consume it; on replay it is a fact without consumers).
2. Append each fact with the next `seq` and `corr` = the call's `corr`.

Facts appended outside a tool call (the person added in 4.3, imports, adapter commands, ticks) carry `corr` 0. A
call whose commands produce no fact (a read-only tool, or a set that changes nothing) writes no `CLUB_CALLED`.
Signals go to the executor queue (T205; in T204 they are counted and dropped).

### 4.5 A failed append stops the process

The undo copy is gone. A `dlog_append` that is not `DLOG_OK` (or `dlog_next_seq` 0) means the slices hold a fact the
log may not: the app marks itself dead, the sink returns `CLUB_SUBMIT_FAILED` to the tool, every later operation
refuses, and:

- `app_serve` returns the new value **`APP_STOP`** with the reply `500` and no body (`Connection: close`), whatever
  the tool wrote; `clubd` sends it, closes the connection, prints
  `clubd: appending to the event log failed; stopping so that a restart replays the log` and exits **3**
  (`EXIT_LOG`; 0, 1 and 2 keep their meaning). The service manager restarts it; the replay decides whether the
  record reached the disk (`dlog` crash model). The client cannot know whether the write happened; a 500 says so.
- an import (`app_import`, `app_import_file`) returns `APP_E_LOG`; `clubd` exits 3 after printing its line.

A hub fault (`HUB_E_FAULT`, a reactor bug) is not a log failure: its facts are appended, the sink returns
`CLUB_SUBMIT_FAILED`, `clubd` prints `clubd: a module emitted more than it declared` and keeps running.

### 4.6 Import through the hub

`app_import` keeps its two passes. A record is accepted when its type is a hub row of class `EV_EPHEMERAL` outside
the root base (`CLUB_BASE_ROOT .. + 0xFF`); otherwise `APP_E_FORMAT` and nothing is imported. Each command runs
with `hub_run` and the plain root output. `counts->rejected` counts appended facts whose type name ends in
`.rejected` (the convention of `cal.rejected`; every subsystem names its `*_REJECTED` fact so).

### 4.7 Tests (T204-app)

Through `app.h` on `simfs` and `simclock`, with a test registry of invented modules where the real ones are not
needed (`tests/appfx.c` builds JWTs with an invented email): open with each new error; replay rebuilds slices;
a `CLUB_CALLED` and two facts in the log share `corr` = the called seq; a read-only call writes nothing; a write
call that changes nothing writes nothing; no header, a malformed JWT and a JWT without `email` each answer the
exact refusal text with 200; a new email adds one person and then calls; a full people list refuses; a failed
append (simfs fault) answers 500 and `APP_STOP` and every later call refuses; import of a root command is
`APP_E_FORMAT`; `rejected` counting; the self-test refuses a toolset with a duplicate name.

---

## 5. The new `systems/club/root/app`, part 2 (T205-app)

### 5.1 Ticks

`CLUB_TICK {now_utc, mono_ms}` is run through the hub with the plain root output:

- periodically: `APP_TICK_MS` = 1000; the next tick is due at the monotonic time of the last tick plus 1000 (no
  catch-up bursts after a long exchange); the first tick right after open;
- once more after every request during which a `CLUB_CALLED` was written, after the reply is sent (`bool
  app_wrote(const app_t *a)` tells `clubd`); it does not move the periodic schedule;
- never while the wall clock is unsynced (no time, no tick).

`app_rc_t app_tick(app_t *a, int64_t now_utc, uint64_t mono_ms)`: `APP_OK`, or `APP_E_LOG` (stop, exit 3).

### 5.2 The executor for `CLUB_NET_WANTED`

The signal callback queues each `CLUB_NET_WANTED` in a FIFO of `APP_ADAPTERS_MAX` = 4 entries (one per adapter: a
sync module never has two calls in flight). A second one for an adapter that already has one queued, one for an
adapter id not in the registry, or one that does not fit, is answered at once (pushed as the next input) with
`CLUB_NET_DONE {call, op, adapter, outcome CLUB_NET_LIMITED, http_status 0, commands 0}` and a line
`clubd: adapter N asked for a second call` on standard error.

`app_rc_t app_net_turn(app_t *a, ports_clock_t mono, ports_wall_t wall)` does at most one exchange (`clubd` calls it
once per loop turn; `bool app_net_pending(const app_t *a)`):

1. Take the oldest entry; find the adapter by `wanted.adapter == club_adapter_t.id`.
2. Budget: `deadline_ms` of the signal is a duration in milliseconds for the whole exchange; 0 means
   `APP_NET_DEADLINE_DEFAULT_MS` = 10000; above `APP_NET_DEADLINE_MAX_MS` = 15000 it is cut to 15000 (the server
   serves no request while it waits). The absolute deadline is `now_ms + budget`.
3. `build(session, &config, &slices, &wanted, &scratch, &request)` with `scratch` a `core_buf_t` over
   `APP_NET_REQUEST_BYTES` = 16384. False, or a request with an empty host: outcome `CLUB_NET_REFUSED`, status 0,
   no exchange.
4. The exchange through the port `app_https_t` (5.3) into `APP_NET_BODY_BYTES` = 1,048,576. The scratch is zeroed
   right after (it held the authorization value).
5. Transport failure: outcome by the table in 5.3, `parse` is not called. Otherwise `parse(session, &wanted, status,
   body, &a->arena_, &commands, done_arg)` with the MCP arena (free between requests; marked before, reset after).
   `commands.command(ctx, cmd)` runs `cmd` through the hub at once (plain root output, `corr` 0) and returns true
   when the hub ran it (a rejection is a fact, so it counts), false for `HUB_E_TYPE`, `HUB_E_KIND` or a dead app. A
   failed append marks the app dead; every further command returns false.
6. Push `CLUB_NET_DONE {call, op, adapter, outcome, http_status, 0, commands = number of true answers, now_utc =
   wall seconds after the exchange (0 when unsynced), arg = done_arg}` through the hub.
7. Return `APP_E_LOG` when dead, otherwise `APP_OK`.

Guarantee for the adapter designers: while the process lives, every `CLUB_NET_WANTED` gets exactly one
`CLUB_NET_DONE`, at most its budget plus one loop turn later. After a restart a call that was in flight gets none:
a sync module that records a started call in a fact must give it up by wall time (`CLUB_TICK.now_utc`). A request
that was sent before a crash may have been applied outside; repeats must be idempotent on the outside system's side.

Why 1 MiB for a response: the largest outside list today is about 260 KB; 1 MiB leaves four times that before the
answer is `CLUB_NET_TOO_LARGE`, after which the adapter must page. 16 KiB of request scratch holds a path, headers
and any change body the adapters send (all are short JSON).

### 5.3 The HTTPS port

`root` sees one blocking call, declared in `app.h`:

```c
typedef enum {
    APP_HTTPS_OK = 0,
    APP_HTTPS_UNREACHABLE,
    APP_HTTPS_TLS,
    APP_HTTPS_TIMEOUT,
    APP_HTTPS_TOO_LARGE,
    APP_HTTPS_BAD_ANSWER
} app_https_rc_t;

typedef struct {
    void *ctx;
    app_https_rc_t (*exchange)(void *ctx, const club_request_t *request, uint64_t deadline_ms, char *body,
                               size_t cap, uint16_t *status, size_t *body_len);
} app_https_t;
```

One request to `request->host` on port 443, method and path as given, headers `Host`, `Content-Type` (when not
empty), `Authorization` (when not empty), `Content-Length` (when there is a body), `Accept: application/json`,
`User-Agent: simple-club/0.2`, `Connection: close`; the whole response body (chunked or not) into `body`; OK means
an HTTP status was read, whatever it is (the adapter's `parse` judges 401 or 429).

| Port result | `CLUB_NET_DONE.outcome` |
|---|---|
| `APP_HTTPS_OK` | what `parse` returns |
| `APP_HTTPS_UNREACHABLE`, `APP_HTTPS_TLS` | `CLUB_NET_UNREACHABLE` (a certificate failure is not the genuine system) |
| `APP_HTTPS_TIMEOUT` | `CLUB_NET_TIMEOUT` |
| `APP_HTTPS_TOO_LARGE` | `CLUB_NET_TOO_LARGE` |
| `APP_HTTPS_BAD_ANSWER` | `CLUB_NET_BAD_ANSWER` |

`lib/io/httpsx` provides `httpsx_rc_t httpsx_exchange(httpsx_t *x, const httpsx_request_t *rq, uint64_t
deadline_ms, char *body, size_t cap, httpsx_response_t *rs)` with `httpsx_request_t` holding the six `core_str_t`
of `club_request_t` and `httpsx_response_t {uint16_t status; size_t body_len;}`; `clubd` binds the port with a
shim of a few lines. The fake for tests lives in `systems/club/root/app/tests/appfx.c`: a script of up to 16
answers (port result, status, body), each call copies method, host, path and body of the request and whether an
authorization was present, and fails the test when called more often than scripted.

### 5.4 The credentials file

`clubd serve ... --credentials PATH` (optional). `clubd` splits `PATH` at its last `/`, opens the directory with a
second `posix_fs_t` and reads the name with `read_all` into `APP_CREDENTIALS_BYTES` = 16384; the app parses the
bytes (pure) at open:

- lines end with LF (the last may lack it); empty lines and lines starting with `#` are skipped;
- every other line is `KEY=VALUE`: KEY 1..64 bytes of `A-Z 0-9 _` starting with a letter; VALUE 1..4096 bytes of
  anything but NUL, CR and LF; nothing is trimmed;
- at most `APP_CREDENTIALS_KEYS` = 32 keys; a repeated key, a CR anywhere, or any other line is an error.

Errors: the file missing or unreadable, `clubd: cannot read the credentials file` (exit 1); too large,
`clubd: the credentials file is larger than 16384 bytes`; invalid, `clubd: the credentials file is invalid at
line N` (exit 1). Values are never printed, logged, put in an event, a slice, a reply or a test fixture;
messages name at most a line number or a key. `club_config_t.get(ctx, key)` returns a view of the value, or
`{NULL, 0}` for a missing key or when no file was given (a value is never empty). The bytes stay in `app_t` for
the process's life.

### 5.5 Adapter sessions

`session_bytes` of each adapter, rounded up to 64, carved from `APP_SESSION_BYTES` = 65536 in registry order,
zeroed at open and never touched by the root again; never logged or persisted. Too large in total: `app_open`
fails with the new `APP_E_ADAPTERS`, which also covers two adapters with one id, more than `APP_ADAPTERS_MAX`, and
an adapter whose `build`, `parse` or `status` is NULL or whose `sync_slice` has no fold.

### 5.6 `clubd import` into the running service

`clubd import --dir D FILE` no longer touches the log. It hands the import to the `clubd serve` that runs on `D`
and waits for its answer, through two small files in `D` (kfs names):

1. The client removes a stale `import.result` (NOT_FOUND is fine), then writes `import.request` with `replace`
   (atomic, mode 0600): one line `<nonce> <FILE>\n`, the nonce the decimal monotonic milliseconds of the client.
2. The service, once per loop turn (`app_rc_t app_import_poll(app_t *a)`; one `read_all` of at most 128 bytes,
   normally NOT_FOUND), removes `import.request`, imports `FILE` with `app_import_file` and writes `import.result`
   with `replace`: `<nonce> <the line clubd prints today>\n`.
3. The client polls `import.result` every 200 ms (a timed wait on an `osal` condition nobody signals) for up to
   `APP_IMPORT_WAIT_MS` = 300000, prints the line without the nonce (to standard output when it starts with
   `imported:`, else to standard error), removes `import.result` and exits 0 or 1. With no answer in time it removes
   `import.request` if still there and prints `clubd: the running service did not answer within 300 s; is clubd
   serve running on this directory?` (exit 1).

Why: the log keeps exactly one writer at all times (today an import beside a running `serve` breaks the log, and
nothing locks it); nothing new listens on any socket; and the protection is the data directory itself (mode 0700,
owned by the service user): whoever can create `import.request` can already rewrite `club.dlog`, so no new secret
and no new trust appears. An import needs the service running; with the service stopped the client waits and
says so. An import that fails to append exits the service with 3 after it wrote `import.result`.

### 5.7 The loop of `clubd serve`

One thread. Per turn:

1. `plis_wait` on the listener for `min(1000, ms until the next tick)`, or 0 when an exchange is pending.
2. A ready connection is served as today (10 s to read, 10 s to send, drain after a refusal); `APP_STOP` exits 3
   after the reply; `app_wrote` gives the extra tick.
3. A due tick (`app_tick`).
4. `app_import_poll`.
5. One `app_net_turn` when `app_net_pending`.

Any `APP_E_LOG` exits 3. `clubd serve --dir D --port P [--origin O]... [--credentials PATH]`; `clubd import --dir D
FILE` keeps its syntax.

### 5.8 During replay

Nothing of section 5 runs while `app_open` replays: no tick, no executor, no `build` or `parse`, no exchange, no
import poll, no tool call, no person added. Signals that reactors emit while facts are replayed are discarded by
`hub_replay`. The queue starts empty, sessions start zeroed, the first tick is the first loop turn after open.

### 5.9 Tests (T205-app)

`simfs`, `simclock` and the HTTPS fake: periodic and extra ticks (and none while unsynced); a sync module of the
test registry asks for a call: one exchange per turn, request fields as built, `parse` commands reach the hub, the
`CLUB_NET_DONE` carries outcome, status, command count and `done_arg`; each transport failure maps per 5.3;
budget 0, 15000 and 20000; a second request for a busy adapter is answered `LIMITED`; `build` false; the scratch is
zero after the exchange; a failed append inside `parse` stops with `APP_E_LOG`; credentials: every rule of 5.4 with
invented keys, `get` of a missing key; sessions carved and zeroed; import poll: request, result line, a missing
file, the log's own name, a bad request file; nothing of the executor runs during replay (a stored fact whose
reactor emits `CLUB_NET_WANTED` causes no exchange).

---

## 6. `lib/rt` limits (T20B-rt)

### 6.1 256 types

`lib/rt/rxwire/rxwire.h`: `#define RXW_MAX_TYPES 256u` (was 128). What depends on it:

- `lib/rt/rxwire/src/rxwire.c`: `chk_queue`'s `uint16_t dep[RXW_MAX_TYPES]` (512 bytes of stack now) and
  `rxwire_well_formed`; the O(T^2) unique-id check (32,640 comparisons, once per open).
- `lib/rt/rxindex`: nothing but the limit; the index is 16 + 10 x 256 + 2E bytes at most.
- `lib/rt/rxwire/tests/rxwire_full_test.c`: its fixture folds every row with one fold, but `n_in` is `uint8_t`
  (at most 255), so the fixture uses two folds (slices 0 and 1, rows below 128 and the rest), the lookups expect
  fold 0 or 1 by row, and the hard-coded rows (97..127, 95) are written relative to `RXW_MAX_TYPES`; the depths
  it expects (31, 32, 33) do not change.
- `lib/rt/rxwire/tests/rxwire_args_test.c` and `lib/rt/rxindex/tests/rxwire_index_test.c` use the constant and
  keep passing; the comment "1296" becomes 2576.
- `lib/rt/rx`: no array depends on it.

### 6.2 Version tracking off

Today `run_fold` copies the slice into `scratch`, calls the fold and compares (`memcpy` + `memcmp` of the whole
slice per fold call: 512 KiB of memory traffic per call on a 256 KiB slice), and bumps `ver_[slice]` when the bytes
differ. `lib/rt/sel` only needs stamps that change whenever the state may have changed (it compares for
equality); nothing in the tree reads `rx_version` outside the rx tests today. Change in `rx.h`:

```c
typedef enum { RX_VERSIONS_BY_CONTENT = 0, RX_VERSIONS_BY_CALL = 1 } rx_versions_t;

typedef struct {
    /* every existing field, unchanged and in the same order */
    rx_versions_t versions;
} rx_config_t;
```

- `RX_VERSIONS_BY_CONTENT` (0, so every existing caller keeps today's behaviour): as today.
- `RX_VERSIONS_BY_CALL`: no copy and no compare; the version of a slice increases by one on every call of its fold,
  changed or not (selectors may recompute more often, never miss a change); `scratch` may be NULL and
  `scratch_cap` 0 (they are ignored).
- `rx_init` refuses any other value of `versions`. `rx_t` keeps the mode (one more field).
- Tests: by call, a fold that changes nothing still bumps; scratch NULL accepted by call and refused by content;
  value 2 refused; every existing test unchanged. The contract comment of `rx.h` says the same.

---

## 7. `systems/club/root/synctool` (T20S-synctool)

A tool module over the adapters. Header in the tree: `synctool_ctx_t`, `synctool_toolset`,
`synctool_use_adapters`. Deps: kit, mcp (flags), `lib/fmt/jdom` (arguments), `lib/fmt/eutime` (dates), core.

- `bind(ctx, env)`: copies `*env` into the context; false for NULL arguments. `synctool_use_adapters(ctx, list, n)`:
  copies up to `SYNCTOOL_ADAPTERS_MAX` (4) pointers; false for NULL ctx, list NULL with `n > 0`, `n > 4`, an adapter
  with NULL `name` or `status`, or two adapters with the same name (ASCII case-insensitive). Sets `bound`.
- A status line reads `club_slice(env, adapter->sync_slice)` and `adapter->status(slice, &st)`. Times are
  `YYYY-MM-DDTHH:MM:SSZ` (UTC, from `eutime_day_to_text` of the day plus the second of the day); 0 means never.
- Outcome words for `club_sync_status_t.last_outcome` (read as the outcome of the last failed call):
  `CLUB_NET_REFUSED` "refused by the outside system", `CLUB_NET_UNREACHABLE` "could not reach the outside system",
  `CLUB_NET_TIMEOUT` "timed out", `CLUB_NET_BAD_ANSWER` "the answer could not be read", `CLUB_NET_TOO_LARGE` "the
  answer was too large", `CLUB_NET_UNAUTHORIZED` "the credentials were refused", `CLUB_NET_LIMITED` "the outside
  system asked to slow down", any other value "unknown outcome N".

One status line:

```
<name>: last successful pull <time|never>; last failure <none|<time>: <words>>; waiting changes <w>; failed changes <f>; <idle|a call is running now>.
```

or `<name>: status unavailable.` when the slice is missing or `status` returns false.

### 7.1 `get_sync_status`

- Title: `Show sync status of outside systems`
- Description: `Shows, for each outside system this server mirrors (for example the point of sale), when data was
  last pulled from it successfully, when a call to it last failed and why, how many changes made here are still
  waiting to be sent or have failed, and whether a call is running now. Times are UTC in ISO 8601 form, for example
  2026-12-05T20:00:00Z. Read-only: it changes nothing and calls no outside system.`
- Schema: `{"type":"object","properties":{},"additionalProperties":false}`
- Flags: `MCP_TOOL_READ_ONLY`. Submits nothing.
- Output: first line `N outside systems.` (`1 outside system.`; with none, the single line `No outside systems are
  connected.`), then one status line per adapter in registry order.
- Errors (`isError`): any argument `<key>`: `Bad argument <key>: get_sync_status takes no arguments.`; not bound:
  `Failed: the sync status is not available.`

Example (invented):

```
2 outside systems.
pos: last successful pull 2026-12-05T20:00:00Z; last failure none; waiting changes 0; failed changes 0; idle.
doors: last successful pull never; last failure 2026-12-05T19:58:10Z: the credentials were refused; waiting changes 3; failed changes 1; a call is running now.
```

### 7.2 `sync_now`

- Title: `Sync outside systems now`
- Description: `Asks the server to pull from and push to its outside systems now instead of waiting for the next
  scheduled sync. Give system (a name that get_sync_status lists) to sync one system, or leave it out to sync all.
  The sync runs in the background a few seconds later: this tool does not wait for it and does not report its
  result, so call get_sync_status afterwards. Asking again while a sync runs does no harm.`
- Schema: `{"type":"object","properties":{"system":{"type":"string","description":"Name of one outside system as
  get_sync_status lists it. Leave out to sync all."}},"additionalProperties":false}`
- Flags: `MCP_TOOL_IDEMPOTENT` (not read-only: it causes outside calls; not destructive).
- Commands: one `CLUB_SYNC_NOW {adapter = club_adapter_t.id}` per chosen adapter, in registry order, through
  `club_submit` (they normally produce no fact).
- Output: first line `Requested a sync of <name>[, <name>]...; it runs in the background.`, then the status line of
  each chosen adapter as it is now.
- Errors (`isError`), checked before anything is submitted: `system` not a string: `Bad argument system: it must be
  a string.`; unknown (ASCII case-insensitive match): `Bad argument system: no outside system is named "<value>";
  the names are <name>, <name>.`; another key: `Bad argument <key>: sync_now takes only system.`; no adapters:
  `Refused: no outside systems are connected.`; a submit that is not `CLUB_SUBMIT_OK` (also `TOO_MANY_FACTS`):
  `Failed: the sync request for <name> could not be recorded; nothing more was requested.`; not bound: `Failed:
  the sync status is not available.`

Example (invented): arguments `{"system":"POS"}` give

```
Requested a sync of pos; it runs in the background.
pos: last successful pull 2026-12-05T20:00:00Z; last failure none; waiting changes 1; failed changes 0; idle.
```

### 7.3 Tests (T20S-synctool)

With `hub` and two invented adapters whose sync modules fold an invented status fact and react to
`CLUB_SYNC_NOW` with a `CLUB_NET_WANTED` (seen through `hub_memlog_t.signals`): every output line above, never,
each outcome word, unknown outcome, status unavailable, zero, one and two adapters; `sync_now` for one (case
folded), for all (two signals in order), each error text, nothing submitted on a bad argument; `use_adapters`
refusals; the tool table (names, flags, schemas parse).

---

## 8. Memory of the process after wave 2

All static, inside `clubd`'s one `static` struct; no allocation.

| Part | Bytes |
|---|---|
| slices (`APP_SLICE_BYTES`: up to 40 slices of at most 256 KiB, plus 64 KiB for alignment and one larger justified slice) | 10,551,296 |
| `hub_t` (type table, folds, reactors, index, runtime, effects) | about 24,576 |
| MCP arena, also the arena of `parse` | 1,048,576 |
| HTTPS response body (`APP_NET_BODY_BYTES`) | 1,048,576 |
| response buffer and response body | 263,168 + 262,144 |
| request buffer (`APP_INBOX_CAP`) | 81,920 |
| adapter sessions (`APP_SESSION_BYTES`) | 65,536 |
| tool text (`APP_TEXT_CAP`) | 32,768 |
| file and log I/O (`APP_IO_BYTES`) | 24,960 |
| credentials (`APP_CREDENTIALS_BYTES` and the key index) | about 17,400 |
| tool contexts (`APP_TOOLCTX_BYTES`) | 16,384 |
| request scratch of `build` (`APP_NET_REQUEST_BYTES`) | 16,384 |
| JWT scratch and email | 12,544 |
| the rest (ports, listener, queue, toolsets, origins) | a few KiB |
| **Total without TLS** | **about 13.5 MB (12.9 MiB)** |
| TLS client state of `lib/io/httpsx` | `HTTPSX_STATE_BYTES` (unknown; to be filled by the httpsx task) |

The slices are the bulk and are sized for the worst case the subsystem designers were given; the real sum is what
`hub_memory_bytes` reports, and `clubd` prints it at start. The undo copy and the runtime's slice scratch of wave 1
are gone (T204-app, T20B-rt). Tool text stays 32 KiB: a `tools/call` answer is at most about 6 x text + 120 bytes,
which fits the 256 KiB body.

---

## 9. Order of the implementation tasks

| Task | Needs merged first | Can run beside |
|---|---|---|
| T20B-rt | nothing | T201-mcp, T201-claims, subsystem tasks |
| T201-mcp | nothing (touches one line of `caltool.c`; merge before or after T206 with a trivial conflict) | T20B-rt, T201-claims |
| T201-claims | nothing | T20B-rt, T201-mcp |
| T204-hub | T20B-rt (`RX_VERSIONS_BY_CALL`, 256 types) | T201-*, subsystem tasks |
| T20S-synctool | T201-mcp (flags), T204-hub (its tests) | T204-app |
| T204-app | T204-hub, T201-mcp, T201-claims, the people state module (`people_module`, `people_by_email`, `people_make_add`), the calendar's `cal_module` and `caltool_toolset` (T206) | T20S-synctool |
| T205-app | T204-app, T20S-synctool; for `clubd`'s binding only, `lib/io/httpsx` (the app and its tests use the fake) | adapter tasks |

Registry rows for subsystems and adapters that merge after T204-app (or T205-app) starts are added by the lead at
merge time: one line in `src/registry.c` and one dep in `BUCK` each, with the app tests re-run.

---

## 10. Departures from `plan/wave2.md`, and open questions

Departures (decided here):

1. **`mcp_server_t` also gets `admit` / `admit_ctx`** (section 3). Without it the root cannot know which tool runs
   (needed for `CLUB_CALLED.toolset` and `.tool`) nor refuse a call before the tool runs. The tool signature is
   unchanged.
2. **Task names.** T201 is split into T201-mcp and T201-claims, T204 into T204-hub and T204-app; synctool is
   T20S-synctool; the `lib/rt` task keeps T20B (as T20B-rt).
3. **`CLUB_CALLED` may not be consumed** by any module (section 1.2 check 2): it is written by the root before the
   facts of a call, after those facts were folded, so a fold of it could not see the same order on replay.
4. **The hub adds an outbox fold** for signals nobody consumes, because `rxwire` refuses an emitted type with no
   consumer.
5. **`clubd import` always goes through the running service** (section 5.6); the offline import is gone.
6. **`CLUB_NET_WANTED.deadline_ms` is read as a duration**, cut to 15 s (section 5.2).
7. **`club_sync_status_t.last_outcome` is read as the outcome of the last failed call** (section 7), as the tool
   must say why the last failure happened.

Open questions for the lead, each with my recommendation:

1. *Until the signature task lands, anyone who can reach `127.0.0.1:P` can name any email in a made-up JWT.*
   Recommendation: accept it for wave 2 (the port is loopback only and the proxy is the only client); schedule the
   signature task right after T205-app.
2. *An outside pull of N new records appends N or more facts, each with its own `fsync`* (`dlog_append` is one
   `append_sync`). A first pull of a 260 KB list may take tens of seconds on slow storage while the server waits.
   Recommendation: a later `dlog` task adds an append of a batch with one `fsync`, used per instant.
3. *Registry indices are part of the log format* (`CLUB_CALLED.toolset`, `.tool`). Recommendation: keep them
   append-only as section 4.1 says and tell tool designers that tools are only ever appended to a table, never
   reordered.
4. *The name given to a person added on first sight* is the local part of the email. Recommendation: keep it;
   people can rename themselves with a people tool.
5. *Every `tools/call` without a signed-in caller is refused, also read-only ones* (wave 1 served the calendar to
   anyone on loopback). Recommendation: keep it; most wave 2 data is private, and the conformance script still
   passes.

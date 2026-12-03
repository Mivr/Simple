# call

`call` is the generic pure module that receives a tool call in the system that owns the tool. Front wraps a client's
call in an envelope (`call.request_<n>`, one entry per target system `n`) and routes it into system `n`; there
`call.unwrap_<n>` of each tool subsystem unwraps it, drops it unless it is addressed to that very subsystem, and
re-emits it as the subsystem's `call.asked`. The contract is `plan/wave5/host.md` (D5, D27, D31, D32, D36, section 2's
row of `lib/mod/call`, 3.3, 3.10, 5, 6.7, 7.1, 11.1) and `plan/wave5/runtime.md` (4.7, 4.8, 5, 6).

## What it does

| Envelope in (`call.request_<n>`) | What comes out | When nothing comes out |
|---|---|---|
| address is this instance's own, start is this instance's, ticket and tail well formed | one `call.asked` in the same step: the same 32 fixed bytes and the same tail, byte for byte | |
| `address.system` is not this instance's system, or not 1 to 16 | nothing | always |
| `address.slot` is not this instance's subsystem slot (`ev_view_base / 4096`), or not 1 to 5 | nothing | always |
| `starts` is not the start the instance last saw in `rt.started` (older or newer) | nothing | always |
| `ticket.tool` above 159, `ticket.caller` outside 1 to 3, `ticket.reserved` not 0 | nothing | a stored record of an older build; the module never emits a record its own catalog would refuse |
| the tail the view holds is not `args_bytes` long, or `args_bytes` is above 65,472 | nothing | a stated length that disagrees with the record |
| the host refuses the reservation | nothing | the step is refused by the host |

A reply (`call.reply`) is not handled here: the subsystem's view emits it and the route carries it to Front. The module
has one handler and no handler for `call.reply`, `call.asked`, `rt.started`, a tick or anything else, so it holds no
wait (host.md 6.7, row `call.unwrap_<n>`: none). `rt.started` is only folded.

## The address rule

An instance's own address is `{system: ev_view_system, slot: ev_view_base / 4096}`. The handler compares the envelope's
`address` with its view (a handler may; a fold may not, 3.10). Both fields are range checked in code before they are
compared, and the slot is multiplied in 32 bits, so a slot of 17 cannot wrap into the base of slot 1. An envelope for
another system, another subsystem of the same system, address zero or an out-of-range address is dropped without a
trace. An instance cannot know its own system number from anything but its view: the system declaration must put
`call.unwrap_<n>` into system `n` (the route into system `n` carries `call.request_<n>` only).

## The start rule

Selector `call.starts` (`call_starts`, 8 bytes) folds the payload of every `rt.started` as given; the instance's state
is that one number, zero before the first start. An envelope is taken only when its `starts` equals it. An envelope of
an older start is the one on a link at a restart (D27); one of a newer start cannot exist, since every system takes
`rt.started` before any routed input, and is dropped too.

## The time rule

The envelope has no time field (D32, N1). The step that handles it carries the admission time of the call, the stamp
Front's step had, and every record of the call's chain carries it: the `call.asked` the module emits gets the head time
of the envelope, known or not. The module reads no time and compares none.

## Declaration

A subsystem that answers tools lists the `call` library catalog (`call.asked`, `call.reply`) in its own catalog and
declares one instance of `call.unwrap_<n>`, `n` its system number, with no binds and no initial content. System `n`'s
foreign catalog lists `call.request_<n>`; the instance's slot 0 resolves to that foreign kind, slot 1 (`call.asked`) to
the subsystem's own kind. Front's own subsystems get no instance (D36).

| Number | Descriptor | Module name |
|---|---|---|
| 1 | `call_module` | `call.unwrap_1` |
| 2 to 16 | `call_2_module` to `call_16_module` | `call.unwrap_2` to `call.unwrap_16` |

## What a subsystem receives and must send back

Its `ask` modules handle `call.asked`: `call_request` (ticket, starts, address, `args_bytes`) and the arguments object
as the tail, `args_bytes` long. They check `ticket.tool` against their table, parse the arguments and emit the typed
request or the closing `answered`, which starts with the same `call_request`. The view emits one `call.reply` with the
same ticket; Front completes the call. Nothing is sent back to the module.

## Files

| File | Content |
|---|---|
| `call.h` | the state types and the sixteen descriptors (`call_module`, `call_2_module` to `call_16_module`) |
| `src/call_on.c` | `call_on_request`: the checks and the copy |
| `src/call_fold.c` | `call_starts_on_started` |
| `src/call_glue.h`, `src/call_glue.c` | the glue of runtime.md 5.2, complete for number 1 (`call_module`): the slot enum, the accessor and the emit function serve every number |
| `src/call_glue_2.c` to `src/call_glue_16.c` | one numbered glue file per number: its thunks, slot table `{call_request_<n>_entry, call_asked_entry}`, emit, handler, fold, selector and read tables and `call_<n>_module` |
| `tests/call_bench.*` | the test kit: sixteen modules, five scopes, any system number, a direct handler call |
| `tests/call_*_test.c` | descriptors, addressing (exhaustive), unwrapping, starts, time, replies, ranges, direct calls |
| `tests/call_fuzz.c` | folds stored starts, then delivers and steps generated envelopes against a model in standard C |

Why there are sixteen glue files: a handler row's kind is fixed in its descriptor and a named slot needs a fixed entry,
so each number is its own module object. `tools/evborders.py` checks a numbered glue family (runtime.md 7.4, "One
module object per kind"): `src/call_glue.c` is number 1 and `src/call_glue_<n>.c` holds number `n` from 2 to 16, each
checked like the first glue file, and a descriptor or table in any other source is `declaration-outside-glue`.

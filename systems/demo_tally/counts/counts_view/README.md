# counts.view

The view module of the sample's tool group (ruling K, `plan/wave5/host.md` sections 5.2, 5.3 and 5.6): it turns the one
closing record `counts.answered` into the bytes a client gets, as one `call.reply` of rows (`lib/view/rows`). Every
ported tool group copies this shape.

| Part | Content |
|---|---|
| module name | `counts.view`; descriptor `counts_view_module` (`src/counts_view_glue.c`) |
| handles | `counts.answered` (`COUNTS_ANSWERED`, with its tail: the text) |
| emits | `call.reply` (`COUNTS_CALL_REPLY`), exactly one per answer, `conn` the answer's `call.ticket.conn` |
| state, selector, reads, scratch | none; the module is pure |

One row of shape `COUNTS_VIEW_SHAPE_ANSWER` per answer. Numbers are `rows_unsigned` (counter, key
`COUNTS_VIEW_KEY_COUNTER`) and `rows_signed` (total and amount; a minus sign for negatives, never a plus sign).

| `outcome` | Text | `is_error` |
|---|---|---|
| `ADDED` | `Counter <counter> is now <total> (changed by <amount>).\n` | 0 |
| `SHOWN` | `Counter <counter> is <total>.\n` | 0 |
| `FULL` | `Refused: counter <counter> is <total>; adding <amount> would leave -5000 to 5000.\n` | 1 |
| `BAD_ARGUMENTS` | the tail's text as it is, no newline added | 1 |
| `BROKEN`, an outcome of 0 or above 5, or a `text_bytes` unlike the tail's length | `Refused: the counter could not be read or changed.\n` | 1 |

An outcome outside 1 to 5 can only come from a stored record (ruling T3); a reply is still given, so the call ends. A
`text_bytes` unlike the tail's length is broken for every outcome, `ADDED` and `SHOWN` included. The values of a stored
record are written as they are, at any size.

## Files

| File | Content |
|---|---|
| `counts_view.h` | the shape and key constants, the descriptor |
| `src/counts_view_on.c` | the handler: the outcome table, the broken rule, the reply |
| `src/counts_view_text.c` | the five fill functions, one per text |
| `src/counts_view_glue.h`, `src/counts_view_glue.c` | the glue of `runtime.md` 5.2: thunk, emit row, handler row, descriptor, emit function |
| `tests/counts_view_bench.c`, `.h` | the bench (a stand-in subsystem listing the catalog, on the kit) and a direct harness for what the kit cannot deliver (a text length unlike the tail) |
| `tests/counts_view_table_test.c` | every row of 5.6's client table renders its text; extremes |
| `tests/counts_view_broken_test.c` | unknown outcomes, text lengths unlike the tail |
| `tests/counts_view_reply_test.c` | one reply per answer, the call's conn |
| `tests/counts_view_fuzz.c` | `counts.answered` with every field at its extremes, against a model written with `snprintf` |

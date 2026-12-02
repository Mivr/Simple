# rows: the reply of a view, as rows, and the text a client receives

`rows` is both ends of a tool's reply (`plan/wave5/host.md` section 4.6, decisions D26 and D29, rulings G6, J15,
K8). A view (a pure module of the subsystem that answers a tool) writes its reply as **rows**: a compact, typed form
of the text, carried as the tail of one `call.reply` event (`lib/mod/call/catalog`, entry `call.reply`, at most
65,488 tail bytes). Front's `mcpserve.reply` **renders** the rows into the text the client receives. The rendered
text is byte for byte the text today's tool module writes into its `core_buf_t`.

The module is pure: no writable static data, no I/O, no allocation, no other module but `lib/base/core` and the
`call` catalog's types. Every length is checked in 64 bits before a byte is read or written.

## The wire form of rows (a stored format)

A tail is a sequence of items. Every number is little-endian and unaligned. A non-empty tail starts with a row.

| Item | Tag | Bytes | Layout | Renders as |
|---|---|---|---|---|
| row | `ROWS_TAG_ROW` 1 | 3 | tag, `shape` u16 | nothing |
| literal | `ROWS_TAG_LITERAL` 2 | 3 + len | tag, `len` u16, the bytes | the bytes as they are |
| text | `ROWS_TAG_TEXT` 3 | 4 + len | tag, `key` u8, `len` u16, the bytes | the bytes as they are |
| unsigned | `ROWS_TAG_UNSIGNED` 4 | 10 | tag, `key` u8, value u64 | decimal, no sign, no leading zero: `0`, `18446744073709551615` |
| signed | `ROWS_TAG_SIGNED` 5 | 10 | tag, `key` u8, value i64 (two's complement) | `-` when negative, then the magnitude in decimal: `-9223372036854775808` |
| cents | `ROWS_TAG_CENTS` 6 | 10 | tag, `key` u8, cents i64 (two's complement) | `-?D+.DD`: `-` when negative, the units, `.`, two digits: `0.05`, `-123.45`, `-92233720368547758.08` |

`shape` names the kind of a row and `key` the meaning of a cell, both chosen by the view; the text renderer ignores
them (D29: a JSON renderer can be added later without changing a stored event). A literal is layout (spaces,
labels, line ends) and has no key. A cell written before any `rows_begin` opens a row of shape 0 first, so every
cell the builder writes is inside a row. A text or literal holds at most 65,535 bytes.

The cents form is the one every tool module writes today (`ledgertool_put_cents`, `banktool_put_amount`,
`closetool_put_amount`, `invtool_put_cents`, ...). A sign the view wants on a positive amount (`+12.50`) or a
currency after it (` EUR`) is a literal the view writes.

Example: `Removed.\nperson 2: Old Example; removed\n` in two rows is 71 bytes
(`tests/rows_wire_test.c`, `a_whole_reply_tail_is_pinned_byte_for_byte`):

```
01 01 00                      row, shape 1
02 09 00 "Removed.\n"         literal
01 02 00                      row, shape 2
02 07 00 "person "            literal
04 01 02 00 00 00 00 00 00 00 unsigned, key 1, 2
02 02 00 ": "                 literal
03 02 0b 00 "Old Example"     text, key 2
02 0a 00 "; removed\n"        literal
```

## The builder

`rows` is the builder. Its fields: `bytes` (where cells are written), `capacity` (the bytes it may use), `used`
(bytes written or counted so far), `rows` (rows begun), `counting` (count only, write nothing), `overflow` (sticky),
`reserved` (0). Every cell is all or nothing: a cell that does not fit in `capacity` is not written, `overflow` is
set, and every later call does nothing. A text or literal above 65,535 bytes, a text with a NULL pointer and a
length, a builder in filling mode without bytes, and a row past 65,535 rows set `overflow` too. A NULL builder is
ignored; a NULL literal is an empty literal.

## Measure, then fill

A view writes one `fill` function per reply and one handler per closing event. The handler:

```c
rows_reply reply = {.fill = people_view_fill_removed, .subject = &subject, .is_error = 0};
call_reply fixed = {0};
uint32_t bytes = rows_prepare(&reply, event->call.ticket.conn, &fixed);
unsigned char *tail = people_view_emit_call_reply(out, &fixed, bytes);
if (tail == NULL) return;
if (bytes > 0) rows_fill(&reply, tail, bytes);
ev_commit(out);
```

`rows_prepare` runs `fill` on a counting builder whose capacity is `ROWS_TAIL_MAX` and sets the fixed part: `conn`,
`is_error` (0 or 1), `rows`, `bytes`, `overflow` 0, and returns the byte count. `rows_fill` runs `fill` again on a
builder over the reserved tail with exactly that capacity. `fill` must be deterministic over its subject (a view is
pure, so it is). Nothing is allocated; the builder is 32 bytes on the stack.

| Case | `rows_prepare` | `rows_fill` |
|---|---|---|
| rows of `n` bytes, `n <= 65,488` | returns `n`; `bytes` `n`, `rows` the rows begun, `overflow` 0 | writes exactly `n` bytes into the tail |
| rows above 65,488 bytes (J15) | returns 0; `overflow` 1, `bytes` 0, `rows` 0 | not called (no tail) |
| no `fill` | returns 0; an empty reply, `overflow` 0 | not called |
| NULL reply | returns 0; `conn` set, `overflow` 1 | zeroes the tail |
| NULL fixed part | returns 0, runs nothing | |
| the second run writes more or less than measured | | zeroes the whole tail, so it renders `ROWS_MALFORMED` |
| `bytes` above 65,488, NULL tail or 0 bytes | | zeroes the tail (when above), else nothing; never writes outside `tail[0..bytes)` |

What a client then gets (D26): a reply flagged `overflow` gets today's internal-failure answer from Front. The cap
of the rows is a last resort: a view keeps its tool's 24,000-byte budget and its "more" line as today, so its rows
stay far below it.

## Rendering

`rows_render(tail, bytes, text)` appends the text of every cell, in order, to `text`. It treats the tail as untrusted:

| Result | When | The buffer |
|---|---|---|
| `ROWS_MALFORMED` | a NULL tail with bytes; `bytes` above `ROWS_TAIL_MAX`; a first item that is not a row; an unknown tag; an item whose head or bytes pass the end | unchanged, overflow flag untouched |
| `ROWS_TOO_LONG` | the rendered text is above `ROWS_TEXT_MAX` (32,768); a NULL buffer; a buffer already overflowed | unchanged, overflow flag untouched |
| `ROWS_TOO_LONG` | the text does not fit the buffer | content as before the call; the buffer's sticky overflow flag is set (`core_buf_t`'s rule) |
| `ROWS_RENDERED` | otherwise; an empty tail renders an empty text | the text appended |

The whole tail is checked before anything is written, so `ROWS_MALFORMED` wins over `ROWS_TOO_LONG`. Every item
moves at least 3 bytes, so the walk always ends. With a buffer of `ROWS_TEXT_MAX` bytes, as today's `text_[APP_TEXT_CAP]`,
the longest text is 32,767 bytes and a longer one is `ROWS_TOO_LONG`, exactly as a tool's text overflows today.

## Reproducing today's layouts

Everything about a reply's look that is not a number is a literal the view writes: labels, separators, `\n`,
padding. Small values that today are formatted by a helper (a UUID, a day, `HH:MM`) are formatted by the view into a
stack buffer and written as a text cell, or built from cells (`HH` as a literal `0` when below 10 and an unsigned).

**Measured text.** The builder counts tail bytes, not rendered bytes. A view that needs the rendered width (to pad a
column or to stop at a budget) adds it up as it writes: literal and text widths are their lengths, an unsigned is
its digit count, cents are the digits of the units plus 3 plus the sign. `tests/pen.c` is that helper in about 40
lines (`kit_pen`: the builder and a `shown` count, `pen_literal`, `pen_text`, `pen_unsigned`, `pen_cents`,
`pen_spaces`, `pen_cents_width`).

**An aligned table** (`tests/rows_table_test.c`, today's `closetool` profit and loss): pad a label to column 35 with
`pen_spaces(35 - width)` from a constant string of spaces, then right-align a figure in 10 columns with
`pen_spaces(10 - pen_cents_width(cents))` and `pen_cents`. A label made of cells (`Purchases: unclassified (2 EIKs)`)
is padded by the width the pen counted since the label began.

**A budget cut with a "more" line** (`tests/rows_budget_test.c`, today's `list_reservations` by date): today's code
writes a line, and when the text passed `24,000 - 200` it truncates back and stops. With rows the view does the
same with a copy of the builder: `kit_pen_mark mark = pen_mark(&pen);` before the line, and `pen_restore(&pen, &mark)`
when `pen.shown` passed the budget. Restoring the builder's fields undoes the line in both passes (a byte written
past `used` in the filling pass is overwritten by the next cell or lies past the measured end). The closing line
(`N more reservations not shown; call list_reservations with offset K ...`) is written after the walk. Both passes
take the same decisions because the width is computed from the cells, not from the tail.

**A value shown with control bytes as spaces** (`resvtool_put_value`): the renderer writes text as it is, so the
view cuts the value at each byte below 0x20 into text cells and literal spaces, and writes `-` for an empty value
(`tests/rows_resv_test.c`).

## Tests

| File | Proves |
|---|---|
| `rows_wire_test.c` | every item's bytes, the implicit row, a whole reply's tail pinned byte for byte |
| `rows_build_test.c` | counting writes nothing, exact fit, all-or-nothing and sticky overflow, the 65,535-byte cell, NULL handling, the row counter |
| `rows_reply_test.c` | the fixed part; exactly 65,488 bytes passes, one more is the overflow flag with no tail; measure equals fill to the byte with guard bytes on both sides; a fill that disagrees zeroes the tail |
| `rows_render_test.c` | each cell kind's text at its edges, order, shapes and keys ignored, the 32,768 cap against today's buffer and a wider one, appending, NULL and overflowed buffers |
| `rows_malformed_test.c` | every cut inside an item, unknown tags, lengths past the end (exact-size arrays, so the sanitizers see any read past them), a cell first, a tail above the maximum |
| `rows_people_test.c` | section 5.3: every reply text of the `people` view |
| `rows_resv_test.c` | section 5.4: the `book` failure texts with the view's `\n`, and the whole booking reply of today's `resvtool` test |
| `rows_table_test.c` | the profit and loss table of today's `closetool` test, both columns and one |
| `rows_budget_test.c` | a crowded night cut at the budget page by page, equal to today's algorithm written with `core_buf_t` |
| `rows_render_fuzz.c` | `rows_render` over arbitrary tails: a defined result, nothing written unless rendered, the same result twice, a small buffer agrees |
| `rows_model_fuzz.c` | rows built from generated cells through `rows_prepare` and `rows_fill` with guard bytes, rendered and compared with the plain concatenation formatted by `snprintf` |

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
| spaced text | `ROWS_TAG_SPACED` 7 | 4 + len | tag, `key` u8, `len` u16, the bytes as given | each byte below 0x20 as a space, every other byte as it is (today's `resvtool_put_value` loop) |
| masked text | `ROWS_TAG_MASKED` 8 | 5 + len | tag, `key` u8, `rule` u8, `len` u16, the bytes as given | the bytes as given, except those the rule masks (below); a rule other than 1 or 2 is `ROWS_MALFORMED` |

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

### The masked text cell and its two rules

`rows_text_masked(builder, key, text, rule)` writes tag 8, laid out as a text with one byte more, the rule. Spaced text
(tag 7) reproduces `resvtool` only; the masked cell is for the three other tools that show a user's text. Bytes are
masked one by one, so a multi-byte UTF-8 sequence (every byte 0x80 and above) is never touched, and the stored bytes
are the text as given: the renderer, and the flat form, apply the rule.

| Rule | Constant | Bytes 0x00 to 0x1F and 0x7F | Bytes 0x20 to 0x7E and 0x80 to 0xFF | Reproduces |
|---|---|---|---|---|
| 1 | `ROWS_MASK_SPACE` | a space | as they are | `postool_put_text`, `caltool_put_plain` |
| 2 | `ROWS_MASK_QUESTION` | `?` | as they are | `shifttool_put_shown` |

Any other rule value is refused when the cell is built (`overflow` is set, nothing is written, as for a text of more
than 65,535 bytes) and is `ROWS_MALFORMED` when a tail holding it is rendered. What stays with the view, as today: the
cut of `shifttool` to 64 bytes at a character boundary (the view passes the cut text), `caltool`'s refusal of text
that is not valid UTF-8 and its text for an empty name (the view decides both before it writes a cell).

The twin tests of `rows_masked_test.c` compare every byte value, alone and framed by ordinary bytes, with 256-entry
tables of what the tools write (`tests/masked_tables.c`). The borders do not let a test under `lib/view` depend on
`systems/club`, and those functions are not public, so the tables were produced and checked once by a linking
comparison, kept out of the tree: a test linked against today's `postool_put_text`, `shifttool_put_shown` and
`caltool_put_plain` rendered each byte 0 to 255 alone and framed as `ab<byte>cd`, in release and under the sanitizers,
and compared with the masked cell (rule 1 for `postool` and `caltool`, rule 2 for `shifttool`): 512 cases for each of
`postool` and `shifttool` all equal; `caltool` equal on the 256 cases of bytes 0 to 0x7F and a text of valid UTF-8
(the 256 cases of bytes 0x80 to 0xFF are refused by `caltool` as invalid UTF-8 and have no output to compare); the
`postool` and `caltool` outputs equal each other on every case both write. The tables are those tools' outputs.

## The builder

`rows` is the builder. Its fields: `bytes` (where cells are written), `capacity` (the bytes it may use), `used`
(bytes written or counted so far), `shown` (rendered bytes so far), `column` (rendered bytes of the current line),
`rows` (rows begun), `counting` (count only, write nothing), `overflow` (sticky), `flat` (the reply is written flat,
below), `reserved` (0). Every cell is all or nothing: a cell that does not fit in `capacity` is not written,
`overflow` is set, and every later cell writes nothing. A text or literal above 65,535 bytes, a text with a NULL
pointer and a length, a builder in filling mode without bytes, and a row past 65,535 rows set `overflow` too. A NULL
builder is ignored; a NULL literal is an empty literal.

### What it tracks, in both passes

Both passes run the same `fill`, so a view that decides on `shown` or `column` takes the same decision in both.

| Cell | adds to `shown` | `column` becomes |
|---|---|---|
| row | 0 | unchanged |
| literal, text | its length | the bytes after its last `\n` when it holds one, else `column` + length |
| spaced text | its length | `column` + length (a `\n` renders as a space) |
| masked text | its length | `column` + length (a `\n` renders as a space or `?`) |
| unsigned, signed | its digits and sign | `column` + the same |
| cents | its digits, sign and 3 | `column` + the same |

Widths are bytes, as today's padding code counts them. A cell that does not fit (or comes after an overflow) is not
written but still counts: that is what keeps the measuring pass and the filling pass equal when a view writes a line
past the measured end and then undoes it. A refused cell (too long, NULL bytes) counts nothing.

| Call | Does |
|---|---|
| `rows_shown(builder)`, `rows_column(builder)` | read the two counts (0 for a NULL builder) |
| `rows_text_spaced(builder, key, text)` | a spaced text cell |
| `rows_text_masked(builder, key, text, rule)` | a masked text cell under rule `ROWS_MASK_SPACE` or `ROWS_MASK_QUESTION`; any other rule sets `overflow` |
| `rows_pad_to(builder, column)` | spaces as one literal until `column` is reached; nothing when the line is already there or past it; a pad above 65,535 spaces sets `overflow` |
| `rows_unsigned_right`, `rows_signed_right`, `rows_cents_right` `(builder, key, value, end)` | pad so that the number ends at column `end`, then the number as its cell; no pad when it is as wide as `end` or wider |
| `rows_restore(builder, mark)` | with `rows mark = *builder;` taken before a line: restores `used`, `shown`, `column`, `rows` and `overflow`; `bytes`, `capacity`, `counting` and `flat` stay. In a flat builder `used` becomes 6 + the mark's `shown` and `rows` stays 1, so a mark from before the flat switch cannot cut into the flat head |

An aligned line (today's `closetool` profit and loss row: the label padded to column 35, a figure right-aligned in 10
columns after it), the whole view code of a row:

```c
static void close_view_pnl_line(rows *builder, const close_view_line *line) {
    rows_begin(builder, CLOSE_SHAPE_LINE);
    rows_text(builder, CLOSE_KEY_LABEL, line->label);
    rows_pad_to(builder, 35);
    rows_cents_right(builder, CLOSE_KEY_AMOUNT, line->cents, rows_column(builder) + 10);
    rows_literal(builder, "\n");
}
```

With an `end` relative to `rows_column` a figure wider than its field pushes the next one right, as today's
`closetool_put_column` does; a fixed `end` (`45`) aligns to an absolute column instead.

A budget loop (today's `list_reservations`: stop before 24,000 - 200 rendered bytes, then the "more" line):

```c
static void resv_view_fill_list(rows *builder, const void *subject) {
    const resv_view_list *list = subject;
    uint32_t index = list->offset;
    for (; index < list->count; index++) {
        rows mark = *builder;
        resv_view_line(builder, &list->items[index]);
        if (rows_shown(builder) > RESV_VIEW_BUDGET - 200) {
            rows_restore(builder, &mark);
            break;
        }
    }
    resv_view_more(builder, list, index);
}
```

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

`rows_prepare` runs `fill` on a counting builder (capacity 2^32 - 1, so it measures every reply in full) and sets
the fixed part: `conn`, `is_error` (0 or 1), `rows`, `bytes`, `overflow` 0, and returns the byte count. `rows_fill`
runs the counting pass again to learn the form, then runs `fill` on a builder over the reserved tail with exactly that
capacity. `fill` must be deterministic over its subject (a view is pure, so it is). Nothing is allocated; the builder
is 32 bytes on the stack.

### The flat form

A row costs 3 tail bytes and renders nothing; a literal costs 3 bytes over its text, a text or a spaced text 4, a
number 10 for at least 1 rendered byte. The worst rows form of a 32,767-byte text is 32,767 one-digit numbers:
327,670 tail bytes, five times the tail. So the builder applies a rule itself. When the measured rows are above
`ROWS_TAIL_MAX` but `shown` is at most 32,767 (today's limit: a text buffer of 32,768 holds 32,767 bytes), the reply
is written **flat**: `rows_prepare` returns 6 + `shown` with `rows` 1; `rows_fill` writes one row of shape 0 and one
literal of `shown` bytes, sets `flat`, and every cell then writes its rendered bytes into that literal (digits, spaces
for a pad, spaces for the control bytes of a spaced text, the masked bytes of a masked text). The tail is at most 32,773 bytes and renders the same text.
Keys and shapes are lost in a flat reply; the text renderer ignores them anyway. `rows_begin` writes nothing in a flat
builder. Only a reply above 32,767 rendered bytes and above `ROWS_TAIL_MAX` tail bytes is flagged `overflow`.

| Case | `rows_prepare` | `rows_fill` |
|---|---|---|
| rows of `n` bytes, `n <= 65,488` | returns `n`; `bytes` `n`, `rows` the rows begun, `overflow` 0 | writes exactly `n` bytes into the tail |
| rows above 65,488 bytes, text of `s <= 32,767` bytes | returns `6 + s`; `bytes` `6 + s`, `rows` 1, `overflow` 0 | writes the flat form |
| rows above 65,488 bytes and text above 32,767 bytes (J15) | returns 0; `overflow` 1, `bytes` 0, `rows` 0 | not called (no tail) |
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
A view needs no helper of its own for widths: the four layouts of the tests are written with the calls above.

| Layout (test) | Lines of view code | With T541's width helper |
|---|---|---|
| section 5.3, the `people` replies (`rows_people_test.c`) | 64 | 64 (needed none) |
| today's `resvtool` booking reply (`rows_resv_test.c`) | 102 | 111 (its own control-byte splitter) |
| today's `closetool` profit and loss table (`rows_table_test.c`) | 107 | 127 + 36 of `tests/pen.c` |
| today's `list_reservations` page cut at its budget (`rows_budget_test.c`) | 108 | 108 + 36 of `tests/pen.c` |

Lines are the view's functions, from signature to closing brace; fixtures, oracles and tests are not counted.

## Tests

| File | Proves |
|---|---|
| `rows_wire_test.c` | every item's bytes, the implicit row, a whole reply's tail pinned byte for byte |
| `rows_align_test.c` | `shown` and `column` for every cell kind; `rows_pad_to` and the right-aligned calls at, before and past their column, at the largest and smallest values; the longest pad; a line undone in both passes; what restore keeps |
| `rows_flat_test.c` | 32,767 one-digit cells written flat in 32,773 bytes, 32,768 overflow, 65,488 bytes stay cells, every cell kind inside a flat literal, a budget loop in a flat reply, a mark from before the flat switch |
| `rows_spaced_test.c` | tag 7 against today's `resvtool_put_value` over all 256 byte values, its wire form, its limits, cuts inside it |
| `rows_masked_test.c` | tag 8 against `postool`, `caltool` and `shifttool` over all 256 byte values (tables, see above), its wire form and cost, `shown` and `column`, alignment after it, a flat reply, the rule refused at build time and rendered `ROWS_MALFORMED` for 0, 3, 4, 127, 128, 255, cuts inside it, restore across it |
| `rows_build_test.c` | counting writes nothing, exact fit, all-or-nothing and sticky overflow, the 65,535-byte cell, NULL handling, the row counter |
| `rows_reply_test.c` | the fixed part; exactly 65,488 bytes passes, one more is the overflow flag with no tail; measure equals fill to the byte with guard bytes on both sides; a fill that disagrees zeroes the tail |
| `rows_render_test.c` | each cell kind's text at its edges, order, shapes and keys ignored, the 32,768 cap against today's buffer and a wider one, appending, NULL and overflowed buffers |
| `rows_malformed_test.c` | every cut inside an item, unknown tags, lengths past the end (exact-size arrays, so the sanitizers see any read past them), a cell first, a tail above the maximum |
| `rows_people_test.c` | section 5.3: every reply text of the `people` view |
| `rows_resv_test.c` | section 5.4: the `book` failure texts with the view's `\n`, and the whole booking reply of today's `resvtool` test, with control bytes in its values |
| `rows_table_test.c` | the profit and loss table of today's `closetool` test, both columns and one, a figure wider than its field |
| `rows_budget_test.c` | two crowded nights cut at the budget page by page, equal to today's algorithm written with `core_buf_t` on 192,452 bytes of text |
| `rows_render_fuzz.c` | `rows_render` over arbitrary tails, and over arbitrary bytes wrapped as a spaced text, as a masked text with every rule byte and as a flat literal: a defined result, nothing written unless rendered, the same result twice, a small buffer agrees, wrapped bytes render as the model says |
| `rows_model_fuzz.c` | rows built from generated cells (all kinds, pads, right-aligned numbers, marks and restores, masked texts, runs of small cells that force the flat form) through `rows_prepare` and `rows_fill` with guard bytes, rendered and compared with a model formatted by `snprintf` |

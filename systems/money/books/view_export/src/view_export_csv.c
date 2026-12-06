#include <string.h>

#include "systems/money/books/view_export/src/view_export_glue.h"

static const char view_export_separators[] = ";;;;;;;;;;;;;;;;";

void view_export_csv_start(view_export_csv *csv, rows *builder, const view_export_inputs *reads, int32_t month) {
    memset(csv, 0, sizeof *csv);
    csv->builder = builder;
    csv->reads = reads;
    csv->month = month;
}

void view_export_csv_head(view_export_csv *csv, const char *names) {
    rows_begin(csv->builder, VIEW_EXPORT_SHAPE_LINE);
    rows_literal(csv->builder, names);
    rows_literal(csv->builder, "\n");
}

void view_export_csv_begin(view_export_csv *csv) {
    if (csv->builder == NULL) return;
    csv->mark = *csv->builder;
    rows_begin(csv->builder, VIEW_EXPORT_SHAPE_LINE);
}

void view_export_csv_end(view_export_csv *csv) {
    uint32_t index = csv->index++;
    csv->rows_done++;
    if (csv->builder == NULL) return;
    rows_literal(csv->builder, "\n");
    if (index < csv->offset) {
        rows_restore(csv->builder, &csv->mark);
        return;
    }
    if (csv->not_shown > 0u || rows_shown(csv->builder) > VIEW_EXPORT_TEXT_BUDGET - VIEW_EXPORT_NOT_SHOWN_RESERVE) {
        rows_restore(csv->builder, &csv->mark);
        csv->not_shown++;
        return;
    }
    csv->shown++;
}

void view_export_csv_finish(const view_export_csv *csv) {
    if (csv->not_shown == 0u) return;
    rows_begin(csv->builder, VIEW_EXPORT_SHAPE_LINE);
    rows_unsigned(csv->builder, VIEW_EXPORT_KEY_NUMBER, csv->not_shown);
    rows_literal(csv->builder, " more rows not shown; call again with offset ");
    rows_unsigned(csv->builder, VIEW_EXPORT_KEY_NUMBER, (uint64_t)csv->offset + csv->shown);
    rows_literal(csv->builder, ".\n");
}

static bool view_export_needs_quotes(core_str_t value) {
    for (size_t place = 0; place < value.len; place++) {
        char byte = value.ptr[place];
        if (byte == ';' || byte == '"' || byte == '\n' || byte == '\r') return true;
    }
    return false;
}

void view_export_csv_text(view_export_csv *csv, core_str_t value) {
    size_t start = 0;
    if (!view_export_needs_quotes(value)) {
        rows_text(csv->builder, VIEW_EXPORT_KEY_TEXT, value);
        return;
    }
    rows_literal(csv->builder, "\"");
    for (size_t place = 0; place < value.len; place++) {
        if (value.ptr[place] != '"') continue;
        rows_text(csv->builder, VIEW_EXPORT_KEY_TEXT, (core_str_t){value.ptr + start, place + 1u - start});
        rows_literal(csv->builder, "\"");
        start = place + 1u;
    }
    rows_text(csv->builder, VIEW_EXPORT_KEY_TEXT, (core_str_t){value.ptr + start, value.len - start});
    rows_literal(csv->builder, "\"");
}

void view_export_csv_word(view_export_csv *csv, const char *value) {
    view_export_csv_text(csv, core_str_from_cstr(value));
}

void view_export_csv_literal(view_export_csv *csv, const char *value) {
    rows_literal(csv->builder, value);
}

void view_export_csv_amount(view_export_csv *csv, int64_t cents) {
    rows_cents(csv->builder, VIEW_EXPORT_KEY_AMOUNT, cents);
}

void view_export_csv_number(view_export_csv *csv, uint64_t value) {
    rows_unsigned(csv->builder, VIEW_EXPORT_KEY_NUMBER, value);
}

void view_export_csv_date(view_export_csv *csv, int32_t day) {
    if (day != 0) words_put_date(csv->builder, VIEW_EXPORT_KEY_DATE, day);
}

void view_export_csv_next(view_export_csv *csv) {
    rows_literal(csv->builder, ";");
}

void view_export_csv_empty(view_export_csv *csv, size_t count) {
    size_t most = sizeof view_export_separators - 1u;
    rows_text(csv->builder, VIEW_EXPORT_KEY_TEXT, (core_str_t){view_export_separators, count < most ? count : most});
}

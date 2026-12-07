#include <string.h>

#include "systems/money/books/view_export/tests/view_export_model.h"

static char counting_bytes[MODEL_TEXT_BYTES];

void model_csv_start(model_csv *csv, model_text *out, const model_state *state, int32_t month) {
    memset(csv, 0, sizeof *csv);
    csv->out = out;
    csv->state = state;
    csv->month = month;
}

void model_csv_head(model_csv *csv, const char *names) {
    view_export_model_put(csv->out, names);
    view_export_model_put(csv->out, "\n");
}

void model_csv_begin(model_csv *csv) {
    csv->mark = csv->out->used;
}

void model_csv_end(model_csv *csv) {
    uint32_t index = csv->index++;
    csv->rows_done++;
    view_export_model_put(csv->out, "\n");
    if (!csv->paging || index < csv->offset) {
        csv->out->used = csv->mark;
        return;
    }
    if (csv->not_shown > 0u || csv->out->used > VIEW_EXPORT_TEXT_BUDGET - VIEW_EXPORT_NOT_SHOWN_RESERVE) {
        csv->out->used = csv->mark;
        csv->not_shown++;
        return;
    }
    csv->shown++;
}

void model_csv_finish(model_csv *csv) {
    if (csv->not_shown == 0u) return;
    model_put_number(csv->out, csv->not_shown);
    view_export_model_put(csv->out, " more rows not shown; call again with offset ");
    model_put_number(csv->out, (uint64_t)csv->offset + csv->shown);
    view_export_model_put(csv->out, ".\n");
}

static bool needs_quotes(core_str_t value) {
    for (size_t place = 0; place < value.len; place++) {
        char byte = value.ptr[place];
        if (byte == ';' || byte == '"' || byte == '\n' || byte == '\r') return true;
    }
    return false;
}

void model_csv_quoted(model_csv *csv, core_str_t value) {
    if (value.ptr == NULL || !needs_quotes(value)) {
        model_put_str(csv->out, value);
        return;
    }
    view_export_model_put(csv->out, "\"");
    for (size_t place = 0; place < value.len; place++) {
        model_put_str(csv->out, (core_str_t){value.ptr + place, 1});
        if (value.ptr[place] == '"') view_export_model_put(csv->out, "\"");
    }
    view_export_model_put(csv->out, "\"");
}

void model_csv_date(model_csv *csv, int32_t day) {
    if (day != 0) model_put_day(csv->out, day);
}

void model_csv_cents(model_csv *csv, int64_t cents) {
    view_export_model_put_cents(csv->out, cents);
}

void model_csv_number(model_csv *csv, uint64_t value) {
    model_put_number(csv->out, value);
}

void model_csv_next(model_csv *csv) {
    view_export_model_put(csv->out, ";");
}

void model_csv_empty(model_csv *csv, size_t count) {
    for (size_t place = 0; place < count; place++) model_csv_next(csv);
}

model_csv view_export_model_counted(const model_state *state, int32_t month, model_part part) {
    model_text out = {.text = counting_bytes, .cap = MODEL_TEXT_BYTES};
    model_csv csv;
    model_csv_start(&csv, &out, state, month);
    part(&csv);
    csv.out = NULL;
    return csv;
}

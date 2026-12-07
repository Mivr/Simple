#include <stdio.h>
#include <string.h>

#include "systems/money/books/ask_lines/tests/ask_lines_model.h"

enum {
    LINE_BOOKED = 0, LINE_AMOUNT, LINE_REF, LINE_SEQ, LINE_VALUE, LINE_BALANCE, LINE_KIND, LINE_ROWS, LINE_NIGHT,
    LINE_NAME, LINE_REFERENCE, LINE_PARTY
};
enum { BATCH_ACCOUNT = 0, BATCH_STATEMENT, BATCH_LINES, BATCH_SLOTS, MODEL_NEAR_DAYS = 7, MODEL_PREFIX_BYTES = 16 };

static books_line_put model_lines[MODEL_LINES];

static bool model_near(int32_t day, int32_t booked) {
    int32_t apart = day > booked ? day - booked : booked - day;
    return apart <= MODEL_NEAR_DAYS;
}

static void model_line_fit(model_run *run, const model_pick *const *picks) {
    bool has_value = ask_lines_model_given(picks[LINE_VALUE]), has_night = ask_lines_model_given(picks[LINE_NIGHT]);
    int32_t booked = model_day(picks[LINE_BOOKED]->text);
    if (has_value && has_night) ask_lines_model_fail(run, "night: give either value_date or night.");
    if (picks[LINE_ROWS]->number > 1 && !has_night) ask_lines_model_fail(run, "night: required when rows is above 1.");
    if (has_value && !model_near(model_day(picks[LINE_VALUE]->text), booked)) {
        ask_lines_model_fail(run, "value_date: give a day at most 7 days from booked_date.");
    }
    if (has_night && !model_near(model_day(picks[LINE_NIGHT]->text), booked)) {
        ask_lines_model_fail(run, "night: give a day at most 7 days from booked_date.");
    }
}

static void model_line_text(const model_pick *pick, char *room, uint8_t *length) {
    if (!ask_lines_model_given(pick)) return;
    *length = (uint8_t)strlen(pick->text);
    memcpy(room, pick->text, *length);
}

static void model_line_days(const model_pick *const *picks, books_line_put *line) {
    int32_t value = model_day(picks[LINE_VALUE]->text);
    line->booked_day = model_day(picks[LINE_BOOKED]->text);
    if (ask_lines_model_given(picks[LINE_NIGHT])) {
        line->flags |= BOOKS_LINE_AGGREGATE;
        line->value_day = model_day(picks[LINE_NIGHT]->text);
        return;
    }
    if (ask_lines_model_given(picks[LINE_VALUE]) && value != line->booked_day) line->value_day = value;
}

static void model_line_put(const model_pick *const *picks, books_line_put *line) {
    memset(line, 0, sizeof *line);
    model_line_days(picks, line);
    line->amount_cents = picks[LINE_AMOUNT]->number;
    model_hex(picks[LINE_REF]->text, line->bank_ref, BOOKS_REF_BYTES);
    line->seq = (uint16_t)picks[LINE_SEQ]->number;
    line->balance_cents = picks[LINE_BALANCE]->number;
    line->kind = (uint8_t)picks[LINE_KIND]->number;
    line->rows = (uint16_t)picks[LINE_ROWS]->number;
    model_line_text(picks[LINE_NAME], line->name, &line->name_len);
    model_line_text(picks[LINE_REFERENCE], line->reference, &line->reference_len);
    model_line_text(picks[LINE_PARTY], line->party_account, &line->party_account_len);
}

static void model_read_lines(model_run *run) {
    char prefix[MODEL_PREFIX_BYTES];
    for (uint8_t line = 0; line < run->call->line_count && !run->failed; line++) {
        const model_pick *const *picks = run->call->line[line];
        (void)snprintf(prefix, sizeof prefix, "lines[%u].", (unsigned)line);
        run->naming = prefix;
        if (model_walk(run, picks, 0, MODEL_SLOTS)) model_line_fit(run, picks);
        if (!run->failed) model_line_put(picks, &model_lines[line]);
    }
    run->naming = "";
}

void model_lines_batch(model_run *run, model_expect *want) {
    const model_pick *const *top = run->call->top;
    books_submit_lines batch;
    int64_t account = top[BATCH_ACCOUNT]->number;
    if (model_walk(run, top, 0, BATCH_LINES) && account != 0 && account != 1) {
        ask_lines_model_fail(run, "account: statement 1 belongs to pay-old.");
    }
    if (model_walk(run, top, BATCH_LINES, BATCH_SLOTS)) model_read_lines(run);
    if (run->failed) {
        model_refused(run, want);
        return;
    }
    memset(&batch, 0, sizeof batch);
    batch.call = *run->prefix;
    batch.statement = 1;
    batch.account = (uint8_t)account;
    batch.line_count = run->call->line_count;
    ask_lines_model_put(want, BOOKS_SUBMIT_LINES, &batch, sizeof batch);
    ask_lines_model_append(want, model_lines, run->call->line_count * sizeof model_lines[0]);
}

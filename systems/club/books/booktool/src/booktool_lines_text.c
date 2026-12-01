#include "systems/club/books/booktool/src/booktool_lines.h"

static const char *const text_names[] = {"", "name", "reference", "party account"};

static const booktool_noun_t line_noun = {"line", "lines"};

typedef struct {
    size_t recorded;
    size_t held;
    size_t refused;
} booktool_tally_t;

static booktool_tally_t tally(const booktool_ctx_t *ctx, const booktool_batch_t *batch) {
    booktool_tally_t counts = {0, 0, 0};
    size_t position;
    for (position = 0; position < batch->n_lines; position++) {
        uint8_t outcome = booktool_mark(ctx, position).outcome;
        if (outcome == BOOKTOOL_LINE_RECORDED) counts.recorded++;
        if (outcome == BOOKTOOL_LINE_HELD) counts.held++;
        if (outcome == BOOKTOOL_LINE_REFUSED) counts.refused++;
    }
    return counts;
}

static void put_result_words(core_buf_t *text, const booktool_run_t *run, const booktool_refusal_t *refusal) {
    if (refusal->reason != 0) {
        booktool_put_words(text, run, refusal);
        return;
    }
    booktool_put(text, "could not be recorded");
}

static void put_refused(core_buf_t *text, const booktool_run_t *run, size_t position, const bankbook_line_t *line,
                        booktool_line_mark_t mark) {
    const bankbook_account_t *account = bankbook_account(run->book, line->account);
    booktool_refusal_t refusal = {BOOKTOOL_OBJECT_LINE, mark.reason, line->account, line->statement,
                                  line->booked_day};
    booktool_put(text, "- line ");
    core_buf_put_u64(text, position);
    booktool_put(text, " (");
    booktool_put_date(text, line->booked_day);
    core_buf_put_char(text, ' ');
    booktool_put_money(text, line->amount_cents, account == NULL ? BOOKTOOL_CURRENCY_EUR : account->currency);
    booktool_put(text, "): ");
    put_result_words(text, run, &refusal);
    core_buf_put_char(text, '\n');
}

static void put_stopped(core_buf_t *text, const booktool_run_t *run, size_t position, const bankbook_line_t *line,
                        booktool_line_mark_t mark) {
    booktool_refusal_t refusal = {BOOKTOOL_OBJECT_TEXT, mark.stopped_reason, line->account, line->statement, 0};
    booktool_put(text, "- line ");
    core_buf_put_u64(text, position);
    booktool_put(text, ": its ");
    booktool_put(text, text_names[mark.stopped_field]);
    booktool_put(text, " was not recorded completely (");
    put_result_words(text, run, &refusal);
    booktool_put_line(text, ").");
}

static void put_complete(core_buf_t *text, const bankbook_statement_t *held, uint32_t lines, int64_t sum,
                         uint16_t currency) {
    booktool_put(text, " is complete: ");
    booktool_put_count(text, lines, line_noun);
    booktool_put(text, ", ");
    booktool_put_sum(text, sum, currency);
    booktool_put(text, " from ");
    booktool_put_money(text, held->opening_cents, currency);
    booktool_put(text, " to ");
    booktool_put_money(text, held->closing_cents, currency);
    booktool_put_line(text, ".");
}

static void put_incomplete(core_buf_t *text, const bankbook_statement_t *held, uint32_t lines, int64_t sum,
                           uint16_t currency) {
    booktool_put(text, " is not complete yet: ");
    core_buf_put_u64(text, lines);
    booktool_put(text, " of ");
    booktool_put_count(text, held->n_lines, line_noun);
    booktool_put(text, ", sum ");
    booktool_put_sum(text, sum, currency);
    booktool_put(text, ", expected ");
    booktool_put_sum(text, held->closing_cents - held->opening_cents, currency);
    booktool_put_line(text, ".");
}

static void put_completeness(core_buf_t *text, const booktool_run_t *run, uint16_t statement) {
    const bankbook_statement_t *held = bankbook_statement(run->book, statement);
    const bankbook_account_t *account = held == NULL ? NULL : bankbook_account(run->book, held->account);
    uint16_t currency = account == NULL ? BOOKTOOL_CURRENCY_EUR : account->currency;
    uint32_t lines = 0;
    int64_t sum = 0;
    if (held == NULL) return;
    booktool_put(text, "Statement ");
    core_buf_put_u64(text, statement);
    if (bankbook_statement_done(run->book, statement, &lines, &sum)) {
        put_complete(text, held, lines, sum, currency);
    } else {
        put_incomplete(text, held, lines, sum, currency);
    }
}

static void put_head(core_buf_t *text, const booktool_run_t *run, uint16_t statement, booktool_tally_t counts) {
    const bankbook_statement_t *held = bankbook_statement(run->book, statement);
    booktool_put(text, "Statement ");
    core_buf_put_u64(text, statement);
    booktool_put(text, " of ");
    booktool_put_label(text, run->book, held == NULL ? 0 : held->account);
    booktool_put(text, ": ");
    core_buf_put_u64(text, counts.recorded);
    booktool_put(text, " recorded, ");
    core_buf_put_u64(text, counts.held);
    booktool_put(text, " already held, ");
    core_buf_put_u64(text, counts.refused);
    booktool_put_line(text, " refused.");
}

bool booktool_put_batch(core_buf_t *text, const booktool_run_t *run, const booktool_batch_t *batch) {
    booktool_tally_t counts = tally(run->ctx, batch);
    size_t position;
    put_head(text, run, batch->statement, counts);
    for (position = 0; position < batch->n_lines; position++) {
        booktool_line_mark_t mark = booktool_mark(run->ctx, position);
        if (mark.outcome != BOOKTOOL_LINE_REFUSED) continue;
        put_refused(text, run, position, &run->ctx->submitted[position], mark);
    }
    for (position = 0; position < batch->n_lines; position++) {
        booktool_line_mark_t mark = booktool_mark(run->ctx, position);
        if (mark.stopped_field == 0) continue;
        put_stopped(text, run, position, &run->ctx->submitted[position], mark);
    }
    put_completeness(text, run, batch->statement);
    return counts.recorded + counts.held > 0 || counts.refused == 0;
}

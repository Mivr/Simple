#include <string.h>

#include "systems/club/books/booktool/src/booktool_lines.h"

static bool read_statement(const booktool_run_t *run, const json_value_t *args, booktool_batch_t *batch,
                           core_buf_t *text) {
    uint8_t account = 0;
    const bankbook_statement_t *held;
    if (booktool_arg_account(run, args, &account, text) == BOOKTOOL_ARG_BAD) return false;
    switch (booktool_arg_statement(run, args, &batch->statement, text)) {
    case BOOKTOOL_ARG_ABSENT: return booktool_required("statement_id", text);
    case BOOKTOOL_ARG_BAD: return false;
    default: break;
    }
    held = bankbook_statement(run->book, batch->statement);
    if (account == 0 || held->account == account) return true;
    booktool_put(text, "account: statement ");
    core_buf_put_u64(text, batch->statement);
    booktool_put(text, " belongs to ");
    booktool_put_label(text, run->book, held->account);
    return booktool_fail(text, ".");
}

static bool read_one(const json_value_t *item, size_t position, const bankbook_statement_t *held,
                     bankbook_line_t *line, core_buf_t *text) {
    booktool_line_reading_t reading;
    booktool_line_texts_t texts;
    memset(&reading, 0, sizeof reading);
    memset(line, 0, sizeof *line);
    memset(&texts, 0, sizeof texts);
    reading.index = position;
    line->statement = held->statement;
    line->account = held->account;
    return booktool_read_line(item, &reading, line, &texts, text);
}

static bool read_lines(const booktool_run_t *run, const json_value_t *lines, booktool_batch_t *batch,
                       core_buf_t *text) {
    const bankbook_statement_t *held = bankbook_statement(run->book, batch->statement);
    size_t position;
    if (lines == NULL) return booktool_required("lines", text);
    if (json_type(lines) != JSON_ARRAY || json_len(lines) == 0 || json_len(lines) > BOOKTOOL_SUBMIT_LINES_MAX) {
        return booktool_fail(text, "lines: give 1 to 50 lines.");
    }
    batch->n_lines = json_len(lines);
    for (position = 0; position < batch->n_lines; position++) {
        if (!read_one(json_at(lines, position), position, held, &run->ctx->submitted[position], text)) return false;
    }
    return true;
}

static bool read_batch(const booktool_run_t *run, const json_value_t *args, booktool_batch_t *batch,
                       core_buf_t *text) {
    static const char *const names[] = {"account", "statement_id", "lines"};
    if (!booktool_args_object(args, text)) return false;
    if (!booktool_args_known(args, "", names, sizeof names / sizeof names[0], text)) return false;
    return read_statement(run, args, batch, text) && read_lines(run, booktool_arg(args, "lines"), batch, text);
}

static uint8_t stop_reason(const booktool_result_t *stopped) {
    return stopped->outcome == BOOKTOOL_REFUSED ? stopped->reason : 0;
}

static void send_texts(booktool_ctx_t *ctx, const bankbook_line_t *fact, const json_value_t *item,
                       booktool_line_mark_t *mark) {
    booktool_line_reading_t reading;
    booktool_line_texts_t texts;
    bankbook_line_t shape = *fact;
    booktool_result_t stopped = {BOOKTOOL_ANSWERED, 0, 0};
    core_buf_t silent;
    uint8_t field;
    memset(&reading, 0, sizeof reading);
    memset(&texts, 0, sizeof texts);
    if (!core_buf_init(&silent, NULL, 0) || !booktool_line_texts(item, &reading, &shape, &texts, &silent)) return;
    for (field = BANKBOOK_TEXT_NAME; field <= BANKBOOK_TEXT_PARTY_ACCOUNT; field++) {
        core_str_t party = {texts.party_account, fact->party_account_len};
        core_str_t value = field == BANKBOOK_TEXT_NAME ? texts.name
                           : field == BANKBOOK_TEXT_REFERENCE ? texts.reference
                                                              : party;
        if (booktool_send_text(ctx, fact->line, field, value, &stopped)) continue;
        mark->stopped_field = field;
        mark->stopped_reason = stop_reason(&stopped);
        return;
    }
}

static booktool_line_mark_t submit_one(booktool_ctx_t *ctx, const bankbook_line_t *line, const json_value_t *item) {
    booktool_line_mark_t mark = {BOOKTOOL_LINE_REFUSED, 0, 0, 0};
    bankbook_line_t fact;
    booktool_result_t result = booktool_submit(ctx, BANKBOOK_PUT_LINE, line, sizeof *line, BANKBOOK_LINE_SET);
    if (result.outcome == BOOKTOOL_NO_FACT) mark.outcome = BOOKTOOL_LINE_HELD;
    if (result.outcome == BOOKTOOL_REFUSED) mark.reason = result.reason;
    if (result.outcome != BOOKTOOL_ANSWERED) return mark;
    if (!booktool_fact(ctx, &result, BANKBOOK_LINE_SET, &fact, sizeof fact)) return mark;
    mark.outcome = BOOKTOOL_LINE_RECORDED;
    send_texts(ctx, &fact, item, &mark);
    return mark;
}

booktool_line_mark_t booktool_mark(const booktool_ctx_t *ctx, size_t position) {
    booktool_line_mark_t mark;
    memcpy(&mark, &ctx->lines[position], sizeof mark);
    return mark;
}

bool booktool_submit_lines(booktool_run_t *run, const json_value_t *args, core_buf_t *text) {
    booktool_batch_t batch;
    const json_value_t *lines = booktool_arg(args, "lines");
    size_t position;
    memset(&batch, 0, sizeof batch);
    if (!read_batch(run, args, &batch, text)) return false;
    for (position = 0; position < batch.n_lines; position++) {
        booktool_line_mark_t mark = submit_one(run->ctx, &run->ctx->submitted[position], json_at(lines, position));
        memcpy(&run->ctx->lines[position], &mark, sizeof mark);
    }
    return booktool_put_batch(text, run, &batch);
}

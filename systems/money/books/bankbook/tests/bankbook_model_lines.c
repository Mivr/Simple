#include <string.h>

#include "systems/money/books/bankbook/tests/bankbook_model.h"

enum { KINDS = 15, FLAGS_ALL = 7, VALUE_DAYS = 7, MAX_TEXTS = 3 };

typedef struct line_case {
    model_book *book;
    const books_line_put *put;
    const model_texts *texts;
    uint8_t account;
    uint32_t known;
} line_case;

static bool within(int64_t value, int64_t limit) {
    return value <= limit && value >= -limit;
}

static bool shape_ok(const books_line_put *put) {
    bool aggregate = (put->flags & BOOKS_LINE_AGGREGATE) != 0u;
    if (put->kind >= KINDS || put->flags > FLAGS_ALL || put->rows == 0u || put->seq == 0u) return false;
    return put->rows == 1u || aggregate;
}

static uint8_t statement_problem(const model_book *book, uint16_t statement, const books_line_put *put) {
    const model_statement *held;
    if (statement == 0u || statement > book->n_statements) return BOOKS_BANKBOOK_REJECT_UNKNOWN;
    held = &book->statements[statement - 1u];
    if (held->void_reason != 0u) return BOOKS_BANKBOOK_REJECT_VOIDED;
    if (put->booked_day < held->from_day || put->booked_day > held->to_day) return BOOKS_BANKBOOK_REJECT_BAD_DATE;
    return BANKBOOK_VALID;
}

static bool value_day_ok(const books_line_put *put) {
    int64_t apart = (int64_t)put->value_day - put->booked_day;
    if (put->value_day == 0) return true;
    return model_day_ok(put->value_day) && apart <= VALUE_DAYS && apart >= -VALUE_DAYS;
}

static bool amounts_ok(const books_line_put *put) {
    if (put->amount_cents == 0 || !within(put->amount_cents, BOOKS_AMOUNT_MAX_CENTS)) return false;
    return put->balance_cents == BANKBOOK_NO_BALANCE || within(put->balance_cents, BANKBOOK_BALANCE_MAX_CENTS);
}

static bool lengths_agree(const model_line *held, const books_line_put *put) {
    uint8_t given[MAX_TEXTS] = {put->name_len, put->reference_len, put->party_account_len};
    for (uint32_t place = 0; place < MAX_TEXTS; place++) {
        if ((held->missing & (1u << place)) == 0u && held->lengths[place] != given[place]) return false;
    }
    return true;
}

static bool same_content(const model_line *held, const books_line_put *put) {
    return held->kind == put->kind && held->booked_day == put->booked_day && held->value_day == put->value_day &&
           held->amount_cents == put->amount_cents && held->balance_cents == put->balance_cents &&
           held->rows == put->rows && held->flags == put->flags && put->subtype == 0u && lengths_agree(held, put);
}

static uint32_t known_line(const model_book *book, uint8_t account, const books_line_put *put) {
    bool aggregate = (put->flags & BOOKS_LINE_AGGREGATE) != 0u;
    for (uint32_t index = 0; index < book->n_lines; index++) {
        const model_line *line = &book->lines[index];
        if (line->account != account || ((line->flags & BOOKS_LINE_AGGREGATE) != 0u) != aggregate) continue;
        if (memcmp(line->bank_ref, put->bank_ref, BOOKS_REF_BYTES) == 0) return index + 1u;
    }
    return 0;
}

static uint8_t later_problem(line_case *item) {
    const books_line_put *put = item->put;
    uint32_t declared = (uint32_t)put->name_len + put->reference_len + put->party_account_len;
    if (!bankbook_model_active(&item->book->accounts[item->account - 1u], put->booked_day)) {
        return BOOKS_BANKBOOK_REJECT_NOT_ACTIVE;
    }
    item->known = known_line(item->book, item->account, put);
    if (item->known != 0u) {
        return same_content(&item->book->lines[item->known - 1u], put) ? BENCH_NOTHING : BOOKS_BANKBOOK_REJECT_CHANGED;
    }
    if (model_month_closed(item->book, put->booked_day)) return BOOKS_BANKBOOK_REJECT_CLOSED;
    if (item->book->n_lines >= MODEL_LINES) return BOOKS_BANKBOOK_REJECT_FULL;
    return BANKBOOK_POOL_BYTES - item->book->pool_used < declared ? BOOKS_BANKBOOK_REJECT_TEXTS_FULL : BANKBOOK_VALID;
}

static uint8_t line_problem(line_case *item, uint16_t statement) {
    uint8_t problem;
    if (!shape_ok(item->put)) return BOOKS_BANKBOOK_REJECT_BAD_FIELD;
    problem = statement_problem(item->book, statement, item->put);
    if (problem != BANKBOOK_VALID) return problem;
    if (!value_day_ok(item->put)) return BOOKS_BANKBOOK_REJECT_BAD_DATE;
    if (!amounts_ok(item->put)) return BOOKS_BANKBOOK_REJECT_BAD_AMOUNT;
    return later_problem(item);
}

static void keep_texts(model_line *line, const model_texts *texts, books_line_result *result) {
    for (uint32_t place = 0; place < MAX_TEXTS; place++) {
        uint8_t kind = result->stopped_field != 0u ? MODEL_TEXT_SKIPPED : texts->classes[place];
        line->lengths[place] = texts->lengths[place];
        if (texts->lengths[place] == 0u || kind == MODEL_TEXT_VALID) continue;
        if (kind == MODEL_TEXT_STOPPED) {
            result->stopped_field = (uint8_t)(place + 1u);
            result->stopped_reason = BOOKS_BANKBOOK_REJECT_BAD_FIELD;
        }
        line->lengths[place] = 0;
        line->missing |= (uint8_t)(1u << place);
    }
}

static void record_line(line_case *item, uint16_t statement, books_line_result *result) {
    const books_line_put *put = item->put;
    model_line *line = &item->book->lines[item->book->n_lines];
    memset(line, 0, sizeof *line);
    *line = (model_line){.statement = statement, .account = item->account, .kind = put->kind, .flags = put->flags,
                         .rows = put->rows, .booked_day = put->booked_day, .value_day = put->value_day,
                         .amount_cents = put->amount_cents, .balance_cents = put->balance_cents};
    memcpy(line->bank_ref, put->bank_ref, BOOKS_REF_BYTES);
    keep_texts(line, item->texts, result);
    item->book->pool_used += (uint32_t)line->lengths[0] + line->lengths[1] + line->lengths[2];
    item->book->n_lines++;
    result->outcome = BOOKS_LINE_RECORDED;
    result->line = item->book->n_lines;
    if (result->stopped_field != 0u) item->book->n_rejected++;
}

static void one_line(line_case *item, uint16_t statement, books_line_result *result) {
    uint8_t problem = line_problem(item, statement);
    memset(result, 0, sizeof *result);
    result->amount_cents = item->put->amount_cents;
    result->booked_day = item->put->booked_day;
    if (problem == BENCH_NOTHING) {
        result->outcome = BOOKS_LINE_HELD;
        result->line = item->known;
    } else if (problem != BANKBOOK_VALID) {
        result->outcome = BOOKS_LINE_REFUSED;
        result->reason = problem;
        item->book->n_rejected++;
    } else {
        record_line(item, statement, result);
    }
}

uint8_t model_put_lines(model_book *book, const model_batch *batch, books_line_result *results) {
    uint32_t refused = 0, made = book->n_lines;
    line_case item = {.book = book, .account = 1};
    if (batch->statement == 0u || batch->count == 0u || batch->count > MODEL_BATCH) return BENCH_NOTHING;
    if (batch->statement <= book->n_statements) item.account = book->statements[batch->statement - 1u].account;
    for (uint32_t index = 0; index < batch->count; index++) {
        item.put = &batch->lines[index];
        item.texts = &batch->texts[index];
        one_line(&item, batch->statement, &results[index]);
        if (results[index].outcome == BOOKS_LINE_REFUSED) refused++;
    }
    if (refused == batch->count) return BOOKS_OUTCOME_REFUSED;
    return book->n_lines > made ? BOOKS_OUTCOME_DONE : BOOKS_OUTCOME_UNCHANGED;
}

static uint8_t held_void_problem(const model_book *book, bool line, uint32_t target) {
    const model_statement *statement;
    if (line) {
        const model_line *held = &book->lines[target - 1u];
        if (held->void_reason != 0u) return BOOKS_BANKBOOK_REJECT_VOIDED;
        return model_month_closed(book, held->booked_day) ? BOOKS_BANKBOOK_REJECT_CLOSED : BANKBOOK_VALID;
    }
    statement = &book->statements[target - 1u];
    if (statement->void_reason != 0u) return BOOKS_BANKBOOK_REJECT_VOIDED;
    if (model_closed_in(book, statement->from_day, statement->to_day) != 0) return BOOKS_BANKBOOK_REJECT_CLOSED;
    return BANKBOOK_VALID;
}

static uint8_t void_problem(const model_book *book, uint8_t what, uint32_t target, uint8_t reason) {
    bool line = what == BOOKS_VOID_LINE;
    if ((!line && what != BOOKS_VOID_STATEMENT) || reason < BOOKS_VOID_DUPLICATE || reason > BOOKS_VOID_OTHER) {
        return BOOKS_BANKBOOK_REJECT_BAD_FIELD;
    }
    if (target == 0u || target > (line ? book->n_lines : book->n_statements)) return BOOKS_BANKBOOK_REJECT_UNKNOWN;
    return held_void_problem(book, line, target);
}

uint8_t bankbook_model_void(model_book *book, uint8_t what, uint32_t target, uint8_t reason) {
    uint8_t problem = void_problem(book, what, target, reason);
    if (problem != BANKBOOK_VALID) return problem;
    if (what == BOOKS_VOID_LINE) {
        book->lines[target - 1u].void_reason = reason;
        return BANKBOOK_VALID;
    }
    book->statements[target - 1u].void_reason = reason;
    for (uint32_t index = 0; index < book->n_lines; index++) {
        model_line *line = &book->lines[index];
        if (line->statement == target && line->void_reason == 0u) line->void_reason = reason;
    }
    return BANKBOOK_VALID;
}

void model_store_account(model_book *book, const model_account *account) {
    if (book->n_accounts < BOOKS_ACCOUNTS_MAX) book->accounts[book->n_accounts++] = *account;
}

void model_store_statement(model_book *book, const model_statement *statement) {
    if (book->n_statements < MODEL_STATEMENTS) book->statements[book->n_statements++] = *statement;
}

void model_store_line(model_book *book, const model_line *line) {
    if (book->n_lines < MODEL_LINES) book->lines[book->n_lines++] = *line;
}

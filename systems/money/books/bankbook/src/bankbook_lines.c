#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/bankbook/src/bankbook_glue.h"

typedef struct bankbook_lines_run {
    const bankbook_reply *reply;
    bankbook_batch *batch;
    uint16_t statement;
    uint8_t account;
} bankbook_lines_run;

static const uint8_t bankbook_missing_bits[BANKBOOK_TEXTS] = {BOOKS_MISSING_NAME, BOOKS_MISSING_REFERENCE,
                                                              BOOKS_MISSING_PARTY_ACCOUNT};

static uint8_t *bankbook_length_of(books_bankbook_line_set *line, uint32_t place) {
    if (place == 0u) return &line->name_len;
    return place == 1u ? &line->reference_len : &line->party_account_len;
}

static void bankbook_keep_texts(books_bankbook_line_set *line, ev_bytes *texts, books_line_result *result) {
    for (uint32_t place = 0; place < BANKBOOK_TEXTS; place++) {
        uint8_t problem = BANKBOOK_SKIPPED;
        if (texts[place].len == 0u) continue;
        if (result->stopped_field == 0u) problem = bankbook_text_problem((uint8_t)(place + 1u), texts[place]);
        if (problem == BANKBOOK_VALID) continue;
        if (problem == BOOKS_BANKBOOK_REJECT_BAD_FIELD) {
            result->stopped_field = (uint8_t)(place + 1u);
            result->stopped_reason = problem;
        }
        *bankbook_length_of(line, place) = 0;
        line->text_missing |= bankbook_missing_bits[place];
        texts[place].len = 0;
    }
}

static uint32_t bankbook_copy_texts(unsigned char *tail, const ev_bytes *texts) {
    uint32_t written = 0;
    for (uint32_t place = 0; place < BANKBOOK_TEXTS; place++) {
        if (texts[place].len > 0u) memcpy(tail + written, texts[place].bytes, texts[place].len);
        written += texts[place].len;
    }
    return written;
}

static bool bankbook_record_line(const bankbook_lines_run *run, books_bankbook_line_set *line, ev_bytes *texts,
                                 books_line_result *result) {
    books_bankbook_rejected rejected = {.subject = line->line, .request = BOOKS_REQUEST_SUBMIT_LINES};
    uint32_t written;
    unsigned char *tail;
    bankbook_keep_texts(line, texts, result);
    tail = bankbook_emit_line_set(run->reply->out, line, bankbook_texts_of(line));
    if (tail == NULL) return false;
    written = bankbook_copy_texts(tail, texts);
    ev_commit(run->reply->out);
    run->batch->made[run->batch->made_count++] = *line;
    run->batch->made_bytes += written;
    result->outcome = BOOKS_LINE_RECORDED;
    result->line = line->line;
    if (result->stopped_field == 0u) return true;
    rejected.reason = result->stopped_reason;
    rejected.field = result->stopped_field;
    return bankbook_refuse(run->reply, &rejected);
}

static uint8_t bankbook_judge_line(const bankbook_lines_run *run, books_bankbook_line_set *line, ev_bytes *texts,
                                   uint32_t *held) {
    const books_line_put *put = &run->batch->put;
    bankbook_texts_of_put(put, line, texts);
    bankbook_candidate candidate = {.line = line, .batch = run->batch, .declared = bankbook_texts_of(line)};
    if (!bankbook_all_zero(put->reserved, sizeof put->reserved) ||
        !bankbook_all_zero(put->reserved2, sizeof put->reserved2)) {
        return BOOKS_BANKBOOK_REJECT_BAD_FIELD;
    }
    return bankbook_line_standing(run->reply->book, &candidate, held);
}

static bool bankbook_line_refused(const bankbook_lines_run *run, const books_bankbook_line_set *line,
                                  books_line_result *result, uint8_t problem) {
    books_bankbook_rejected rejected = {.day = line->booked_day, .request = BOOKS_REQUEST_SUBMIT_LINES,
                                        .reason = problem};
    result->outcome = BOOKS_LINE_REFUSED;
    result->reason = problem;
    return bankbook_refuse(run->reply, &rejected);
}

static bool bankbook_one_line(const bankbook_lines_run *run, books_line_result *result) {
    books_bankbook_line_set line = {.statement = run->statement, .account = run->account};
    ev_bytes texts[BANKBOOK_TEXTS];
    uint32_t held = 0;
    uint8_t problem = bankbook_judge_line(run, &line, texts, &held);
    result->amount_cents = line.amount_cents;
    result->booked_day = line.booked_day;
    if (problem == BANKBOOK_NOTHING) {
        result->outcome = BOOKS_LINE_HELD;
        result->line = held;
        return true;
    }
    if (problem != BANKBOOK_VALID) return bankbook_line_refused(run, &line, result, problem);
    line.line = bankbook_lines_used(run->reply->book) + run->batch->made_count + 1u;
    return bankbook_record_line(run, &line, texts, result);
}

static uint8_t bankbook_batch_outcome(const bankbook_batch *batch, uint32_t count) {
    uint32_t refused = 0;
    for (uint32_t place = 0; place < count; place++) {
        if (batch->results[place].outcome == BOOKS_LINE_REFUSED) refused++;
    }
    if (refused == count) return BOOKS_OUTCOME_REFUSED;
    return batch->made_count > 0u ? BOOKS_OUTCOME_DONE : BOOKS_OUTCOME_UNCHANGED;
}

static void bankbook_batch_answer(const bankbook_lines_run *run, const books_submit_lines *request) {
    books_answered_batch answered = {.call = request->call, .statement = request->statement,
                                     .account = request->account, .line_count = request->line_count};
    uint32_t bytes = (uint32_t)request->line_count * sizeof(books_line_result);
    unsigned char *tail;
    answered.outcome = bankbook_batch_outcome(run->batch, request->line_count);
    tail = bankbook_emit_answered_batch(run->reply->out, &answered, bytes);
    if (tail == NULL) return;
    memcpy(tail, run->batch->results, bytes);
    ev_commit(run->reply->out);
}

static bool bankbook_batch_holds(const books_submit_lines *request, ev_bytes records) {
    if (!bankbook_call_holds(&request->call) || request->account > BOOKS_ACCOUNTS_MAX) return false;
    if (request->statement == 0u || request->statement > BOOKS_STATEMENTS_MAX) return false;
    if (request->line_count == 0u || request->line_count > BOOKS_SUBMIT_LINES_MAX) return false;
    return records.bytes != NULL && records.len == (uint32_t)request->line_count * sizeof(books_line_put);
}

static void bankbook_run_lines(bankbook_lines_run *run, const books_submit_lines *request, ev_bytes records) {
    const books_bankbook_statement_set *held = bankbook_statement(run->reply->book, request->statement);
    run->statement = request->statement;
    run->account = held != NULL ? held->account : request->account;
    memset(run->batch, 0, sizeof *run->batch);
    for (uint32_t place = 0; place < request->line_count; place++) {
        memcpy(&run->batch->put, records.bytes + (size_t)place * sizeof run->batch->put, sizeof run->batch->put);
        if (!bankbook_one_line(run, &run->batch->results[place])) return;
    }
    bankbook_batch_answer(run, request);
}

void bankbook_on_submit_lines(const ev_view *view, const ev_head *head, const books_submit_lines *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    bankbook_batch *batch = ev_scratch(out, &scratch_bytes);
    bankbook_reply reply = {.book = bankbook_read_book(view), .call = &event->call, .out = out};
    bankbook_lines_run run = {.reply = &reply, .batch = batch};
    ev_bytes records = {.bytes = NULL, .len = 0};
    (void)head;
    records.bytes = ev_view_tail(view, &records.len);
    if (!bankbook_batch_holds(event, records)) return;
    if (reply.book == NULL || batch == NULL || scratch_bytes < sizeof *batch) {
        bankbook_lines_broken(&reply, event);
        return;
    }
    bankbook_run_lines(&run, event, records);
}

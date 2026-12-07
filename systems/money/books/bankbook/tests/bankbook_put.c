#include <string.h>

#include "systems/money/books/bankbook/tests/bankbook_bench.h"

static bench_record request_record;
static bench_record reply_record;

books_answered bankbook_bench_answered(void) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    if (bench_last_of(BOOKS_ANSWERED_LINES, &reply_record) && reply_record.length >= sizeof answered) {
        memcpy(&answered, reply_record.bytes, sizeof answered);
    }
    return answered;
}

books_answered_batch bench_batch_answer(void) {
    books_answered_batch answered;
    memset(&answered, 0, sizeof answered);
    if (bench_last_of(BOOKS_ANSWERED_BATCH, &reply_record) && reply_record.length >= sizeof answered) {
        memcpy(&answered, reply_record.bytes, sizeof answered);
    }
    return answered;
}

books_line_result bankbook_bench_result(uint32_t index) {
    books_line_result result;
    size_t offset = sizeof(books_answered_batch) + (size_t)index * sizeof result;
    memset(&result, 0, sizeof result);
    if (!bench_last_of(BOOKS_ANSWERED_BATCH, &reply_record)) return result;
    if (offset + sizeof result <= reply_record.length) memcpy(&result, reply_record.bytes + offset, sizeof result);
    return result;
}

books_bankbook_rejected bankbook_bench_rejected(void) {
    books_bankbook_rejected rejected;
    memset(&rejected, 0xFF, sizeof rejected);
    if (bench_last_of(BOOKS_BANKBOOK_REJECTED, &reply_record) && reply_record.length == sizeof rejected) {
        memcpy(&rejected, reply_record.bytes, sizeof rejected);
    }
    return rejected;
}

books_bankbook_line_set bench_line_set(uint32_t index, bench_record *record) {
    books_bankbook_line_set line;
    uint32_t seen = 0;
    memset(&line, 0, sizeof line);
    for (uint32_t place = 0; place < bankbook_bench_outputs(); place++) {
        if (bankbook_bench_kind(place) != BOOKS_BANKBOOK_LINE_SET) continue;
        if (seen++ != index || !bankbook_bench_output_at(place, record)) continue;
        memcpy(&line, record->bytes, sizeof line);
        return line;
    }
    record->length = 0;
    return line;
}

static uint8_t bench_reading(uint16_t fact) {
    books_answered answered = bankbook_bench_answered();
    if (bankbook_bench_count_of(BOOKS_ANSWERED_LINES) != 1u) return BENCH_ODD;
    if (answered.outcome == BOOKS_OUTCOME_UNCHANGED) return bankbook_bench_outputs() == 1u ? BENCH_NOTHING : BENCH_ODD;
    if (answered.outcome == BOOKS_OUTCOME_DONE) return bankbook_bench_count_of(fact) == 1u ? BENCH_ACCEPTED : BENCH_ODD;
    if (answered.outcome != BOOKS_OUTCOME_REFUSED || bankbook_bench_count_of(BOOKS_BANKBOOK_REJECTED) != 1u) return BENCH_ODD;
    return bankbook_bench_rejected().reason == answered.reason ? answered.reason : BENCH_ODD;
}

uint8_t bench_put_account(const books_set_account *request) {
    bench_account_record(request, &request_record);
    if (bankbook_bench_send(&request_record) != EVTEST_OK) return BENCH_ODD;
    return bench_reading(BOOKS_BANKBOOK_ACCOUNT_SET);
}

uint8_t bench_put_statement(const books_submit_statement *request) {
    bench_statement_record(request, &request_record);
    if (bankbook_bench_send(&request_record) != EVTEST_OK) return BENCH_ODD;
    return bench_reading(BOOKS_BANKBOOK_STATEMENT_SET);
}

uint8_t bench_put_lines(uint16_t statement, const books_line_put *lines, uint8_t count) {
    static bench_batch batch;
    memset(&batch, 0, sizeof batch);
    batch.head.call = bankbook_bench_call();
    batch.head.statement = statement;
    batch.head.account = 1;
    batch.head.line_count = count;
    if (count > 0u && count <= BOOKS_SUBMIT_LINES_MAX) memcpy(batch.lines, lines, count * sizeof lines[0]);
    bench_batch_record(&batch, &request_record);
    if (bankbook_bench_send(&request_record) != EVTEST_OK) return BENCH_ODD;
    if (bankbook_bench_count_of(BOOKS_ANSWERED_BATCH) != 1u) return BENCH_ODD;
    return bench_batch_answer().outcome;
}

uint8_t bench_put_line(uint16_t statement, const books_line_put *line) {
    books_line_result result;
    if (bench_put_lines(statement, line, 1) == BENCH_ODD) return BENCH_ODD;
    result = bankbook_bench_result(0);
    if (result.outcome == BOOKS_LINE_RECORDED) return BENCH_ACCEPTED;
    if (result.outcome == BOOKS_LINE_HELD) return BENCH_NOTHING;
    return result.outcome == BOOKS_LINE_REFUSED ? result.reason : BENCH_ODD;
}

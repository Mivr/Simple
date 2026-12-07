#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/bankbook/tests/bankbook_bench.h"

enum { BITS_PER_BYTE = 8, SEED_BYTES = 4, REF_MARK = 0x5A, CALL_CONN = 7, CALL_ARGS = 64 };

static const char fixture_iban[] = "XX00TEST0000111122223333";

int32_t bench_day(const char *text) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

call_request bankbook_bench_call(void) {
    call_request call;
    memset(&call, 0, sizeof call);
    call.ticket.conn = CALL_CONN;
    call.ticket.person = BENCH_PERSON;
    call.ticket.tool = BENCH_TOOL;
    call.ticket.caller = CALL_CALLER_PERSON;
    call.starts = 1;
    call.address.system = BENCH_SYSTEM;
    call.address.slot = BENCH_SLOT;
    call.args_bytes = CALL_ARGS;
    return call;
}

void bench_ref(uint32_t seed, uint8_t *ref) {
    memset(ref, 0, BOOKS_REF_BYTES);
    for (uint32_t position = 0; position < SEED_BYTES; position++) {
        ref[position] = (uint8_t)(seed >> (BITS_PER_BYTE * position));
    }
    ref[BOOKS_REF_BYTES - 1u] = REF_MARK;
}

void bench_label(books_set_account *request, const char *label) {
    size_t length = strlen(label);
    if (length > sizeof request->label) length = sizeof request->label;
    memset(request->label, 0, sizeof request->label);
    memcpy(request->label, label, length);
    request->label_len = (uint8_t)length;
}

books_set_account bench_account(const char *label, uint16_t currency, int32_t opened_day) {
    books_set_account request;
    memset(&request, 0, sizeof request);
    request.call = bankbook_bench_call();
    request.kind = BOOKS_ACCOUNT_BANK;
    request.currency = currency;
    request.opened_day = opened_day;
    request.given = BOOKS_ACCOUNT_GIVEN_ALL;
    request.iban_len = (uint8_t)strlen(fixture_iban);
    memcpy(request.iban, fixture_iban, strlen(fixture_iban));
    bench_label(&request, label);
    return request;
}

books_set_account bankbook_bench_change(uint8_t account, uint8_t given) {
    books_set_account request;
    memset(&request, 0, sizeof request);
    request.call = bankbook_bench_call();
    request.account = account;
    request.given = given;
    return request;
}

books_submit_statement bench_statement(uint8_t account, int32_t from_day, int32_t to_day, bench_balance balance) {
    books_submit_statement request;
    memset(&request, 0, sizeof request);
    request.call = bankbook_bench_call();
    request.account = account;
    request.source = BOOKS_STATEMENT_TYPED;
    request.from_day = from_day;
    request.to_day = to_day;
    request.opening_cents = balance.opening_cents;
    request.closing_cents = balance.closing_cents;
    return request;
}

void bench_line(books_line_put *line, int32_t booked_day, int64_t amount_cents, uint32_t ref_seed) {
    memset(line, 0, sizeof *line);
    line->kind = amount_cents > 0 ? BENCH_KIND_IN : BENCH_KIND_OUT;
    line->booked_day = booked_day;
    line->amount_cents = amount_cents;
    line->balance_cents = BANKBOOK_NO_BALANCE;
    bench_ref(ref_seed, line->bank_ref);
    line->rows = 1;
    line->seq = 1;
}

static uint8_t bench_copy(char *field, size_t room, const char *text) {
    size_t length = text == NULL ? 0u : strlen(text);
    if (length > room) length = room;
    memset(field, 0, room);
    if (length > 0u) memcpy(field, text, length);
    return (uint8_t)length;
}

void bench_texts(books_line_put *line, const char *name, const char *reference, const char *party_account) {
    line->name_len = bench_copy(line->name, sizeof line->name, name);
    line->reference_len = bench_copy(line->reference, sizeof line->reference, reference);
    line->party_account_len = bench_copy(line->party_account, sizeof line->party_account, party_account);
}

void bench_account_record(const books_set_account *request, bench_record *record) {
    record->kind = BOOKS_SET_ACCOUNT;
    record->length = sizeof *request;
    memcpy(record->bytes, request, sizeof *request);
}

void bench_statement_record(const books_submit_statement *request, bench_record *record) {
    record->kind = BOOKS_SUBMIT_STATEMENT;
    record->length = sizeof *request;
    memcpy(record->bytes, request, sizeof *request);
}

void bench_batch_record(const bench_batch *batch, bench_record *record) {
    uint32_t count = batch->head.line_count;
    if (count > BOOKS_SUBMIT_LINES_MAX) count = BOOKS_SUBMIT_LINES_MAX;
    record->kind = BOOKS_SUBMIT_LINES;
    record->length = (uint32_t)(sizeof batch->head + count * sizeof batch->lines[0]);
    memcpy(record->bytes, &batch->head, sizeof batch->head);
    memcpy(record->bytes + sizeof batch->head, batch->lines, count * sizeof batch->lines[0]);
}

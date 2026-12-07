#include <stdlib.h>
#include <string.h>

#include "systems/money/books/bankbook/tests/bankbook_fuzz.h"

enum { STORED_ACCOUNT = 1, STORED_STATEMENT = 2, STORED_LINE = 4 };

static const char *const day_texts[FUZZ_DAYS - 1] = {
    "2026-09-01", "2026-09-15", "2026-09-30", "2026-10-01", "2026-10-10", "2026-10-20",
    "2026-10-31", "2026-11-01", "2026-11-15", "2026-11-30", "2027-12-31",
};
static const char *const labels[MODEL_LABELS] = {"main-bank", "leva-bank", "cash-box", "card-wallet", "Bad-label"};
static const char *const ibans[MODEL_IBANS] = {"", "XX00TEST0000111122223333", "XX00TEST000011112222333a"};
static const uint8_t account_kinds[] = {0, 1, 2, 4, 5};
static const uint16_t currencies[] = {0, BENCH_EUR, BENCH_BGN, 1000};
static const uint8_t requested_accounts[] = {0, 0, 0, 1, 1, 2, 3, 4};
static const uint8_t sources[] = {1, 2, 3, 1, 2, 3, 0, 4};
static const int64_t balances[] = {0, 100, -500, 10000000001};

static bench_record fact;

void bankbook_fuzz_require(bool holds) {
    if (!holds) abort();
}

int32_t bankbook_fuzz_day(uint8_t choice) {
    static int32_t days[FUZZ_DAYS];
    if (days[0] == 0) {
        for (uint32_t index = 0; index + 1u < FUZZ_DAYS; index++) days[index] = bench_day(day_texts[index]);
        days[FUZZ_DAYS - 1] = BOOKS_DAY_MIN - 1;
    }
    return days[choice % FUZZ_DAYS];
}

static uint8_t byte_at(const fuzz_op *step, size_t index) {
    return index < step->count ? step->bytes[index] : 0u;
}

static void fold_stored_fact(uint16_t kind, const void *payload, uint32_t length) {
    fact.kind = kind;
    fact.length = length;
    memcpy(fact.bytes, payload, length);
    bankbook_fuzz_require(bankbook_bench_fold(&fact, true) == EVTEST_OK);
}

static void stored_account(model_book *model) {
    books_bankbook_account_set account = {.account = 1, .kind = 1, .currency = BENCH_EUR, .opened_day = INT32_MIN,
                                          .closed_day = INT32_MAX, .label_len = 9, .iban_len = 24};
    model_account kept = {.kind = 1, .currency = BENCH_EUR, .opened_day = INT32_MIN, .closed_day = INT32_MAX,
                          .label = 0, .iban = 1};
    memcpy(account.label, labels[0], account.label_len);
    memcpy(account.iban, ibans[1], account.iban_len);
    fold_stored_fact(BOOKS_BANKBOOK_ACCOUNT_SET, &account, sizeof account);
    model_store_account(model, &kept);
}

static void stored_statement(model_book *model) {
    books_bankbook_statement_set statement = {.statement = 1, .account = 1, .source = 1, .from_day = INT32_MIN,
                                              .to_day = INT32_MAX, .opening_cents = INT64_MAX,
                                              .closing_cents = INT64_MIN, .n_lines = UINT32_MAX};
    model_statement kept = {.account = 1, .source = 1, .from_day = INT32_MIN, .to_day = INT32_MAX,
                            .opening_cents = INT64_MAX, .closing_cents = INT64_MIN, .n_lines = UINT32_MAX};
    fold_stored_fact(BOOKS_BANKBOOK_STATEMENT_SET, &statement, sizeof statement);
    model_store_statement(model, &kept);
}

static void stored_line(model_book *model) {
    books_bankbook_line_set line = {.line = 1, .statement = 1, .account = 1, .kind = BENCH_KIND_OUT,
                                    .booked_day = INT32_MAX, .amount_cents = INT64_MIN,
                                    .balance_cents = BANKBOOK_NO_BALANCE, .rows = 1, .seq = 1};
    model_line kept = {.statement = 1, .account = 1, .kind = BENCH_KIND_OUT, .rows = 1, .booked_day = INT32_MAX,
                       .amount_cents = INT64_MIN, .balance_cents = BANKBOOK_NO_BALANCE};
    bench_ref(1, line.bank_ref);
    bench_ref(1, kept.bank_ref);
    fold_stored_fact(BOOKS_BANKBOOK_LINE_SET, &line, sizeof line);
    model_store_line(model, &kept);
}

void bankbook_fuzz_stored(model_book *model, uint8_t choice) {
    if ((choice & STORED_ACCOUNT) == 0u) return;
    stored_account(model);
    if ((choice & STORED_STATEMENT) == 0u) return;
    stored_statement(model);
    if ((choice & STORED_LINE) != 0u) stored_line(model);
}

static uint8_t expected_code(model_answer answer) {
    if (answer.outcome == BOOKS_OUTCOME_DONE) return BENCH_ACCEPTED;
    return answer.outcome == BOOKS_OUTCOME_UNCHANGED ? BENCH_NOTHING : answer.reason;
}

void fuzz_account(model_book *model, const fuzz_op *step) {
    static books_set_account request;
    model_account_side side = {.label = byte_at(step, 2) % MODEL_LABELS, .iban = byte_at(step, 8) % MODEL_IBANS};
    uint8_t closed = byte_at(step, 6) % (FUZZ_DAYS + 1u);
    memset(&request, 0, sizeof request);
    request.call = bankbook_bench_call();
    request.account = requested_accounts[byte_at(step, 1) % sizeof requested_accounts];
    request.kind = account_kinds[byte_at(step, 3) % sizeof account_kinds];
    request.currency = currencies[byte_at(step, 4) % (sizeof currencies / sizeof currencies[0])];
    request.opened_day = bankbook_fuzz_day(byte_at(step, 5));
    request.closed_day = closed == FUZZ_DAYS ? 0 : bankbook_fuzz_day(closed);
    request.given = byte_at(step, 7) & BOOKS_ACCOUNT_GIVEN_ALL;
    request.iban_len = (uint8_t)strlen(ibans[side.iban]);
    memcpy(request.iban, ibans[side.iban], request.iban_len);
    bench_label(&request, labels[side.label]);
    bankbook_fuzz_require(bench_put_account(&request) == expected_code(bankbook_model_put_account(model, &request, &side)));
}

void fuzz_statement(model_book *model, const fuzz_op *step) {
    static books_submit_statement request;
    uint8_t pick = byte_at(step, 1);
    memset(&request, 0, sizeof request);
    request.call = bankbook_bench_call();
    request.statement = pick % 4u == 0u ? 0u : (uint16_t)(pick % (model->n_statements + 2u));
    request.account = byte_at(step, 2) % 5u;
    request.source = sources[byte_at(step, 3) % sizeof sources];
    request.from_day = bankbook_fuzz_day(byte_at(step, 4));
    request.to_day = bankbook_fuzz_day(byte_at(step, 5));
    request.opening_cents = balances[byte_at(step, 6) % 4u];
    request.closing_cents = balances[byte_at(step, 7) % 4u];
    request.n_lines = byte_at(step, 8) % 4u;
    request.file = byte_at(step, 9) % 3u;
    bankbook_fuzz_require(bench_put_statement(&request) == expected_code(model_put_statement(model, &request)));
}

void bankbook_fuzz_month(model_book *model, const fuzz_op *step) {
    static const char *const months[] = {"2026-09-01", "2026-10-01", "2026-11-01", "2026-10-10"};
    int32_t month = bench_day(months[byte_at(step, 1) % 4u]);
    if ((byte_at(step, 2) & 1u) == 0u) {
        bankbook_fuzz_require(bankbook_bench_close_month(month));
        bankbook_model_close(model, month);
        return;
    }
    bankbook_fuzz_require(bench_reopen_month(month));
    bankbook_model_reopen(model, month);
}

void fuzz_void(model_book *model, const fuzz_op *step) {
    static const uint8_t reasons[] = {1, 2, 3, 0};
    uint8_t what = (uint8_t)(byte_at(step, 1) % 3u + 1u);
    uint32_t known = what == BOOKS_VOID_LINE ? model->n_lines : model->n_statements;
    uint32_t target = byte_at(step, 2) % (known + 2u);
    uint8_t reason = reasons[byte_at(step, 3) % 4u];
    uint8_t expected = bankbook_model_void(model, what, target, reason);
    uint8_t made = bench_void(what, target, reason);
    bankbook_fuzz_require(made == (expected == BANKBOOK_VALID ? BENCH_ACCEPTED : expected));
}

void fuzz_same_counts(const model_book *model) {
    const bankbook_book *book = bench_book();
    bankbook_fuzz_require(book->n_accounts == model->n_accounts && book->n_statements == model->n_statements);
    bankbook_fuzz_require(book->n_lines == model->n_lines && book->n_rejected == model->n_rejected);
    bankbook_fuzz_require(book->pool_used == model->pool_used && book->n_closed == model->n_closed);
}

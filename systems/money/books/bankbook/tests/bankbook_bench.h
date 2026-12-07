#ifndef SYSTEMS_MONEY_BOOKS_BANKBOOK_TESTS_BANKBOOK_BENCH_H
#define SYSTEMS_MONEY_BOOKS_BANKBOOK_TESTS_BANKBOOK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/books/bankbook/bankbook.h"

enum {
    BENCH_SYSTEM = 2,
    BENCH_SLOT = 5,
    BENCH_PERSON = 51,
    BENCH_TOOL = 2,
    BENCH_EUR = 978,
    BENCH_BGN = 975,
    BENCH_USD = 840,
    BENCH_RECORD_BYTES = 20480,
    BENCH_RECORDS = 104,
    BENCH_NOTHING = 100,
    BENCH_ACCEPTED = 101,
    BENCH_ODD = 102,
    BENCH_MICROS = 1000000,
    BENCH_KIND_IN = 3,
    BENCH_KIND_OUT = 4,
    BENCH_KIND_FEE = 2
};

typedef struct bench_record {
    uint16_t kind;
    uint32_t length;
    _Alignas(8) unsigned char bytes[BENCH_RECORD_BYTES];
} bench_record;

typedef struct bench_balance {
    int64_t opening_cents;
    int64_t closing_cents;
} bench_balance;

typedef struct bench_batch {
    books_submit_lines head;
    books_line_put lines[BOOKS_SUBMIT_LINES_MAX];
} bench_batch;

bool bankbook_bench_open(void);
bool bankbook_bench_open_direct(void);
bool bankbook_bench_direct(void);
evtest_kit *bankbook_bench_kit(void);
const bankbook_book *bench_book(void);
bankbook_book *bankbook_bench_image(void);
bool bankbook_bench_preset_image(void);
void bankbook_bench_at(int64_t time_us);
int64_t bankbook_bench_time(void);

evtest_rc bankbook_bench_send(const bench_record *record);
evtest_rc bankbook_bench_fold(const bench_record *record, bool stored);
uint32_t bankbook_bench_outputs(void);
bool bankbook_bench_output_at(uint32_t index, bench_record *record);
uint16_t bankbook_bench_kind(uint32_t index);
uint32_t bankbook_bench_count_of(uint16_t kind);
bool bench_last_of(uint16_t kind, bench_record *record);
bool bankbook_bench_caused_by_the_request(void);

int32_t bench_day(const char *text);
call_request bankbook_bench_call(void);
void bench_ref(uint32_t seed, uint8_t *ref);
books_set_account bench_account(const char *label, uint16_t currency, int32_t opened_day);
books_set_account bankbook_bench_change(uint8_t account, uint8_t given);
void bench_label(books_set_account *request, const char *label);
books_submit_statement bench_statement(uint8_t account, int32_t from_day, int32_t to_day, bench_balance balance);
void bench_line(books_line_put *line, int32_t booked_day, int64_t amount_cents, uint32_t ref_seed);
void bench_texts(books_line_put *line, const char *name, const char *reference, const char *party_account);

void bench_account_record(const books_set_account *request, bench_record *record);
void bench_statement_record(const books_submit_statement *request, bench_record *record);
void bench_batch_record(const bench_batch *batch, bench_record *record);

uint8_t bench_put_account(const books_set_account *request);
uint8_t bench_put_statement(const books_submit_statement *request);
uint8_t bench_put_line(uint16_t statement, const books_line_put *line);
uint8_t bench_put_lines(uint16_t statement, const books_line_put *lines, uint8_t count);
books_answered bankbook_bench_answered(void);
books_answered_batch bench_batch_answer(void);
books_line_result bankbook_bench_result(uint32_t index);
books_bankbook_rejected bankbook_bench_rejected(void);
books_bankbook_line_set bench_line_set(uint32_t index, bench_record *record);

bool bankbook_bench_close_month(int32_t month_first);
bool bench_reopen_month(int32_t month_first);
uint8_t bench_void(uint8_t what, uint32_t target, uint8_t reason);
bool bench_fold_text(uint32_t line, uint8_t field, const char *text);
bool bench_fold_line(const books_bankbook_line_set *line, const char *texts);
bool bench_october(void);

#endif

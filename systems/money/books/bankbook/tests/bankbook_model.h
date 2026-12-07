#ifndef SYSTEMS_MONEY_BOOKS_BANKBOOK_TESTS_BANKBOOK_MODEL_H
#define SYSTEMS_MONEY_BOOKS_BANKBOOK_TESTS_BANKBOOK_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/bankbook/tests/bankbook_bench.h"

enum {
    MODEL_STATEMENTS = 128,
    MODEL_LINES = 512,
    MODEL_MONTHS = 64,
    MODEL_BATCH = 4,
    MODEL_LABELS = 5,
    MODEL_LABELS_VALID = 4,
    MODEL_IBANS = 3,
    MODEL_TEXT_VALID = 0,
    MODEL_TEXT_SKIPPED = 1,
    MODEL_TEXT_STOPPED = 2
};

typedef struct model_account {
    uint8_t kind;
    uint16_t currency;
    int32_t opened_day;
    int32_t closed_day;
    uint8_t label;
    uint8_t iban;
} model_account;

typedef struct model_statement {
    uint8_t account;
    uint8_t source;
    int32_t from_day;
    int32_t to_day;
    int64_t opening_cents;
    int64_t closing_cents;
    uint32_t n_lines;
    uint32_t file;
    uint8_t void_reason;
} model_statement;

typedef struct model_line {
    uint16_t statement;
    uint8_t account;
    uint8_t kind;
    uint8_t flags;
    uint16_t rows;
    int32_t booked_day;
    int32_t value_day;
    int64_t amount_cents;
    int64_t balance_cents;
    uint8_t bank_ref[BOOKS_REF_BYTES];
    uint8_t lengths[BANKBOOK_TEXTS];
    uint8_t missing;
    uint8_t void_reason;
} model_line;

typedef struct model_book {
    model_account accounts[BOOKS_ACCOUNTS_MAX];
    model_statement statements[MODEL_STATEMENTS];
    model_line lines[MODEL_LINES];
    int32_t closed[MODEL_MONTHS];
    uint32_t n_accounts;
    uint32_t n_statements;
    uint32_t n_lines;
    uint32_t n_closed;
    uint32_t n_rejected;
    uint32_t pool_used;
} model_book;

typedef struct model_account_side {
    uint8_t label;
    uint8_t iban;
} model_account_side;

typedef struct model_texts {
    uint8_t lengths[BANKBOOK_TEXTS];
    uint8_t classes[BANKBOOK_TEXTS];
} model_texts;

typedef struct model_answer {
    uint8_t outcome;
    uint8_t reason;
} model_answer;

typedef struct model_batch {
    const books_line_put *lines;
    const model_texts *texts;
    uint8_t count;
    uint16_t statement;
} model_batch;

void bankbook_model_reset(model_book *book);
bool model_day_ok(int32_t day);
bool bankbook_model_active(const model_account *account, int32_t day);
bool model_month_closed(const model_book *book, int32_t day);
int32_t model_closed_in(const model_book *book, int32_t from_day, int32_t to_day);
model_answer bankbook_model_put_account(model_book *book, const books_set_account *request, const model_account_side *side);
model_answer model_put_statement(model_book *book, const books_submit_statement *request);
uint8_t model_put_lines(model_book *book, const model_batch *batch, books_line_result *results);
void bankbook_model_close(model_book *book, int32_t month);
void bankbook_model_reopen(model_book *book, int32_t month);
uint8_t bankbook_model_void(model_book *book, uint8_t what, uint32_t target, uint8_t reason);
void model_store_account(model_book *book, const model_account *account);
void model_store_statement(model_book *book, const model_statement *statement);
void model_store_line(model_book *book, const model_line *line);

#endif

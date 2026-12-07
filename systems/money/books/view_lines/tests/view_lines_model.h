#ifndef SYSTEMS_MONEY_BOOKS_VIEW_LINES_TESTS_VIEW_LINES_MODEL_H
#define SYSTEMS_MONEY_BOOKS_VIEW_LINES_TESTS_VIEW_LINES_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/recon/recon.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum { MODEL_TEXT_BYTES = 131072, MODEL_BUDGET = 24000, MODEL_RESERVE = 128, MODEL_ORDER_MAX = 16384 };

typedef struct model_state {
    const bankbook_book *book;
    const recon_matches *matches;
    const money_ledger_shared_ledger *ledger;
    bool complete;
    uint8_t reserved[7];
} model_state;

typedef struct model_reply {
    bool silent;
    bool is_error;
    uint8_t reserved[6];
    core_str_t text;
} model_reply;

typedef struct model_call {
    const books_answered *answered;
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t reserved;
} model_call;

model_reply view_lines_model_answered(const model_state *state, const model_call *call);
model_reply model_batch(const model_state *state, const books_answered_batch *answered, const unsigned char *tail,
                        uint32_t tail_bytes);

void view_lines_model_reset(void);
void view_lines_model_put(const char *literal);
void view_lines_model_put_bytes(const void *bytes, size_t length);
void view_lines_model_u64(uint64_t value);
void view_lines_model_cents(int64_t cents);
void view_lines_model_date(int64_t day);
void view_lines_model_month(int64_t day);
void model_money(int64_t cents, uint16_t currency);
void model_sum(int64_t cents, uint16_t currency);
void view_lines_model_eur(int64_t cents);
void model_code(uint16_t currency);
void view_lines_model_count(uint64_t count, const char *one, const char *many);
size_t view_lines_model_length(void);
void view_lines_model_truncate(size_t length);
const char *model_chars(void);
bool model_has_char(const char *text, size_t length, char wanted);
int64_t view_lines_model_add(int64_t first, int64_t second);
int64_t model_subtract(int64_t first, int64_t second);
int64_t view_lines_model_magnitude(int64_t value);
core_str_t view_lines_model_label(const bankbook_book *book, uint32_t account);
uint16_t model_currency(const bankbook_book *book, uint32_t account);
void model_account_label(const bankbook_book *book, uint32_t account);

typedef struct model_words {
    uint8_t object;
    uint8_t reason;
    uint8_t account;
    uint8_t reserved;
    uint32_t subject;
    int64_t day;
} model_words;

void model_words_put(const bankbook_book *book, const model_words *words);
bool model_words_hold_semicolon(const bankbook_book *book, const model_words *words);
void model_account_line(const bankbook_book *book, uint32_t account);
void model_accounts(const model_state *state, const books_answered *answered);
void model_set_account(const model_state *state, const books_answered *answered, const unsigned char *tail,
                       uint32_t tail_bytes);
void model_statement(const model_state *state, const books_answered *answered);
void view_lines_model_lines(const model_state *state, const books_answered *answered);
bool model_in_transit(const recon_matches *book, uint32_t match);
bool model_batch_failed(const books_answered_batch *answered, const unsigned char *tail);
void model_batch_text(const model_state *state, const books_answered_batch *answered, const unsigned char *tail);
bool model_write_failed(const model_state *state, const books_answered *answered);

#endif

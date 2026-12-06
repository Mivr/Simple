#ifndef SYSTEMS_MONEY_BOOKS_BANKBOOK_SRC_BANKBOOK_PART_H
#define SYSTEMS_MONEY_BOOKS_BANKBOOK_SRC_BANKBOOK_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/books/bankbook/bankbook.h"

enum {
    BANKBOOK_LINE_SET_BYTES = 72,
    BANKBOOK_ANSWERED_BYTES = 120,
    BANKBOOK_BATCH_BYTES = 40,
    BANKBOOK_NOTHING = 0xFF,
    BANKBOOK_SKIPPED = 0xFE
};

typedef struct bankbook_batch {
    books_line_put put;
    books_bankbook_line_set made[BOOKS_SUBMIT_LINES_MAX];
    books_line_result results[BOOKS_SUBMIT_LINES_MAX];
    uint32_t made_count;
    uint32_t made_bytes;
} bankbook_batch;

typedef struct bankbook_reply {
    const bankbook_book *book;
    const call_request *call;
    ev_out *out;
} bankbook_reply;

typedef struct bankbook_candidate {
    const books_bankbook_line_set *line;
    const bankbook_batch *batch;
    uint32_t declared;
} bankbook_candidate;

_Static_assert(sizeof(books_bankbook_line_set) == BANKBOOK_LINE_SET_BYTES, "the line fact is 72 bytes");
_Static_assert(sizeof(books_answered) == BANKBOOK_ANSWERED_BYTES, "the answer is 120 bytes");
_Static_assert(sizeof(books_answered_batch) == BANKBOOK_BATCH_BYTES, "the batch answer is 40 bytes");

bool bankbook_all_zero(const void *bytes, size_t count);
bool bankbook_day_ok(int32_t day);
bool bankbook_within(int64_t value, int64_t limit);
bool bankbook_active_on(const books_bankbook_account_set *account, int32_t day);
bool bankbook_call_holds(const call_request *call);
uint32_t bankbook_accounts_used(const bankbook_book *book);
uint32_t bankbook_statements_used(const bankbook_book *book);
uint32_t bankbook_lines_used(const bankbook_book *book);
uint32_t bankbook_pool_used(const bankbook_book *book);
uint32_t bankbook_closed_used(const bankbook_book *book);
uint32_t bankbook_count_up(uint32_t count);
int32_t bankbook_day_or_zero(int32_t day);
uint32_t bankbook_texts_of(const books_bankbook_line_set *line);

uint8_t bankbook_account_problem(const books_bankbook_account_set *account);
uint8_t bankbook_statement_problem(const books_bankbook_statement_set *statement);
uint8_t bankbook_line_problem(const books_bankbook_line_set *line);
uint8_t bankbook_text_problem(uint8_t field, ev_bytes text);
bool bankbook_same_content(const books_bankbook_line_set *held, const books_bankbook_line_set *given);
int32_t bankbook_first_outside(const bankbook_book *book, const books_bankbook_account_set *days);

uint8_t bankbook_line_standing(const bankbook_book *book, const bankbook_candidate *candidate, uint32_t *held);
void bankbook_texts_of_put(const books_line_put *put, books_bankbook_line_set *line, ev_bytes *texts);

bool bankbook_answer_lines(const bankbook_reply *reply, const books_answered *answered);
bool bankbook_refuse(const bankbook_reply *reply, const books_bankbook_rejected *rejected);
books_answered bankbook_answered_of(const call_request *call, uint8_t outcome, uint8_t reason);
void bankbook_answer_broken(const bankbook_reply *reply);
void bankbook_lines_broken(const bankbook_reply *reply, const books_submit_lines *request);

#endif

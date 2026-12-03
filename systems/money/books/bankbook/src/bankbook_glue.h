#ifndef SYSTEMS_MONEY_BOOKS_BANKBOOK_SRC_BANKBOOK_GLUE_H
#define SYSTEMS_MONEY_BOOKS_BANKBOOK_SRC_BANKBOOK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/bankbook/src/bankbook_part.h"

const bankbook_book *bankbook_read_book(const ev_view *view);
bool bankbook_emit_account_set(ev_out *out, const books_bankbook_account_set *event);
bool bankbook_emit_statement_set(ev_out *out, const books_bankbook_statement_set *event);
unsigned char *bankbook_emit_line_set(ev_out *out, const books_bankbook_line_set *event, uint32_t tail_bytes);
bool bankbook_emit_rejected(ev_out *out, const books_bankbook_rejected *event);
unsigned char *bankbook_emit_answered_lines(ev_out *out, const books_answered *event, uint32_t tail_bytes);
unsigned char *bankbook_emit_answered_batch(ev_out *out, const books_answered_batch *event, uint32_t tail_bytes);

void bankbook_on_set_account(const ev_view *view, const ev_head *head, const books_set_account *event, ev_out *out);
void bankbook_on_submit_statement(const ev_view *view, const ev_head *head, const books_submit_statement *event,
                                  ev_out *out);
void bankbook_on_submit_lines(const ev_view *view, const ev_head *head, const books_submit_lines *event, ev_out *out);

void bankbook_book_on_account_set(bankbook_book *state, const ev_head *head, const books_bankbook_account_set *event);
void bankbook_book_on_statement_set(bankbook_book *state, const ev_head *head,
                                    const books_bankbook_statement_set *event);
void bankbook_book_on_line_set(bankbook_book *state, const ev_head *head, const books_bankbook_line_set *event,
                               ev_bytes tail);
void bankbook_book_on_text_set(bankbook_book *state, const ev_head *head, const books_bankbook_text_set *event,
                               ev_bytes tail);
void bankbook_book_on_rejected(bankbook_book *state, const ev_head *head, const books_bankbook_rejected *event);
void bankbook_book_on_voided(bankbook_book *state, const ev_head *head, const books_bankbook_voided *event);
void bankbook_book_on_monthend_closed(bankbook_book *state, const ev_head *head, const books_monthend_closed *event);
void bankbook_book_on_monthend_reopened(bankbook_book *state, const ev_head *head,
                                        const books_monthend_reopened *event);

#endif

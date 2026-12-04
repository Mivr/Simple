#ifndef SYSTEMS_MONEY_BOOKS_RULES_SRC_RULES_GLUE_H
#define SYSTEMS_MONEY_BOOKS_RULES_SRC_RULES_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/books/rules/rules.h"

enum { RULES_ANSWERED_BYTES = 120 };

_Static_assert(sizeof(books_answered) == RULES_ANSWERED_BYTES, "books.answered_match is 120 bytes");

const bankbook_book *rules_read_book(const ev_view *view);
const recon_matches *rules_read_matches(const ev_view *view);
const money_ledger_shared_ledger *rules_read_ledger(const ev_view *view);
const money_invoices_slice *rules_read_invoices(const ev_view *view);
const money_bank_bank *rules_read_bank(const ev_view *view);
unsigned char *rules_emit_answered_match(ev_out *out, const books_answered *event, uint32_t tail_bytes);

void rules_on_suggest(const ev_view *view, const ev_head *head, const books_suggest *event, ev_out *out);

#endif

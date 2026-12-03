#ifndef SYSTEMS_MONEY_BOOKS_RECON_SRC_RECON_GLUE_H
#define SYSTEMS_MONEY_BOOKS_RECON_SRC_RECON_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/books/recon/recon.h"

void recon_matches_on_member_added(recon_matches *book, const ev_head *head, const books_recon_member_added *event,
                                   ev_bytes tail);
void recon_matches_on_dissolved(recon_matches *book, const ev_head *head, const books_recon_dissolved *event,
                                ev_bytes tail);
void recon_matches_on_text_set(recon_matches *book, const ev_head *head, const books_recon_text_set *event,
                               ev_bytes tail);
void recon_matches_on_rejected(recon_matches *book, const ev_head *head, const books_recon_rejected *event);

#endif

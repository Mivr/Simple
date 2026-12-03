#ifndef SYSTEMS_MONEY_SHARED_MONEY_INVOICES_SRC_MONEY_INVOICES_GLUE_H
#define SYSTEMS_MONEY_SHARED_MONEY_INVOICES_SRC_MONEY_INVOICES_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/shared/money_invoices/money_invoices.h"

void money_invoices_slice_on_file_added(money_invoices_slice *slice, const ev_head *head, const invoices_file_added *event,
                                        ev_bytes tail);
void money_invoices_slice_on_reading_set(money_invoices_slice *slice, const ev_head *head,
                                         const invoices_reading_set *event, ev_bytes tail);
void money_invoices_slice_on_corrected(money_invoices_slice *slice, const ev_head *head, const invoices_corrected *event,
                                       ev_bytes tail);
void money_invoices_slice_on_text_set(money_invoices_slice *slice, const ev_head *head, const invoices_text_set *event,
                                      ev_bytes tail);
void money_invoices_slice_on_marked(money_invoices_slice *slice, const ev_head *head, const invoices_marked *event,
                                    ev_bytes tail);
void money_invoices_slice_on_payment_set(money_invoices_slice *slice, const ev_head *head,
                                         const invoices_payment_set *event, ev_bytes tail);
void money_invoices_slice_on_rejected(money_invoices_slice *slice, const ev_head *head, const invoices_rejected *event);

#endif

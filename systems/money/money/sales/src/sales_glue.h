#ifndef SYSTEMS_MONEY_MONEY_SALES_SRC_SALES_GLUE_H
#define SYSTEMS_MONEY_MONEY_SALES_SRC_SALES_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/money/sales/sales.h"

const money_sales_shared_sales *sales_read_sales_shared(const ev_view *view);

bool sales_emit_receipt_set(ev_out *out, const money_sales_receipt *event);
bool sales_emit_night_totals_dropped(ev_out *out, const money_sales_night_totals *event);
bool sales_emit_taken_up_to(ev_out *out, const money_sales_mark *event);
bool sales_emit_rejected(ev_out *out, const money_sales_rejected *event);
unsigned char *sales_emit_night_figures(ev_out *out, const money_sales_night_figures *event, uint32_t tail_bytes);

void sales_on_put_receipt(const ev_view *view, const ev_head *head, const money_sales_receipt *event, ev_out *out);
void sales_on_put_taken_up_to(const ev_view *view, const ev_head *head, const money_sales_mark *event, ev_out *out);

#endif

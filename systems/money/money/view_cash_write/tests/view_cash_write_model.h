#ifndef SYSTEMS_MONEY_MONEY_VIEW_CASH_WRITE_TESTS_VIEW_CASH_WRITE_MODEL_H
#define SYSTEMS_MONEY_MONEY_VIEW_CASH_WRITE_TESTS_VIEW_CASH_WRITE_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/view_cash_write/view_cash_write.h"

enum { CWM_TEXT_MAX = 40000, CWM_LINE_MAX = 512, CWM_MOVED_MAX = 8192 };

typedef struct cwm_input {
    const money_answered_cash_write *answered;
    const unsigned char *tail;
    uint32_t tail_bytes;
    const money_ledger_shared_ledger *ledger;
    const money_sales_shared_sales *sales;
    const money_venue_venue *venue;
    bool state_held;
} cwm_input;

typedef struct cwm_expect {
    char text[CWM_TEXT_MAX];
    size_t length;
    bool is_error;
    bool whole;
    char head[CWM_LINE_MAX];
    char entry_prefix[CWM_LINE_MAX];
    char balance_line[CWM_LINE_MAX];
    char moved[CWM_MOVED_MAX];
} cwm_expect;

void cwm_moved(const cwm_input *input, cwm_expect *expect);
void cwm_reply(const cwm_input *input, cwm_expect *expect);
void cwm_append(cwm_expect *expect, const char *text);
void cwm_append_bytes(cwm_expect *expect, const unsigned char *bytes, size_t length);
void cwm_unsigned(cwm_expect *expect, uint64_t value);
void cwm_cents(cwm_expect *expect, int64_t cents);
void cwm_date(cwm_expect *expect, int64_t night);
void cwm_local(cwm_expect *expect, int64_t utc);
int64_t cwm_balance(const money_ledger_shared_ledger *ledger);
void cwm_refusal(const cwm_input *input, cwm_expect *expect);

#endif

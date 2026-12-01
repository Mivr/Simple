#ifndef FISCAL_TESTS_FIFX_H
#define FISCAL_TESTS_FIFX_H

#include "systems/club/books/fiscal/fiscal.h"
#include "systems/club/books/monthend/monthend.h"

enum {
    FIFX_FACTS_CAP = 1,
    FIFX_NOTHING = 100,
    FIFX_ACCEPTED = 101,
    FIFX_ODD = 102,
    FIFX_EURO = 978,
    FIFX_LEVA = 975,
    FIFX_POS_REGISTER = 2,
    FIFX_FILE_BASE = 1400,
    FIFX_EVENING_S = 36000,
    FIFX_AFTER_MIDNIGHT_S = 50400
};

typedef struct {
    fiscal_slice_t fiscal;
    monthend_slice_t monthend;
} fifx_books_t;

typedef struct {
    uint32_t receipt;
    int32_t night;
    uint8_t reg;
    uint8_t kind;
    int64_t after_start_s;
    int32_t cash_cents;
    int32_t card_cents;
    int32_t other_cents;
    int32_t tip_cents;
} fifx_sale_t;

ev_t fifx_ev(uint16_t type, const void *payload, size_t bytes);
int32_t fifx_month(const char *text);
int32_t fifx_day(const char *text);
int32_t fifx_day_of(int32_t month_first, int32_t day_of_month);
int32_t fifx_next(int32_t month_first);

fiscal_device_t fifx_device(const char *label, const char *serial, uint8_t register_kind, uint8_t mirror,
                            int32_t from_day);
void fifx_text(char *field, size_t capacity, uint8_t *length, const char *text);
fiscal_report_t fifx_payments(uint8_t device, int32_t month_day, uint8_t source, int64_t cash, int64_t card);
fiscal_report_t fifx_vat(uint8_t device, int32_t month_day, uint8_t source, int64_t group_a, int64_t group_b);
void fifx_z(fiscal_report_t *report, uint32_t first_z, uint32_t last_z, uint8_t z_count);

unsigned fifx_react(const fifx_books_t *books, const ev_t *command, ev_t *out);
unsigned fifx_run(fifx_books_t *books, uint16_t type, const void *payload, size_t bytes, ev_t *out);
fiscal_rejected_t fifx_rejected(const ev_t *event);
uint8_t fifx_device_outcome(fifx_books_t *books, const fiscal_device_t *device);
uint8_t fifx_report_outcome(fifx_books_t *books, const fiscal_report_t *report);
bool fifx_add_device(fifx_books_t *books, const fiscal_device_t *device);
bool fifx_put_report(fifx_books_t *books, const fiscal_report_t *report);
monthend_close_t fifx_closing(int32_t month_first);
bool fifx_close_month(fifx_books_t *books, int32_t month_first);
bool fifx_reopen_month(fifx_books_t *books, int32_t month_first);

sales_receipt_t fifx_receipt(const fifx_sale_t *sale);
bool fifx_put_sale(sales_slice_t *sales, const fifx_sale_t *sale);
fifx_sale_t fifx_sale(uint32_t receipt, int32_t night, uint8_t reg, int32_t card_cents, int32_t tip_cents);
#endif

#ifndef CLOSETOOL_SRC_PNL_H
#define CLOSETOOL_SRC_PNL_H

#include "systems/club/books/closetool/src/closetool_internal.h"

enum {
    CLOSETOOL_PNL_UNCLASSIFIED = 0,
    CLOSETOOL_PNL_CLASS_SLOTS = MONTHEND_CLASSES + 1,
    CLOSETOOL_PNL_UNDOCUMENTED = 3,
    CLOSETOOL_PNL_REGISTERS = 3
};

typedef enum {
    CLOSETOOL_FROM_REPORTS = 1,
    CLOSETOOL_FROM_ZSUMS = 2,
    CLOSETOOL_FROM_PRINTED = 4,
    CLOSETOOL_FROM_RECEIPTS = 8
} closetool_sales_from_t;

typedef struct {
    int64_t sales;
    int64_t tips;
    int64_t purchases[CLOSETOOL_PNL_CLASS_SLOTS];
    int64_t fees;
    int64_t salaries;
    int64_t contributions;
    int64_t other_taxes;
    int64_t vat_paid;
    int64_t undocumented[CLOSETOOL_PNL_UNDOCUMENTED];
    uint32_t unclassified_eiks;
    uint32_t fee_invoices;
    uint32_t not_counted;
    uint8_t sales_from[CLOSETOOL_PNL_REGISTERS];
    uint8_t reserved;
} closetool_pnl_t;

int32_t closetool_invoice_month(const invoices_record_t *record);
uint8_t closetool_invoice_class(const closetool_run_t *run, const invoices_record_t *record);
bool closetool_counted_invoice(const closetool_run_t *run, uint32_t invoice, int32_t month);
bool closetool_pnl_sums(closetool_run_t *run, int32_t month, closetool_pnl_t *out);
int64_t closetool_pnl_result(const closetool_pnl_t *pnl);
bool closetool_put_pnl_notes(core_buf_t *text, closetool_run_t *run, int32_t month, const closetool_pnl_t *pnl,
                             bool real);
#endif

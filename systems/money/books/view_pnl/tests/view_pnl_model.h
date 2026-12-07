#ifndef SYSTEMS_MONEY_BOOKS_VIEW_PNL_TESTS_VIEW_PNL_MODEL_H
#define SYSTEMS_MONEY_BOOKS_VIEW_PNL_TESTS_VIEW_PNL_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/money/books/view_pnl/view_pnl.h"

enum { MODEL_TEXT_BYTES = 65536, MODEL_CLASSES = 10, MODEL_REGISTERS = 3, MODEL_SEEN_CAP = 512 };

typedef struct model_state {
    const monthend_months *months;
    const recon_matches *matches;
    const fiscal_book *fiscal;
    const money_invoices_slice *invoices;
    const money_sales_shared_sales *sales;
    const money_venue_venue *venue;
    const money_bank_bank *bank;
    const bankbook_book *book;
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

typedef struct model_text {
    char *text;
    size_t used;
} model_text;

typedef struct model_figures {
    int64_t sales;
    int64_t tips;
    int64_t purchases[MODEL_CLASSES];
    int64_t fees;
    int64_t salaries;
    int64_t contributions;
    int64_t other_taxes;
    int64_t vat;
    int64_t undocumented[3];
    uint32_t eiks;
    uint32_t fee_invoices;
    uint32_t not_counted;
    uint8_t from[MODEL_REGISTERS];
    uint8_t reserved[1];
} model_figures;

model_reply view_pnl_model_answered(const model_state *state, const model_call *call);
model_reply view_pnl_model_month(const model_state *state, const books_answered *answered);
model_reply model_class(const model_state *state, const books_answered *answered, core_str_t eik);

void view_pnl_model_put(model_text *out, const char *text);
void model_put_cents(model_text *out, int64_t cents);
void view_pnl_model_put_number(model_text *out, uint64_t value);
void model_put_month(model_text *out, int64_t day);
int64_t model_add(int64_t first, int64_t second);
int64_t model_negate(int64_t value);
int64_t model_sub(int64_t first, int64_t second);
size_t model_eik_length(const money_invoices_record *record);
uint8_t model_class_of(const model_state *state, const money_invoices_record *record);
bool model_counted(const model_state *state, uint32_t invoice, int32_t month);
bool view_pnl_model_euro(const money_invoices_record *record, bool gross, int64_t *euro);
void model_figures_of(const model_state *state, int32_t month, model_figures *figures);
char *model_buffer(void);
void model_rows(model_text *out, uint8_t view, const model_figures *figures);
void model_notes(const model_state *state, model_text *out, const books_answered *answered, const model_figures *figures);

#endif

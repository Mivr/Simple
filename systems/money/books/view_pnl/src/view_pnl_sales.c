#include <string.h>

#include "systems/money/books/view_pnl/src/view_pnl_glue.h"

static const books_fiscal_report_set *view_pnl_report(const fiscal_book *book, fiscal_key key, uint8_t kind, uint8_t source) {
    key.kind = kind;
    key.source = source;
    return fiscal_report(book, &key);
}

static uint8_t view_pnl_device_sources(const fiscal_book *book, uint8_t device, int32_t month, uint8_t mirror) {
    fiscal_key key = {.month_day = month, .currency = FISCAL_EURO, .device = device};
    bool printed = view_pnl_report(book, key, BOOKS_REPORT_VAT, BOOKS_REPORT_PRINTED) != NULL ||
                   view_pnl_report(book, key, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_PRINTED) != NULL;
    bool summed = view_pnl_report(book, key, BOOKS_REPORT_VAT, BOOKS_REPORT_ZSUM) != NULL;
    uint8_t from = 0;
    if (mirror == BOOKS_MIRROR_POS && printed) from |= VIEW_PNL_FROM_REPORTS;
    if (mirror != BOOKS_MIRROR_POS && summed) from |= VIEW_PNL_FROM_ZSUMS;
    if (mirror != BOOKS_MIRROR_POS && !summed && printed) from |= VIEW_PNL_FROM_PRINTED;
    return from;
}

static uint8_t view_pnl_sources_of(const fiscal_book *book, uint8_t register_kind, int32_t month) {
    const books_fiscal_device_set *record;
    uint8_t from = 0;
    for (uint8_t device = 1; (record = fiscal_device(book, device)) != NULL; device++) {
        if (record->register_kind != register_kind || !fiscal_active(book, device, month)) continue;
        from |= view_pnl_device_sources(book, device, month, record->mirror);
    }
    return from;
}

static int64_t view_pnl_net_of(const fiscal_register_month *month) {
    int64_t net = view_pnl_sum(month->vat[FISCAL_GROUP_B], month->vat[FISCAL_GROUP_V]);
    net = view_pnl_sum(net, month->vat[FISCAL_GROUP_G]);
    return view_pnl_sub(net, month->vat[FISCAL_VAT_TOTAL]);
}

void view_pnl_add_sales(const view_pnl_inputs *reads, int32_t month, view_pnl_figures *figures) {
    for (uint8_t register_kind = BOOKS_REGISTER_DOOR; register_kind <= BOOKS_REGISTER_OTHER; register_kind++) {
        fiscal_month asked = {.month_day = month, .register_kind = register_kind};
        fiscal_register_month held;
        int64_t net;
        if (!fiscal_register_month_of(reads->fiscal, reads->sales, &asked, &held)) continue;
        net = view_pnl_net_of(&held);
        figures->sales = view_pnl_sum(figures->sales, net);
        figures->tips = view_pnl_sum(figures->tips, held.vat[FISCAL_GROUP_A]);
        if (net == 0 && held.vat[FISCAL_GROUP_A] == 0) continue;
        figures->sales_from[register_kind - 1u] = view_pnl_sources_of(reads->fiscal, register_kind, month);
        if (held.from_receipts != 0u) figures->sales_from[register_kind - 1u] |= VIEW_PNL_FROM_RECEIPTS;
    }
}

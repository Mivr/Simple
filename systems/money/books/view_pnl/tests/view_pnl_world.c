#include "systems/money/books/view_pnl/tests/view_pnl_world.h"

#include <stddef.h>

#include "systems/money/books/view_pnl/tests/view_pnl_bench.h"

enum { FILLER_INVOICES = 1287, PERSON = 41 };

typedef struct world_bill {
    uint16_t currency;
    uint8_t kind;
    int32_t gross;
    int32_t net;
    const char *eik;
} world_bill;

typedef struct world_class {
    const char *eik;
    uint8_t class_kind;
} world_class;

static const world_bill bills[] = {
    {VP_USD, INVOICES_KIND_INVOICE, 12000, 10000, NULL},
    {VP_EUR, INVOICES_KIND_INVOICE, 420000, 350000, "204000028"},
    {VP_EUR, INVOICES_KIND_INVOICE, 4210, 3508, "204000074"},
    {VP_EUR, INVOICES_KIND_INVOICE, 374440, 312033, "204000028"},
    {VP_EUR, INVOICES_KIND_CREDIT_NOTE, 60000, 50000, "204000028"},
    {VP_EUR, INVOICES_KIND_INVOICE, 250000, 250000, "204000035"},
    {VP_EUR, INVOICES_KIND_INVOICE, 162000, 135000, "204000010"},
    {VP_EUR, INVOICES_KIND_INVOICE, 54154, 45128, "204000042"},
    {VP_EUR, INVOICES_KIND_INVOICE, 13488, 11240, "204000050"},
    {VP_EUR, INVOICES_KIND_INVOICE, 12000, 10000, "204000067"},
};

static const world_class classes[] = {
    {"204000028", BOOKS_CLASS_STOCK}, {"204000035", BOOKS_CLASS_RENT}, {"204000010", BOOKS_CLASS_SECURITY},
    {"204000042", BOOKS_CLASS_SERVICES}, {"204000074", BOOKS_CLASS_FEES},
};

static bool seed_invoices(void) {
    vp_invoices()->n_records = FILLER_INVOICES;
    for (size_t place = 0; place < sizeof bills / sizeof bills[0]; place++) {
        vp_invoice_seed seed = {.kind = bills[place].kind, .currency = bills[place].currency, .net_cents = bills[place].net,
                                .gross_cents = bills[place].gross, .issued_day = "2026-11-10", .eik = bills[place].eik,
                                .supplier = "Example Supplier Ltd"};
        if (vp_invoice(&seed) != FILLER_INVOICES + 1u + place) return false;
    }
    for (size_t place = 0; place < sizeof classes / sizeof classes[0]; place++) {
        if (!vp_class(classes[place].eik, classes[place].class_kind)) return false;
    }
    return true;
}

static bool seed_money(void) {
    const char *month = "2026-11-01";
    return vp_reason(month, BOOKS_REASON_FEE, 0, 5393) != 0 && vp_reason(month, BOOKS_REASON_FEE, 0, 5393) != 0 &&
           vp_invoice_member(month, FILLER_INVOICES + 3u, 4210) != 0 &&
           vp_reason(month, BOOKS_REASON_SALARY, 0, 150000) != 0 &&
           vp_reason(month, BOOKS_REASON_CONTRIBUTIONS, 0, 48000) != 0 &&
           vp_reason(month, BOOKS_REASON_OTHER_TAX, 0, 3500) != 0 && vp_reason(month, BOOKS_REASON_VAT, 0, 231000) != 0 &&
           vp_reason(month, BOOKS_REASON_UNDOCUMENTED, BOOKS_UNDOCUMENTED_SHIFT_PAY, 108000) != 0 &&
           vp_reason(month, BOOKS_REASON_UNDOCUMENTED, BOOKS_UNDOCUMENTED_SHIFT_PAY, 108000) != 0 &&
           vp_reason(month, BOOKS_REASON_UNDOCUMENTED, BOOKS_UNDOCUMENTED_PURCHASE, 18450) != 0;
}

bool world_bar_and_door(void) {
    static const int64_t bar_payments[BOOKS_AMOUNTS] = {645500, 910540, 0, 1556040, 0};
    static const int64_t bar_vat[BOOKS_AMOUNTS] = {182040, 1374000, 0, 0, 229000};
    static const int64_t door_payments[BOOKS_AMOUNTS] = {1200000, 0, 0, 1200000, 0};
    static const int64_t door_vat[BOOKS_AMOUNTS] = {0, 1200000, 0, 0, 200000};
    uint8_t bar = vp_device(BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, "2025-06-01");
    uint8_t door = vp_device(BOOKS_REGISTER_DOOR, BOOKS_MIRROR_NONE, "2026-02-01");
    vp_report_seed reports[] = {
        {bar, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_PRINTED, "2026-11-01", bar_payments},
        {bar, BOOKS_REPORT_VAT, BOOKS_REPORT_PRINTED, "2026-11-01", bar_vat},
        {door, BOOKS_REPORT_PAYMENTS, BOOKS_REPORT_ZSUM, "2026-11-01", door_payments},
        {door, BOOKS_REPORT_VAT, BOOKS_REPORT_ZSUM, "2026-11-01", door_vat},
    };
    if (bar == 0 || door == 0) return false;
    for (size_t place = 0; place < sizeof reports / sizeof reports[0]; place++) {
        if (!vp_report(&reports[place])) return false;
    }
    return true;
}

static bool seed_nights(void) {
    static const char *const nights[] = {"2026-11-07", "2026-11-14", "2026-11-21", "2026-11-28"};
    for (size_t place = 0; place < sizeof nights / sizeof nights[0]; place++) {
        if (!vp_shift(nights[place], PERSON, 98500)) return false;
    }
    return vp_receipt("2026-11-14", BOOKS_REGISTER_BAR, 645500, 910540) && vp_bank_night("2026-11-14", 912040, 0);
}

bool world_worked_month(void) {
    return vp_open() && seed_invoices() && seed_money() && world_bar_and_door() && seed_nights();
}

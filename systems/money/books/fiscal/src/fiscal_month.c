#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/fiscal/src/fiscal_glue.h"

typedef struct fiscal_mirrored {
    int64_t sums[FISCAL_KINDS][BOOKS_AMOUNTS];
    bool complete[FISCAL_KINDS];
    unsigned devices;
} fiscal_mirrored;

static void add_figures(int64_t sum[], const int64_t figures[]) {
    for (size_t index = 0; index < BOOKS_AMOUNTS; index++) sum[index] = fiscal_sum(sum[index], figures[index]);
}

static int64_t *figures_of(fiscal_register_month *result, unsigned kind_index) {
    return kind_index == 0 ? result->payments : result->vat;
}

static void month_kind(const fiscal_book *book, fiscal_key *key, fiscal_register_month *result,
                       fiscal_mirrored *mirrored) {
    unsigned kind_index = (unsigned)(key->kind - BOOKS_REPORT_PAYMENTS);
    bool is_mirrored = fiscal_device(book, key->device)->mirror == BOOKS_MIRROR_POS;
    const books_fiscal_report_set *printed;
    const books_fiscal_report_set *zsum;
    key->source = BOOKS_REPORT_PRINTED;
    printed = fiscal_report(book, key);
    key->source = BOOKS_REPORT_ZSUM;
    zsum = fiscal_report(book, key);
    if (is_mirrored && printed == NULL) mirrored->complete[kind_index] = false;
    if (is_mirrored && printed != NULL) add_figures(mirrored->sums[kind_index], printed->amounts);
    if (!is_mirrored && (zsum != NULL || printed != NULL)) {
        add_figures(figures_of(result, kind_index), zsum != NULL ? zsum->amounts : printed->amounts);
    }
}

static void month_device(const fiscal_book *book, fiscal_key *key, fiscal_register_month *result,
                         fiscal_mirrored *mirrored) {
    if (fiscal_device(book, key->device)->mirror == BOOKS_MIRROR_POS) mirrored->devices++;
    for (uint8_t kind = BOOKS_REPORT_PAYMENTS; kind <= BOOKS_REPORT_VAT; kind++) {
        key->kind = kind;
        month_kind(book, key, result, mirrored);
    }
}

static void receipt_figures(const fiscal_expected *expected, unsigned kind_index, int64_t figures[]) {
    memset(figures, 0, sizeof(int64_t) * BOOKS_AMOUNTS);
    if (kind_index == 0) {
        figures[FISCAL_PAY_CASH] = expected->cash_cents;
        figures[FISCAL_PAY_CARD] = expected->card_cents;
        figures[FISCAL_PAY_OTHER] = expected->other_cents;
        figures[FISCAL_PAY_TOTAL] = expected->total_cents;
        figures[FISCAL_PAY_STORNO] = expected->refund_cents;
        return;
    }
    figures[FISCAL_GROUP_A] = expected->turnover_cents[FISCAL_GROUP_A];
    figures[FISCAL_GROUP_B] = expected->turnover_cents[FISCAL_GROUP_B];
    figures[FISCAL_VAT_TOTAL] = fiscal_group_vat(expected->turnover_cents[FISCAL_GROUP_B], FISCAL_RATE_STANDARD);
}

static bool receipts_seen(const fiscal_expected *expected) {
    return expected->cash_cents != 0 || expected->card_cents != 0 || expected->other_cents != 0 ||
           expected->refund_cents != 0;
}

static void settle_mirrored(const fiscal_expected *expected, const fiscal_mirrored *mirrored,
                            fiscal_register_month *result) {
    for (unsigned kind_index = 0; kind_index < FISCAL_KINDS; kind_index++) {
        int64_t receipts[BOOKS_AMOUNTS];
        bool use_receipts =
            mirrored->devices > 0 ? !mirrored->complete[kind_index] : result->devices == 0 && receipts_seen(expected);
        if (!use_receipts) {
            add_figures(figures_of(result, kind_index), mirrored->sums[kind_index]);
            continue;
        }
        receipt_figures(expected, kind_index, receipts);
        add_figures(figures_of(result, kind_index), receipts);
        result->from_receipts = 1;
    }
}

static void take_devices(const fiscal_book *book, int32_t month_day, fiscal_register_month *result,
                         fiscal_mirrored *mirrored) {
    for (uint32_t position = 0; position < fiscal_devices_used(book); position++) {
        fiscal_key key = {.month_day = month_day, .currency = FISCAL_EURO, .device = (uint8_t)(position + 1u)};
        if (book->devices[position].register_kind != result->register_kind) continue;
        if (!fiscal_active(book, key.device, month_day)) continue;
        if (result->devices < UINT8_MAX) result->devices++;
        month_device(book, &key, result, mirrored);
    }
}

bool fiscal_register_month_of(const fiscal_book *book, const money_sales_shared_sales *sales,
                              const fiscal_month *month, fiscal_register_month *result) {
    fiscal_mirrored mirrored;
    fiscal_expected expected;
    if (result != NULL) memset(result, 0, sizeof *result);
    if (book == NULL || sales == NULL || month == NULL || result == NULL) return false;
    if (!fiscal_register_ok(month->register_kind) || !fiscal_month_ok(month->month_day)) return false;
    if (!fiscal_receipts_of(sales, month, &expected)) return false;
    memset(&mirrored, 0, sizeof mirrored);
    mirrored.complete[0] = true;
    mirrored.complete[1] = true;
    result->register_kind = month->register_kind;
    take_devices(book, month->month_day, result, &mirrored);
    settle_mirrored(&expected, &mirrored, result);
    return true;
}

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_devices/src/view_devices_glue.h"

bool view_devices_mirrored(const books_fiscal_device_set *record, uint8_t register_kind) {
    return record->register_kind == register_kind && record->mirror == BOOKS_MIRROR_POS;
}

bool view_devices_register_in_use(const fiscal_book *book, uint8_t register_kind, int32_t month) {
    const books_fiscal_device_set *record = NULL;
    for (uint8_t device = 1; (record = fiscal_device(book, device)) != NULL; device++) {
        if (record->register_kind == register_kind && fiscal_active(book, device, month)) return true;
    }
    return false;
}

static void view_devices_put_mirrored_line(rows *builder, const view_devices_inputs *reads, uint8_t device, int32_t month) {
    const books_fiscal_device_set *record = fiscal_device(reads->fiscal, device);
    rows_literal(builder, "  ");
    view_devices_put_label(builder, reads->fiscal, device);
    rows_literal(builder, " (");
    rows_literal(builder, view_devices_vendor_word(record->vendor));
    rows_literal(builder, ", pos ");
    rows_unsigned(builder, VIEW_DEVICES_KEY_NUMBER, record->pos_register);
    rows_literal(builder, "): ");
    view_devices_put_both_held(builder, reads, device, month);
    rows_literal(builder, ".\n");
}

void view_devices_put_comparison(rows *builder, const view_devices_inputs *reads, uint8_t register_kind, int32_t month) {
    fiscal_month asked = {.month_day = month, .register_kind = register_kind};
    view_devices_scope scope = {.reads = reads, .month = month, .register_kind = register_kind};
    fiscal_compare compare;
    if (!fiscal_compare_of(reads->fiscal, reads->sales, &asked, &compare)) {
        rows_literal(builder, "  Not available: sales.\n");
        return;
    }
    view_devices_put_figures(builder, &compare);
    rows_literal(builder, "  vat: report ");
    rows_cents(builder, VIEW_DEVICES_KEY_AMOUNT, compare.vat[FISCAL_VAT_TOTAL]);
    rows_literal(builder, ", from the groups ");
    rows_cents(builder, VIEW_DEVICES_KEY_AMOUNT, fiscal_register_groups_vat(reads->fiscal, &asked));
    rows_literal(builder, "\n");
    view_devices_put_verdict(builder, &scope, &compare);
}

void view_devices_put_register_block(rows *builder, const view_devices_inputs *reads, uint8_t register_kind,
                                     int32_t month) {
    const fiscal_book *book = reads->fiscal;
    const books_fiscal_device_set *record = NULL;
    bool mirrored = false;
    rows_literal(builder, view_devices_register_title(register_kind));
    rows_literal(builder, ":\n");
    for (uint8_t device = 1; (record = fiscal_device(book, device)) != NULL; device++) {
        if (!view_devices_mirrored(record, register_kind) || !fiscal_active(book, device, month)) continue;
        view_devices_put_mirrored_line(builder, reads, device, month);
        mirrored = true;
    }
    if (mirrored) view_devices_put_comparison(builder, reads, register_kind, month);
    for (uint8_t device = 1; (record = fiscal_device(book, device)) != NULL; device++) {
        if (record->register_kind != register_kind || record->mirror == BOOKS_MIRROR_POS) continue;
        if (fiscal_active(book, device, month)) view_devices_put_outside_device(builder, reads, device, month);
    }
}

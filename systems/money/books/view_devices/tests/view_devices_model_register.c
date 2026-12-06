#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_devices/tests/view_devices_model.h"

typedef struct problems {
    bool any;
} problems;

static void problem(problems *state, const char *first, const char *later) {
    model_put(state->any ? later : first);
    state->any = true;
}

bool model_in_use(const model_state *state, uint8_t register_kind, int32_t month) {
    const books_fiscal_device_set *record;
    for (uint8_t device = 1; (record = fiscal_device(state->fiscal, device)) != NULL; device++) {
        if (record->register_kind == register_kind && fiscal_active(state->fiscal, device, month)) return true;
    }
    return false;
}

static const books_fiscal_report_set *shown_report(const model_state *state, uint8_t device, uint8_t kind, int32_t month) {
    static const uint8_t sources[2] = {2, 1};
    static const uint16_t currencies[2] = {978, 975};
    for (int source = 0; source < 2; source++) {
        for (int currency = 0; currency < 2; currency++) {
            fiscal_key key = {.month_day = month, .currency = currencies[currency], .device = device, .kind = kind,
                              .source = sources[source]};
            const books_fiscal_report_set *report = fiscal_report(state->fiscal, &key);
            if (report != NULL) return report;
        }
    }
    return NULL;
}

static void put_payments(const books_fiscal_report_set *report) {
    static const char *const names[5] = {"cash ", ", card ", ", other ", ", total ", ", storno "};
    model_put("    payments: ");
    for (int index = 0; index < 5; index++) {
        model_put(names[index]);
        model_cents(report->amounts[index]);
    }
    model_put("\n");
}

static void put_vat(const books_fiscal_report_set *report) {
    static const char *const letters[4] = {"A", "B", "V", "G"};
    model_put("    vat: ");
    for (int index = 0; index < 4; index++) {
        model_put(letters[index]);
        model_put(" ");
        model_cents(report->amounts[index]);
        model_put(" at ");
        model_rate(report->rates[index]);
        model_put(" %, ");
    }
    model_put("VAT ");
    model_cents(report->amounts[4]);
    model_put("\n");
}

static int largest(const int64_t *values, int64_t *biggest) {
    int found = 5;
    for (int index = 0; index < 5; index++) {
        if (model_magnitude(values[index]) <= model_magnitude(*biggest)) continue;
        *biggest = values[index];
        found = index;
    }
    return found;
}

static void put_verdict(const fiscal_device_check *check) {
    int64_t biggest = 0;
    int payments_at;
    int vat_at;
    model_put("; printed: ");
    if ((check->held & 5u) == 0u) {
        model_put("none");
        return;
    }
    if (check->printed_agrees != 0u) {
        model_put("agrees");
        return;
    }
    payments_at = largest(check->payments_difference, &biggest);
    vat_at = largest(check->vat_difference, &biggest);
    model_put("differs by ");
    model_cents(biggest);
    model_put(" on ");
    model_put(vat_at < 5 ? model_figure(2, (uint8_t)vat_at) : model_figure(1, (uint8_t)payments_at));
}

static bool differs(const int64_t *values) {
    for (int index = 0; index < 5; index++) {
        if (model_magnitude(values[index]) > 100) return true;
    }
    return false;
}

static void put_zsum_checks(problems *state, const fiscal_device_check *check) {
    if (check->z_gap != 0u) {
        problem(state, "    ", "; ");
        model_put("Z gap: previous month ended at ");
        model_u64(check->previous_last_z);
    }
    if ((check->held & 2u) == 0u) problem(state, "    ", "; "), model_put("missing: payments Z sum");
    if ((check->held & 8u) == 0u) problem(state, "    ", "; "), model_put("missing: vat Z sum");
}

static void put_checks(const fiscal_device_check *check) {
    problems state = {false};
    put_zsum_checks(&state, check);
    if ((check->held & 12u) != 0u && check->vat_ok == 0u) problem(&state, "    ", "; "), model_put("the groups' VAT does not add up");
    if ((check->held & 1u) != 0u && differs(check->payments_difference)) {
        problem(&state, "    ", "; ");
        model_put("printed payments differs from the Z sum");
    }
    if ((check->held & 4u) != 0u && differs(check->vat_difference)) {
        problem(&state, "    ", "; ");
        model_put("printed vat differs from the Z sum");
    }
    model_put(state.any ? "\n" : "    ok\n");
}

static void outside_device(const model_state *state, uint8_t device, int32_t month) {
    const books_fiscal_device_set *record = fiscal_device(state->fiscal, device);
    const books_fiscal_report_set *payments = shown_report(state, device, 1, month);
    const books_fiscal_report_set *vat = shown_report(state, device, 2, month);
    fiscal_device_check check;
    bool checked = fiscal_device_check_of(state->fiscal, device, month, &check);
    model_put("  ");
    model_device_label(state, device);
    model_put(" (");
    model_put(model_vendor(record->vendor));
    model_put(", not mirrored): ");
    model_both_held(state, device, month);
    if (checked) put_verdict(&check);
    model_put(".\n");
    if (payments != NULL) put_payments(payments);
    if (vat != NULL) put_vat(vat);
    if (checked) put_checks(&check);
}

static void put_mirrored(const model_state *state, uint8_t device, int32_t month) {
    const books_fiscal_device_set *record = fiscal_device(state->fiscal, device);
    model_put("  ");
    model_device_label(state, device);
    model_put(" (");
    model_put(model_vendor(record->vendor));
    model_put(", pos ");
    model_u64(record->pos_register);
    model_put("): ");
    model_both_held(state, device, month);
    model_put(".\n");
}

static int64_t receipts_of(const fiscal_expected *expected, uint8_t kind, int index) {
    if (kind == 1u) {
        const int64_t payments[5] = {expected->cash_cents, expected->card_cents, expected->other_cents, expected->total_cents,
                                     expected->refund_cents};
        return payments[index];
    }
    return index < 4 ? expected->turnover_cents[index] : 0;
}

static void put_rows(const fiscal_compare *compare) {
    for (uint8_t kind = 1; kind <= 2u; kind++) {
        const int64_t *reports = kind == 1u ? compare->payments : compare->vat;
        const int64_t *difference = kind == 1u ? compare->payments_difference : compare->vat_difference;
        for (int index = 0; index < (kind == 1u ? 5 : 4); index++) {
            model_put("  ");
            model_put(model_figure(kind, (uint8_t)index));
            model_put(": reports ");
            model_cents(reports[index]);
            model_put(", receipts ");
            model_cents(receipts_of(&compare->expected, kind, index));
            model_put(", difference ");
            model_cents(difference[index]);
            model_put("\n");
        }
    }
}

static void put_unlisted(const model_state *state, problems *found, const fiscal_month *asked, bool scans) {
    const books_fiscal_device_set *record;
    uint8_t register_kind = asked->register_kind;
    int32_t month = asked->month_day;
    for (uint8_t device = 1; (record = fiscal_device(state->fiscal, device)) != NULL; device++) {
        if (record->register_kind != register_kind || record->mirror != BOOKS_MIRROR_POS) continue;
        if (!fiscal_active(state->fiscal, device, month)) continue;
        for (uint8_t kind = 1; kind <= 2u; kind++) {
            fiscal_key key = {.month_day = month, .currency = 978, .device = device, .kind = kind, .source = 1};
            const books_fiscal_report_set *report = fiscal_report(state->fiscal, &key);
            if (scans ? (report == NULL || report->file != 0u) : report != NULL) continue;
            problem(found, "  ", "; ");
            model_put(scans ? "no scan: " : "missing: ");
            model_device_label(state, device);
            model_put(" ");
            model_put(model_kind(kind));
            model_put(" report");
        }
    }
}

static bool leva_printed(const model_state *state, uint8_t register_kind, int32_t month) {
    const books_fiscal_device_set *record;
    for (uint8_t device = 1; (record = fiscal_device(state->fiscal, device)) != NULL; device++) {
        if (record->register_kind != register_kind || record->mirror != BOOKS_MIRROR_POS) continue;
        for (uint8_t kind = 1; kind <= 2u; kind++) {
            fiscal_key key = {.month_day = month, .currency = 975, .device = device, .kind = kind, .source = 1};
            if (fiscal_report(state->fiscal, &key) != NULL) return fiscal_active(state->fiscal, device, month);
        }
    }
    return false;
}

static void put_differences(problems *found, const fiscal_compare *compare) {
    bool listed = false;
    for (uint8_t kind = 1; kind <= 2u; kind++) {
        const int64_t *difference = kind == 1u ? compare->payments_difference : compare->vat_difference;
        for (int index = 0; index < (kind == 1u ? 5 : 4); index++) {
            if (model_magnitude(difference[index]) <= 100) continue;
            if (!listed) problem(found, "  ", "; ");
            model_put(listed ? ", " : "differences above 1.00 EUR: ");
            listed = true;
            model_put(model_figure(kind, (uint8_t)index));
            model_put(" ");
            model_cents(difference[index]);
        }
    }
}

static void comparison(const model_state *state, uint8_t register_kind, int32_t month) {
    fiscal_month asked = {.month_day = month, .register_kind = register_kind};
    problems found = {false};
    fiscal_compare compare;
    if (!fiscal_compare_of(state->fiscal, state->sales, &asked, &compare)) {
        model_put("  Not available: sales.\n");
        return;
    }
    put_rows(&compare);
    model_put("  vat: report ");
    model_cents(compare.vat[4]);
    model_put(", from the groups ");
    model_cents(fiscal_register_groups_vat(state->fiscal, &asked));
    model_put("\n");
    put_differences(&found, &compare);
    put_unlisted(state, &found, &asked, false);
    put_unlisted(state, &found, &asked, true);
    if (leva_printed(state, register_kind, month)) problem(&found, "  ", "; "), model_put("printed in BGN: shown, not compared");
    if (compare.has_vat != 0u && compare.vat_ok == 0u) problem(&found, "  ", "; "), model_put("the groups' VAT does not add up");
    model_put(found.any ? "\n" : "  ok\n");
}

void model_register_block(const model_state *state, uint8_t register_kind, int32_t month) {
    const books_fiscal_device_set *record;
    bool mirrored = false;
    model_put(model_title(register_kind));
    model_put(":\n");
    for (uint8_t device = 1; (record = fiscal_device(state->fiscal, device)) != NULL; device++) {
        if (record->register_kind != register_kind || record->mirror != BOOKS_MIRROR_POS) continue;
        if (!fiscal_active(state->fiscal, device, month)) continue;
        put_mirrored(state, device, month);
        mirrored = true;
    }
    if (mirrored) comparison(state, register_kind, month);
    for (uint8_t device = 1; (record = fiscal_device(state->fiscal, device)) != NULL; device++) {
        if (record->register_kind != register_kind || record->mirror == BOOKS_MIRROR_POS) continue;
        if (fiscal_active(state->fiscal, device, month)) outside_device(state, device, month);
    }
}

static void put_waiting(const model_state *state, int32_t month) {
    const fiscal_book *book = state->fiscal;
    const char *separator = "Figures waiting for a person's check: ";
    for (uint32_t position = 0; position < book->n_reports && position < 1024u; position++) {
        const books_fiscal_report_set *report = &book->reports[position];
        const char *join = ": ";
        if (report->month_day != month || report->review == 0u || (report->flags & 1u) != 0u) continue;
        model_put(separator);
        separator = "; ";
        model_device_label(state, report->device);
        model_put(" ");
        model_put(model_kind(report->kind));
        for (uint8_t index = 0; index < 5u; index++) {
            if ((report->review & (1u << index)) == 0u) continue;
            model_put(join);
            model_put(model_figure(report->kind, index));
            join = ", ";
        }
    }
    model_put(separator[0] == ';' ? ".\n" : "No figures wait for a check.\n");
}

void model_month_tool(const model_state *state, const books_answered *answered) {
    int32_t month = answered->month_day;
    bool any = false;
    bool all_ok = true;
    for (uint8_t register_kind = 1; register_kind <= 3u; register_kind++) {
        fiscal_month asked = {.month_day = month, .register_kind = register_kind};
        fiscal_compare compare;
        if (!model_in_use(state, register_kind, month)) continue;
        any = true;
        if (!fiscal_compare_of(state->fiscal, state->sales, &asked, &compare) || compare.in_order == 0u) all_ok = false;
    }
    model_put("Fiscal reports ");
    model_month(month);
    if (!any) {
        model_put(": no fiscal device was in use.\n");
        return;
    }
    model_put(all_ok ? ": ok.\n" : ": not ok.\n");
    model_put("The VAT split from receipts assumes the tip line is the only group A item.\n");
    for (uint8_t register_kind = 1; register_kind <= 3u; register_kind++) {
        if (model_in_use(state, register_kind, month)) model_register_block(state, register_kind, month);
    }
    put_waiting(state, month);
}

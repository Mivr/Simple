#include "systems/club/books/closetool/src/closetool_internal.h"

static const char *const separator_after_first = "; ";

typedef struct {
    core_buf_t *text;
    bool any;
} closetool_problems_t;

int64_t closetool_groups_vat(const fiscal_report_t *report) {
    int64_t sum = 0;
    size_t group;
    for (group = 0; group < FISCAL_RATES; group++) {
        int64_t size = closetool_magnitude(report->amounts[group]);
        int64_t divisor = (int64_t)FISCAL_RATE_SCALE + report->rates[group];
        int64_t vat = (size * report->rates[group] * 2 + divisor) / (2 * divisor);
        sum += report->amounts[group] < 0 ? -vat : vat;
    }
    return sum;
}

bool closetool_register_in_use(const closetool_run_t *run, uint8_t register_kind, int32_t month) {
    const fiscal_device_t *record;
    uint8_t device;
    for (device = 1; (record = fiscal_device(run->fiscal, device)) != NULL; device++) {
        if (record->register_kind == register_kind && fiscal_active(run->fiscal, device, month)) return true;
    }
    return false;
}

static void problem(closetool_problems_t *problems) {
    closetool_put(problems->text, problems->any ? separator_after_first : "  ");
    problems->any = true;
}

static void put_mirrored_line(core_buf_t *text, const closetool_run_t *run, uint8_t device, int32_t month) {
    const fiscal_device_t *record = fiscal_device(run->fiscal, device);
    closetool_put(text, "  ");
    closetool_put_device_label(text, run, device);
    closetool_put(text, " (");
    closetool_put(text, closetool_vendor_word(record->vendor));
    closetool_put(text, ", pos ");
    core_buf_put_u64(text, record->pos_register);
    closetool_put(text, "): ");
    closetool_put_both_held(text, run, device, month);
    closetool_put_line(text, ".");
}

static void put_compared(core_buf_t *text, const char *figure, int64_t reports, int64_t receipts, int64_t difference) {
    closetool_put(text, "  ");
    closetool_put(text, figure);
    closetool_put(text, ": reports ");
    closetool_put_amount(text, reports);
    closetool_put(text, ", receipts ");
    closetool_put_amount(text, receipts);
    closetool_put(text, ", difference ");
    closetool_put_amount(text, difference);
    core_buf_put_char(text, '\n');
}

static int64_t expected_of(const fiscal_expected_t *expected, uint8_t kind, uint8_t index) {
    const int64_t payments[FISCAL_AMOUNTS] = {expected->cash_cents, expected->card_cents, expected->other_cents,
                                              expected->total_cents, expected->refund_cents};
    if (kind == FISCAL_REPORT_PAYMENTS) return payments[index];
    return index < FISCAL_RATES ? expected->turnover_cents[index] : 0;
}

static void put_differences(closetool_problems_t *problems, const fiscal_compare_t *compare) {
    uint8_t kind, index;
    bool listed = false;
    for (kind = FISCAL_REPORT_PAYMENTS; kind <= FISCAL_REPORT_VAT; kind++) {
        const int64_t *difference = kind == FISCAL_REPORT_PAYMENTS ? compare->payments_difference : compare->vat_difference;
        uint8_t count = kind == FISCAL_REPORT_PAYMENTS ? FISCAL_AMOUNTS : FISCAL_RATES;
        for (index = 0; index < count; index++) {
            if (closetool_magnitude(difference[index]) <= FISCAL_TOLERANCE_CENTS) continue;
            if (!listed) problem(problems);
            closetool_put(problems->text, listed ? ", " : "differences above 1.00 EUR: ");
            listed = true;
            closetool_put(problems->text, closetool_figure_word(kind, index));
            core_buf_put_char(problems->text, ' ');
            closetool_put_amount(problems->text, difference[index]);
        }
    }
}

static void put_device_problems(closetool_problems_t *problems, const closetool_run_t *run, uint8_t register_kind,
                                int32_t month, bool scans) {
    const fiscal_device_t *record;
    uint8_t device, kind;
    for (device = 1; (record = fiscal_device(run->fiscal, device)) != NULL; device++) {
        if (record->register_kind != register_kind || record->mirror != FISCAL_MIRROR_POS) continue;
        if (!fiscal_active(run->fiscal, device, month)) continue;
        for (kind = FISCAL_REPORT_PAYMENTS; kind <= FISCAL_REPORT_VAT; kind++) {
            const fiscal_report_t *report =
                fiscal_report(run->fiscal, device, kind, month, CLOSETOOL_EUR, FISCAL_SOURCE_PRINTED);
            if (scans ? report == NULL || report->file != 0 : report != NULL) continue;
            problem(problems);
            closetool_put(problems->text, scans ? "no scan: " : "missing: ");
            closetool_put_device_label(problems->text, run, device);
            core_buf_put_char(problems->text, ' ');
            closetool_put(problems->text, closetool_kind_word(kind));
            closetool_put(problems->text, " report");
        }
    }
}

static bool printed_in_leva(const closetool_run_t *run, uint8_t register_kind, int32_t month) {
    const fiscal_device_t *record;
    uint8_t device, kind;
    for (device = 1; (record = fiscal_device(run->fiscal, device)) != NULL; device++) {
        if (record->register_kind != register_kind || record->mirror != FISCAL_MIRROR_POS) continue;
        for (kind = FISCAL_REPORT_PAYMENTS; kind <= FISCAL_REPORT_VAT; kind++) {
            if (fiscal_report(run->fiscal, device, kind, month, CLOSETOOL_BGN, FISCAL_SOURCE_PRINTED) != NULL) {
                return fiscal_active(run->fiscal, device, month);
            }
        }
    }
    return false;
}

static int64_t mirrored_groups_vat(const closetool_run_t *run, uint8_t register_kind, int32_t month) {
    const fiscal_device_t *record;
    int64_t sum = 0;
    uint8_t device;
    for (device = 1; (record = fiscal_device(run->fiscal, device)) != NULL; device++) {
        const fiscal_report_t *report =
            fiscal_report(run->fiscal, device, FISCAL_REPORT_VAT, month, CLOSETOOL_EUR, FISCAL_SOURCE_PRINTED);
        if (record->register_kind != register_kind || record->mirror != FISCAL_MIRROR_POS || report == NULL) continue;
        if (fiscal_active(run->fiscal, device, month)) sum += closetool_groups_vat(report);
    }
    return sum;
}

static void put_verdict(core_buf_t *text, const closetool_run_t *run, uint8_t register_kind, int32_t month) {
    const fiscal_compare_t *compare = &run->ctx->compare;
    closetool_problems_t problems = {text, false};
    put_differences(&problems, compare);
    put_device_problems(&problems, run, register_kind, month, false);
    put_device_problems(&problems, run, register_kind, month, true);
    if (printed_in_leva(run, register_kind, month)) {
        problem(&problems);
        closetool_put(text, "printed in BGN: shown, not compared");
    }
    if (compare->has_vat && !compare->vat_ok) {
        problem(&problems);
        closetool_put(text, "the groups' VAT does not add up");
    }
    closetool_put_line(text, problems.any ? "" : "  ok");
}

static void put_comparison(core_buf_t *text, closetool_run_t *run, uint8_t register_kind, int32_t month) {
    const fiscal_compare_t *compare = &run->ctx->compare;
    uint8_t kind, index;
    if (!fiscal_compare(run->fiscal, run->sales, register_kind, month, &run->ctx->compare)) {
        closetool_put_line(text, "  Not available: sales.");
        return;
    }
    for (kind = FISCAL_REPORT_PAYMENTS; kind <= FISCAL_REPORT_VAT; kind++) {
        const int64_t *reports = kind == FISCAL_REPORT_PAYMENTS ? compare->payments : compare->vat;
        const int64_t *difference = kind == FISCAL_REPORT_PAYMENTS ? compare->payments_difference : compare->vat_difference;
        uint8_t count = kind == FISCAL_REPORT_PAYMENTS ? FISCAL_AMOUNTS : FISCAL_RATES;
        for (index = 0; index < count; index++) {
            put_compared(text, closetool_figure_word(kind, index), reports[index],
                         expected_of(&compare->expected, kind, index), difference[index]);
        }
    }
    closetool_put(text, "  vat: report ");
    closetool_put_amount(text, compare->vat[FISCAL_VAT_TOTAL]);
    closetool_put(text, ", from the groups ");
    closetool_put_amount(text, mirrored_groups_vat(run, register_kind, month));
    core_buf_put_char(text, '\n');
    put_verdict(text, run, register_kind, month);
}

void closetool_put_register_block(core_buf_t *text, closetool_run_t *run, uint8_t register_kind, int32_t month) {
    const fiscal_device_t *record;
    uint8_t device;
    bool mirrored = false;
    closetool_put(text, closetool_register_title(register_kind));
    closetool_put_line(text, ":");
    for (device = 1; (record = fiscal_device(run->fiscal, device)) != NULL; device++) {
        if (record->register_kind != register_kind || record->mirror != FISCAL_MIRROR_POS) continue;
        if (!fiscal_active(run->fiscal, device, month)) continue;
        put_mirrored_line(text, run, device, month);
        mirrored = true;
    }
    if (mirrored) put_comparison(text, run, register_kind, month);
    for (device = 1; (record = fiscal_device(run->fiscal, device)) != NULL; device++) {
        if (record->register_kind != register_kind || record->mirror == FISCAL_MIRROR_POS) continue;
        if (fiscal_active(run->fiscal, device, month)) closetool_put_outside_device(text, run, device, month);
    }
}

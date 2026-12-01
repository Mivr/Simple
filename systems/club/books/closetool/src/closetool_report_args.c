#include <string.h>

#include "systems/club/books/closetool/src/closetool_report_args.h"

static const char *const report_names[] = {"device", "month",   "kind",    "source",  "currency",
                                           "figures", "other_groups", "first_z", "last_z", "z_count",
                                           "file_id", "review", "checked"};
static const char *const kind_words[] = {"payments", "vat"};
static const char *const source_words[] = {"printed", "zsum"};
static const char *const currency_words[] = {"EUR", "BGN"};
static const uint64_t Z_MAX = 4294967295u;

static bool read_head(closetool_run_t *run, const json_value_t *args, closetool_report_args_t *out, core_buf_t *text) {
    uint8_t choice = 0;
    closetool_arg_t given = closetool_arg_device(run, args, &out->device, text);
    if (given == CLOSETOOL_ARG_BAD) return false;
    if (given == CLOSETOOL_ARG_ABSENT) return closetool_required("device", text);
    if (!closetool_month_needed(run, args, false, &out->month, text)) return false;
    given = closetool_arg_word(args, "kind", kind_words, 2, &choice);
    if (given == CLOSETOOL_ARG_BAD) return closetool_fail(text, "kind: give payments or vat.");
    if (given == CLOSETOOL_ARG_ABSENT) return closetool_required("kind", text);
    out->kind = (uint8_t)(choice + FISCAL_REPORT_PAYMENTS);
    choice = 0;
    if (closetool_arg_word(args, "source", source_words, 2, &choice) == CLOSETOOL_ARG_BAD) {
        return closetool_fail(text, "source: give printed or zsum.");
    }
    out->source = (uint8_t)(choice + FISCAL_SOURCE_PRINTED);
    choice = 0;
    if (closetool_arg_word(args, "currency", currency_words, 2, &choice) == CLOSETOOL_ARG_BAD) {
        return closetool_fail(text, "currency: give EUR or BGN.");
    }
    out->currency = choice == 0 ? CLOSETOOL_EUR : CLOSETOOL_BGN;
    return true;
}

static bool read_other_groups(const json_value_t *args, closetool_report_args_t *out, core_buf_t *text) {
    closetool_arg_t given = closetool_arg_bool(args, "other_groups", &out->other_groups, text);
    if (given == CLOSETOOL_ARG_BAD) return false;
    if (given == CLOSETOOL_ARG_GIVEN && out->kind != FISCAL_REPORT_VAT) {
        return closetool_fail(text, "other_groups: only with kind vat.");
    }
    return true;
}

static bool read_z(const json_value_t *args, closetool_report_args_t *out, core_buf_t *text) {
    uint64_t first = 0, last = 0, count = 0;
    if (closetool_arg_whole(args, "first_z", Z_MAX, &first, text) == CLOSETOOL_ARG_BAD) return false;
    if (closetool_arg_whole(args, "last_z", Z_MAX, &last, text) == CLOSETOOL_ARG_BAD) return false;
    if (last < first) return closetool_fail(text, "last_z: must not be below first_z.");
    if (closetool_arg_whole(args, "z_count", CLOSETOOL_Z_COUNT_MAX, &count, text) == CLOSETOOL_ARG_BAD) return false;
    if (last > 0 && count > last - first + 1u) return closetool_fail(text, "z_count: give at most last_z - first_z + 1.");
    out->first_z = (uint32_t)first;
    out->last_z = (uint32_t)last;
    out->z_count = (uint32_t)count;
    return true;
}

static bool read_file(const closetool_run_t *run, const json_value_t *args, closetool_report_args_t *out,
                      core_buf_t *text) {
    const json_value_t *given = closetool_arg(args, "file_id");
    uint64_t file = 0;
    if (given == NULL) return true;
    if (!closetool_whole(given, 1, CLOSETOOL_FILE_MAX, &file)) {
        closetool_put_bad_whole(text, "file_id", 1, CLOSETOOL_FILE_MAX);
        return false;
    }
    if (run->invoices == NULL || !invoices_exists(run->invoices, (uint32_t)file)) {
        closetool_put(text, "file_id: no file ");
        core_buf_put_u64(text, file);
        return closetool_fail(text, ".");
    }
    if (out->source == FISCAL_SOURCE_ZSUM) return closetool_fail(text, "file_id: not with source zsum.");
    out->file = (uint32_t)file;
    return true;
}

bool closetool_read_report_args(closetool_run_t *run, const json_value_t *args, closetool_report_args_t *out,
                                core_buf_t *text) {
    memset(out, 0, sizeof *out);
    if (!closetool_args_known(args, report_names, sizeof report_names / sizeof report_names[0], text)) return false;
    if (!read_head(run, args, out, text) || !closetool_read_figures(args, out, text)) return false;
    if (!read_other_groups(args, out, text) || !read_z(args, out, text) || !read_file(run, args, out, text)) {
        return false;
    }
    if (!closetool_read_review(args, out, text)) return false;
    return closetool_arg_bool(args, "checked", &out->checked, text) != CLOSETOOL_ARG_BAD;
}

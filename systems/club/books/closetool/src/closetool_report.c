#include <string.h>

#include "systems/club/books/closetool/src/closetool_report_args.h"

static fiscal_report_t report_of(const closetool_report_args_t *wanted) {
    fiscal_report_t report;
    memset(&report, 0, sizeof report);
    report.device = wanted->device;
    report.kind = wanted->kind;
    report.currency = wanted->currency;
    report.month_day = wanted->month;
    report.file = wanted->file;
    report.first_z = wanted->first_z;
    report.last_z = wanted->last_z;
    report.flags = (uint8_t)((wanted->checked ? FISCAL_FLAG_CHECKED : 0) | (wanted->other_groups ? FISCAL_FLAG_OTHER_GROUPS : 0));
    report.review = wanted->review;
    report.source = wanted->source;
    report.z_count = (uint8_t)wanted->z_count;
    memcpy(report.amounts, wanted->amounts, sizeof report.amounts);
    memcpy(report.rates, wanted->rates, sizeof report.rates);
    return report;
}

static void put_named(core_buf_t *text, const closetool_run_t *run, const closetool_report_args_t *wanted) {
    closetool_put(text, "the ");
    closetool_put(text, closetool_kind_word(wanted->kind));
    closetool_put(text, " report (");
    closetool_put(text, closetool_source_word(wanted->source));
    closetool_put(text, ") of ");
    closetool_put_device_label(text, run, wanted->device);
    closetool_put(text, " for ");
    closetool_put_month(text, wanted->month);
}

static bool answer(closetool_run_t *run, const closetool_report_args_t *wanted, closetool_result_t result,
                   core_buf_t *text) {
    closetool_refusal_t refusal = {CLOSETOOL_OBJECT_REPORT, result.reason, 0, wanted->device, wanted->kind, wanted->source,
                                   wanted->month};
    const fiscal_device_t *record = fiscal_device(run->fiscal, wanted->device);
    if (result.outcome == CLOSETOOL_NOT_RECORDED) return closetool_not_done(text, "recorded");
    if (result.outcome == CLOSETOOL_REFUSED) return closetool_refuse(text, run, &refusal);
    if (result.outcome == CLOSETOOL_NO_FACT) {
        closetool_put(text, "Unchanged: ");
        put_named(text, run, wanted);
        closetool_put_line(text, " is already recorded.");
    } else {
        closetool_put(text, "Recorded ");
        put_named(text, run, wanted);
        closetool_put_line(text, ".");
    }
    if (record != NULL) closetool_put_register_block(text, run, record->register_kind, wanted->month);
    return true;
}

static bool refuse_summed(core_buf_t *text, const closetool_run_t *run, uint8_t device) {
    closetool_put(text, "Refused: ");
    closetool_put_device_label(text, run, device);
    return closetool_fail(text, " is mirrored through the POS; its reports are printed, not summed. Nothing changed.");
}

bool closetool_submit_report(closetool_run_t *run, const json_value_t *args, core_buf_t *text) {
    closetool_report_args_t wanted;
    fiscal_report_t report;
    const fiscal_device_t *record;
    if (!closetool_read_report_args(run, args, &wanted, text)) return false;
    record = fiscal_device(run->fiscal, wanted.device);
    if (record != NULL && record->mirror == FISCAL_MIRROR_POS && wanted.source == FISCAL_SOURCE_ZSUM) {
        return refuse_summed(text, run, wanted.device);
    }
    report = report_of(&wanted);
    return answer(run, &wanted, closetool_submit(run->ctx, FISCAL_PUT_REPORT, &report, sizeof report, FISCAL_REPORT_SET),
                  text);
}

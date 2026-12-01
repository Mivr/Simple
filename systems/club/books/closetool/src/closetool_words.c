#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/closetool/src/closetool_internal.h"

static const char *const month_objects[] = {"mark", "close", "reopen", "class"};

static void put_month_object(core_buf_t *text, closetool_object_t object) {
    size_t index = (size_t)object;
    closetool_put(text, "the ");
    closetool_put(text, index < sizeof month_objects / sizeof month_objects[0] ? month_objects[index] : "change");
    closetool_put(text, " is not valid (a field outside its limits)");
}

static void put_not_closed(core_buf_t *text, const closetool_refusal_t *refusal) {
    closetool_put_month(text, refusal->month_day);
    closetool_put(text, " is not closed");
    if (refusal->object == CLOSETOOL_OBJECT_MARK) closetool_put(text, "; package_sent is confirmed after closing");
}

static void put_month_said(core_buf_t *text, const closetool_refusal_t *refusal, const char *said) {
    closetool_put_month(text, refusal->month_day);
    closetool_put(text, said);
}

static bool put_month_words(core_buf_t *text, const closetool_refusal_t *refusal) {
    switch (refusal->reason) {
    case MONTHEND_REJECT_BAD_FIELD: put_month_object(text, refusal->object); return true;
    case MONTHEND_REJECT_BAD_MONTH: put_month_said(text, refusal, " has not started yet"); return true;
    case MONTHEND_REJECT_UNKNOWN: closetool_put(text, "the account or device is not known"); return true;
    case MONTHEND_REJECT_CLOSED:
        put_month_said(text, refusal, " is closed; only package_sent can be confirmed");
        return true;
    case MONTHEND_REJECT_NOT_CLOSED: put_not_closed(text, refusal); return true;
    case MONTHEND_REJECT_ALREADY: put_month_said(text, refusal, " is already closed"); return true;
    case MONTHEND_REJECT_TOO_EARLY:
        put_month_said(text, refusal, " can be closed from ");
        closetool_put_date(text, eutime_month_next(refusal->month_day) + MONTHEND_CLOSE_FROM_DAY - 1);
        return true;
    case MONTHEND_REJECT_NOT_MARKED:
        closetool_put_str(text, monthend_item_name(refusal->item));
        closetool_put(text, " has no confirmation or waiver to withdraw");
        return true;
    case MONTHEND_REJECT_FULL:
        closetool_put(text, "the month-end store is full (240 months, 2048 marks or 512 classes)");
        return true;
    default: return false;
    }
}

static void put_report_named(core_buf_t *text, const closetool_run_t *run, const closetool_refusal_t *refusal) {
    closetool_put(text, "a person already checked the ");
    closetool_put(text, closetool_kind_word(refusal->kind));
    closetool_put(text, " report (");
    closetool_put(text, closetool_source_word(refusal->source));
    closetool_put(text, ") of ");
    closetool_put_device_label(text, run, refusal->device);
    closetool_put(text, " for ");
    closetool_put_month(text, refusal->month_day);
    closetool_put(text, "; give checked true to replace it");
}

static void put_fiscal_object(core_buf_t *text, const closetool_refusal_t *refusal) {
    bool device = refusal->object == CLOSETOOL_OBJECT_DEVICE;
    closetool_put(text, device ? "the device" : "the report");
    closetool_put(text, " is not valid (a field outside its limits)");
}

static void put_fiscal_full(core_buf_t *text, const closetool_refusal_t *refusal) {
    if (refusal->object == CLOSETOOL_OBJECT_DEVICE) {
        closetool_put(text, "the list of fiscal devices is full (8)");
    } else {
        closetool_put(text, "the list of fiscal reports is full (1024)");
    }
}

static void put_not_active(core_buf_t *text, const closetool_run_t *run, const closetool_refusal_t *refusal) {
    closetool_put_device_label(text, run, refusal->device);
    closetool_put(text, " was not in use in ");
    closetool_put_month(text, refusal->month_day);
}

static bool put_fiscal_words(core_buf_t *text, const closetool_run_t *run, const closetool_refusal_t *refusal) {
    switch (refusal->reason) {
    case FISCAL_REJECT_BAD_FIELD: put_fiscal_object(text, refusal); return true;
    case FISCAL_REJECT_BAD_DATE: closetool_put(text, "the days, the month or the Z numbers are not valid"); return true;
    case FISCAL_REJECT_BAD_AMOUNT: closetool_put(text, "a figure is above 100000000 in size"); return true;
    case FISCAL_REJECT_UNKNOWN:
        closetool_put(text, "device ");
        core_buf_put_u64(text, refusal->device);
        closetool_put(text, " is not known");
        return true;
    case FISCAL_REJECT_NOT_ACTIVE: put_not_active(text, run, refusal); return true;
    case FISCAL_REJECT_CLOSED: put_month_said(text, refusal, " is closed; reopen it first"); return true;
    case FISCAL_REJECT_FIXED:
        closetool_put(text, "serial, fiscal memory, vendor, mirror and register cannot change; add the device again "
                            "from the first of a month");
        return true;
    case FISCAL_REJECT_PERSON_DECIDED: put_report_named(text, run, refusal); return true;
    case FISCAL_REJECT_FULL: put_fiscal_full(text, refusal); return true;
    default: return false;
    }
}

void closetool_put_words(core_buf_t *text, const closetool_run_t *run, const closetool_refusal_t *refusal) {
    bool fiscal = refusal->object == CLOSETOOL_OBJECT_DEVICE || refusal->object == CLOSETOOL_OBJECT_REPORT;
    bool said = fiscal ? put_fiscal_words(text, run, refusal) : put_month_words(text, refusal);
    if (said) return;
    closetool_put(text, "the change is not valid (reason ");
    core_buf_put_u64(text, refusal->reason);
    core_buf_put_char(text, ')');
}

bool closetool_refuse_start(core_buf_t *text, size_t *start) {
    closetool_put(text, "Refused: ");
    *start = core_buf_len(text);
    return false;
}

bool closetool_refuse_end(core_buf_t *text, size_t start) {
    core_str_t written = core_buf_str(text);
    size_t position;
    for (position = start; position < written.len; position++) {
        if (written.ptr[position] == ';') return closetool_fail(text, ". Nothing changed.");
    }
    return closetool_fail(text, "; nothing changed.");
}

bool closetool_refuse(core_buf_t *text, const closetool_run_t *run, const closetool_refusal_t *refusal) {
    size_t start = 0;
    closetool_refuse_start(text, &start);
    closetool_put_words(text, run, refusal);
    return closetool_refuse_end(text, start);
}

bool closetool_not_done(core_buf_t *text, const char *done) {
    closetool_put(text, "Not ");
    closetool_put(text, done);
    return closetool_fail(text, ": the change could not be recorded.");
}

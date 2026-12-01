#include <string.h>

#include "systems/club/books/closetool/src/closetool_internal.h"

static const char *const confirm_args[] = {"month", "item", "mark", "account", "device", "kind", "note"};
static const char *const mark_words[] = {"confirm", "waive", "withdraw"};
static const char *const kind_words[] = {"payments", "vat"};

typedef struct {
    int32_t month;
    uint8_t item;
    uint8_t action;
    uint8_t account;
    uint8_t device;
    uint8_t report;
    bool has_note;
    core_str_t note;
} confirm_t;

static bool read_item(const json_value_t *args, confirm_t *out, core_buf_t *text) {
    const json_value_t *given = closetool_arg(args, "item");
    core_str_t name;
    if (given == NULL) return closetool_required("item", text);
    if (json_get_str(given, &name) && monthend_item_from_name(name, &out->item)) return true;
    return closetool_fail(text, "item: give one of statements, fiscal, invoices, bank_matched, cash, shifts, "
                                "paper_invoices_scanned, undocumented_reviewed or package_sent.");
}

static bool read_account(const closetool_run_t *run, const json_value_t *args, confirm_t *out, core_buf_t *text) {
    const json_value_t *given = closetool_arg(args, "account");
    core_str_t name;
    if (given == NULL) return true;
    out->account = json_get_str(given, &name) ? closetool_account_of(run, name) : 0;
    if (out->account != 0) return true;
    return closetool_fail(text, "account: give an account label or id from books accounts.");
}

static bool read_choices(const closetool_run_t *run, const json_value_t *args, confirm_t *out, core_buf_t *text) {
    uint8_t choice = 0;
    closetool_arg_t given = closetool_arg_word(args, "mark", mark_words, 3, &choice);
    if (given == CLOSETOOL_ARG_BAD) return closetool_fail(text, "mark: give confirm, waive or withdraw.");
    out->action = given == CLOSETOOL_ARG_GIVEN ? (uint8_t)(choice + MONTHEND_CONFIRM) : MONTHEND_CONFIRM;
    if (!read_account(run, args, out, text)) return false;
    if (closetool_arg_device(run, args, &out->device, text) == CLOSETOOL_ARG_BAD) return false;
    given = closetool_arg_word(args, "kind", kind_words, 2, &choice);
    if (given == CLOSETOOL_ARG_BAD) return closetool_fail(text, "kind: give payments or vat.");
    out->report = given == CLOSETOOL_ARG_GIVEN ? (uint8_t)(choice + MONTHEND_REPORT_PAYMENTS) : MONTHEND_REPORT_BOTH;
    given = closetool_arg_note(args, "note", MONTHEND_NOTE_BYTES, &out->note, text);
    out->has_note = given == CLOSETOOL_ARG_GIVEN;
    return given != CLOSETOOL_ARG_BAD;
}

static bool mark_fits(const confirm_t *wanted, core_buf_t *text) {
    bool person_item = wanted->item >= MONTHEND_ITEM_PAPER_INVOICES_SCANNED;
    if (wanted->action == MONTHEND_CONFIRM && !person_item) {
        closetool_put(text, "mark: ");
        closetool_put_str(text, monthend_item_name(wanted->item));
        return closetool_fail(text, " is computed; waive it instead.");
    }
    if (wanted->action == MONTHEND_WAIVE && person_item) {
        closetool_put(text, "mark: ");
        closetool_put_str(text, monthend_item_name(wanted->item));
        return closetool_fail(text, " is confirmed by a person; it cannot be waived.");
    }
    return true;
}

static bool combination_fits(const confirm_t *wanted, core_buf_t *text) {
    bool waiver_side = wanted->action != MONTHEND_CONFIRM;
    if (!mark_fits(wanted, text)) return false;
    if (wanted->account != 0 && (wanted->item != MONTHEND_ITEM_STATEMENTS || !waiver_side)) {
        return closetool_fail(text, "account: only to waive statements.");
    }
    if (wanted->device != 0 && (wanted->item != MONTHEND_ITEM_FISCAL || !waiver_side)) {
        return closetool_fail(text, "device: only to waive fiscal.");
    }
    if (wanted->report != MONTHEND_REPORT_BOTH && wanted->device == 0) return closetool_fail(text, "kind: only with device.");
    if (wanted->action == MONTHEND_WAIVE && !wanted->has_note) return closetool_fail(text, "note: required to waive.");
    if (wanted->action == MONTHEND_WITHDRAW && wanted->has_note) return closetool_fail(text, "note: not with withdraw.");
    return true;
}

static bool read_confirm(closetool_run_t *run, const json_value_t *args, confirm_t *out, core_buf_t *text) {
    memset(out, 0, sizeof *out);
    if (!closetool_args_known(args, confirm_args, sizeof confirm_args / sizeof confirm_args[0], text)) return false;
    if (!closetool_month_needed(run, args, false, &out->month, text)) return false;
    if (!read_item(args, out, text) || !read_choices(run, args, out, text)) return false;
    return combination_fits(out, text);
}

static uint8_t subject_of(const confirm_t *wanted) {
    return wanted->account != 0 ? wanted->account : wanted->device;
}

static void put_subject(core_buf_t *text, const closetool_run_t *run, const confirm_t *wanted) {
    if (subject_of(wanted) == 0) return;
    closetool_put(text, " for ");
    if (wanted->account != 0) {
        closetool_put_account_label(text, run, wanted->account);
        return;
    }
    closetool_put_device_label(text, run, wanted->device);
    if (wanted->report == MONTHEND_REPORT_BOTH) return;
    closetool_put(text, " (");
    closetool_put(text, closetool_kind_word(wanted->report));
    closetool_put(text, " report)");
}

static void put_item_of_month(core_buf_t *text, const confirm_t *wanted) {
    closetool_put_str(text, monthend_item_name(wanted->item));
    closetool_put(text, " of ");
    closetool_put_month(text, wanted->month);
}

static void put_marked(core_buf_t *text, const closetool_run_t *run, const confirm_t *wanted, uint8_t withdrawn) {
    if (wanted->action == MONTHEND_CONFIRM) {
        closetool_put(text, "Confirmed ");
        put_item_of_month(text, wanted);
    } else if (wanted->action == MONTHEND_WAIVE) {
        closetool_put(text, "Waived ");
        put_item_of_month(text, wanted);
        put_subject(text, run, wanted);
        closetool_put(text, ": ");
        closetool_put_str(text, wanted->note);
    } else {
        closetool_put(text, withdrawn == MONTHEND_CONFIRM ? "Withdrew the confirmation of " : "Withdrew the waiver of ");
        put_item_of_month(text, wanted);
        put_subject(text, run, wanted);
    }
    closetool_put_line(text, ".");
}

static monthend_mark_t mark_of(const closetool_run_t *run, const confirm_t *wanted) {
    monthend_mark_t mark;
    memset(&mark, 0, sizeof mark);
    mark.month_day = wanted->month;
    mark.item = wanted->item;
    mark.action = wanted->action;
    mark.subject = subject_of(wanted);
    mark.report = wanted->report;
    mark.person = run->caller;
    mark.decided_utc = run->now_utc;
    if (wanted->has_note) memcpy(mark.note, wanted->note.ptr, wanted->note.len);
    return mark;
}

static uint8_t withdrawn_action(const closetool_run_t *run, const monthend_mark_t *mark) {
    const monthend_mark_t *held = monthend_mark(run->months, mark->month_day, mark->item, mark->subject, mark->report);
    return held == NULL ? 0 : held->action;
}

static bool answer(closetool_run_t *run, const confirm_t *wanted, closetool_result_t result, uint8_t withdrawn,
                   core_buf_t *text) {
    closetool_refusal_t refusal = {CLOSETOOL_OBJECT_MARK, result.reason, wanted->item, 0, 0, 0, wanted->month};
    if (result.outcome == CLOSETOOL_NOT_RECORDED) return closetool_not_done(text, "recorded");
    if (result.outcome == CLOSETOOL_REFUSED) return closetool_refuse(text, run, &refusal);
    if (result.outcome == CLOSETOOL_NO_FACT) {
        closetool_put_line(text, "Unchanged.");
    } else {
        put_marked(text, run, wanted, withdrawn);
    }
    if (closetool_check(run, wanted->month)) closetool_put_item_line(text, run, wanted->item);
    return true;
}

bool closetool_confirm(closetool_run_t *run, const json_value_t *args, core_buf_t *text) {
    confirm_t wanted;
    monthend_mark_t mark;
    uint8_t withdrawn;
    closetool_result_t result;
    if (!read_confirm(run, args, &wanted, text)) return false;
    mark = mark_of(run, &wanted);
    withdrawn = withdrawn_action(run, &mark);
    result = closetool_submit(run->ctx, MONTHEND_MARK, &mark, sizeof mark, MONTHEND_MARKED);
    return answer(run, &wanted, result, withdrawn, text);
}

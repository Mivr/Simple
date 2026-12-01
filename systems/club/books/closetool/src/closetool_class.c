#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/closetool/src/closetool_internal.h"

enum { EIK_SHORT = 9, EIK_LONG = 13 };

static const char *const class_args[] = {"eik", "class"};

typedef struct {
    core_str_t eik;
    uint8_t class_kind;
} class_args_t;

static bool digits_only(core_str_t value) {
    size_t position;
    for (position = 0; position < value.len; position++) {
        if (value.ptr[position] < '0' || value.ptr[position] > '9') return false;
    }
    return true;
}

static bool read_class_args(const json_value_t *args, class_args_t *out, core_buf_t *text) {
    const json_value_t *given;
    core_str_t word;
    if (!closetool_args_known(args, class_args, sizeof class_args / sizeof class_args[0], text)) return false;
    given = closetool_arg(args, "eik");
    if (given == NULL) return closetool_required("eik", text);
    if (!json_get_str(given, &out->eik) || (out->eik.len != EIK_SHORT && out->eik.len != EIK_LONG) ||
        !digits_only(out->eik) || !invoices_eik_valid(out->eik)) {
        return closetool_fail(text, "eik: give 9 or 13 digits of a valid EIK.");
    }
    given = closetool_arg(args, "class");
    if (given == NULL) return closetool_required("class", text);
    if (json_get_str(given, &word) && monthend_class_from_name(word, &out->class_kind)) return true;
    return closetool_fail(text, "class: give one of stock, rent, utilities, security, services, marketing, equipment, "
                                "fees, other or none.");
}

static bool eik_is(const invoices_record_t *record, core_str_t eik) {
    core_str_t held;
    held.ptr = record->eik;
    held.len = closetool_bounded(record->eik, sizeof record->eik);
    return core_str_eq(held, eik);
}

static uint32_t latest_invoice(const closetool_run_t *run, core_str_t eik, uint32_t *count) {
    const invoices_record_t *record;
    uint32_t invoice, latest = 0;
    int32_t latest_day = 0;
    *count = 0;
    for (invoice = 1; (record = invoices_record(run->invoices, invoice)) != NULL; invoice++) {
        if (invoices_state(run->invoices, invoice) != INVOICES_READ || !eik_is(record, eik)) continue;
        (*count)++;
        if (latest == 0 || record->issued_day >= latest_day) {
            latest = invoice;
            latest_day = record->issued_day;
        }
    }
    return latest;
}

static void put_supplier(core_buf_t *text, const closetool_run_t *run, core_str_t eik) {
    uint32_t count = 0, latest = latest_invoice(run, eik, &count);
    core_str_t name = core_str_from_cstr("");
    if (latest != 0 && run->invoice_texts != NULL) name = invoices_text(run->invoice_texts, latest, INVOICES_FIELD_SUPPLIER);
    closetool_put_str(text, eik);
    closetool_put(text, " (");
    if (name.len > 0) {
        closetool_put_str(text, name);
    } else {
        closetool_put(text, latest == 0 ? "no invoice yet" : "no name read");
    }
    core_buf_put_char(text, ')');
}

static int32_t invoice_month(const invoices_record_t *record) {
    return eutime_month_first(record->tax_day != 0 ? record->tax_day : record->issued_day);
}

static bool month_listed_before(const closetool_run_t *run, core_str_t eik, uint32_t upto, int32_t month) {
    const invoices_record_t *record;
    uint32_t invoice;
    for (invoice = 1; invoice < upto && (record = invoices_record(run->invoices, invoice)) != NULL; invoice++) {
        if (invoices_state(run->invoices, invoice) != INVOICES_READ || !eik_is(record, eik)) continue;
        if (invoice_month(record) == month) return true;
    }
    return false;
}

static void put_affected(core_buf_t *text, const closetool_run_t *run, core_str_t eik) {
    const invoices_record_t *record;
    uint32_t invoice, count = 0;
    const char *separator = "; closed months affected: ";
    if (run->invoices == NULL) {
        closetool_put_line(text, "Not available: invoices.");
        return;
    }
    latest_invoice(run, eik, &count);
    closetool_put(text, "Invoices of this supplier: ");
    core_buf_put_u64(text, count);
    for (invoice = 1; (record = invoices_record(run->invoices, invoice)) != NULL; invoice++) {
        int32_t month = invoice_month(record);
        if (invoices_state(run->invoices, invoice) != INVOICES_READ || !eik_is(record, eik)) continue;
        if (!monthend_month_closed(run->months, month) || month_listed_before(run, eik, invoice, month)) continue;
        closetool_put(text, separator);
        closetool_put_month(text, month);
        separator = ", ";
    }
    if (separator[0] == ';') closetool_put(text, "; closed months affected: none");
    closetool_put_line(text, ".");
}

static monthend_class_t command_of(const closetool_run_t *run, const class_args_t *wanted) {
    monthend_class_t command;
    memset(&command, 0, sizeof command);
    memcpy(command.eik, wanted->eik.ptr, wanted->eik.len);
    command.class = wanted->class_kind;
    command.person = run->caller;
    return command;
}

static void put_unchanged(core_buf_t *text, const closetool_run_t *run, const class_args_t *wanted) {
    closetool_put(text, "Unchanged: ");
    put_supplier(text, run, wanted->eik);
    closetool_put(text, " is already ");
    if (wanted->class_kind == MONTHEND_CLASS_NONE) {
        closetool_put(text, "without a class");
    } else {
        closetool_put_str(text, monthend_class_name(wanted->class_kind));
    }
    closetool_put_line(text, ".");
}

bool closetool_set_class(closetool_run_t *run, const json_value_t *args, core_buf_t *text) {
    class_args_t wanted;
    monthend_class_t command;
    closetool_result_t result;
    closetool_refusal_t refusal = {CLOSETOOL_OBJECT_CLASS, 0, 0, 0, 0, 0, 0};
    if (!read_class_args(args, &wanted, text)) return false;
    command = command_of(run, &wanted);
    result = closetool_submit(run->ctx, MONTHEND_PUT_CLASS, &command, sizeof command, MONTHEND_CLASS_SET);
    refusal.reason = result.reason;
    if (result.outcome == CLOSETOOL_NOT_RECORDED) return closetool_not_done(text, "changed");
    if (result.outcome == CLOSETOOL_REFUSED) return closetool_refuse(text, run, &refusal);
    if (result.outcome == CLOSETOOL_NO_FACT) {
        put_unchanged(text, run, &wanted);
        return true;
    }
    closetool_put(text, wanted.class_kind == MONTHEND_CLASS_NONE ? "Removed the class of " : "Set ");
    put_supplier(text, run, wanted.eik);
    if (wanted.class_kind != MONTHEND_CLASS_NONE) closetool_put(text, " to ");
    if (wanted.class_kind != MONTHEND_CLASS_NONE) closetool_put_str(text, monthend_class_name(wanted.class_kind));
    closetool_put_line(text, ".");
    put_affected(text, run, wanted.eik);
    return true;
}

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/view_devices/src/view_devices_glue.h"

static void view_devices_put_taken(rows *builder, const view_devices_subject *subject) {
    const books_answered *answered = subject->answered;
    rows_literal(builder, "Refused: ");
    if (answered->refusal == VIEW_DEVICES_REFUSAL_LABEL_TAKEN) {
        rows_text(builder, VIEW_DEVICES_KEY_LABEL, subject->text);
        rows_literal(builder, " is already used by device ");
        rows_unsigned(builder, VIEW_DEVICES_KEY_NUMBER, answered->subject);
        rows_literal(builder, "; nothing changed.\n");
        return;
    }
    rows_literal(builder, "serial ");
    rows_text(builder, VIEW_DEVICES_KEY_SERIAL, subject->text);
    rows_literal(builder, " is device ");
    rows_unsigned(builder, VIEW_DEVICES_KEY_NUMBER, answered->subject);
    rows_literal(builder, " on those days; set to_date on device ");
    rows_unsigned(builder, VIEW_DEVICES_KEY_NUMBER, answered->subject);
    rows_literal(builder, " first. Nothing changed.\n");
}

static void view_devices_set_refused(rows *builder, const view_devices_subject *subject) {
    const books_answered *answered = subject->answered;
    view_devices_refusal refusal = {.object = VIEW_DEVICES_OBJECT_DEVICE, .reason = answered->reason,
                                    .device = answered->device, .month_day = answered->month_day};
    if (answered->refusal != 0u) {
        view_devices_put_taken(builder, subject);
    } else if (answered->reason == BOOKS_FISCAL_REJECT_BAD_DATE) {
        rows_literal(builder, "Refused: to_date is before from_date; nothing changed.\n");
    } else {
        view_devices_put_refusal(builder, subject->reads.fiscal, &refusal);
    }
}

static void view_devices_put_done(rows *builder, const view_devices_subject *subject) {
    const books_answered *answered = subject->answered;
    bool adding = answered->added != 0u;
    if (answered->outcome == BOOKS_OUTCOME_UNCHANGED) {
        rows_literal(builder, "Unchanged.\n");
        return;
    }
    rows_literal(builder, adding ? "Added device " : "Changed device ");
    rows_unsigned(builder, VIEW_DEVICES_KEY_NUMBER, answered->device);
    if (adding) rows_literal(builder, " ");
    if (adding) view_devices_put_label(builder, subject->reads.fiscal, answered->device);
    rows_literal(builder, ".\n");
}

void view_devices_fill_set(rows *builder, const void *subject) {
    const view_devices_subject *held = subject;
    const books_answered *answered = held->answered;
    rows_begin(builder, VIEW_DEVICES_SHAPE_HEAD);
    if (answered->outcome == BOOKS_OUTCOME_REFUSED) {
        view_devices_set_refused(builder, held);
        return;
    }
    view_devices_put_done(builder, held);
    view_devices_put_device_line(builder, held->reads.fiscal, answered->device);
    rows_literal(builder, "\n");
}

static void view_devices_put_named(rows *builder, const view_devices_subject *subject) {
    const books_answered *answered = subject->answered;
    rows_literal(builder, "the ");
    rows_literal(builder, view_devices_kind_word(answered->report));
    rows_literal(builder, " report (");
    rows_literal(builder, view_devices_source_word(answered->report_source));
    rows_literal(builder, ") of ");
    view_devices_put_label(builder, subject->reads.fiscal, answered->device);
    rows_literal(builder, " for ");
    words_put_month(builder, VIEW_DEVICES_KEY_DATE, answered->month_day);
}

static void view_devices_report_refused(rows *builder, const view_devices_subject *subject) {
    const books_answered *answered = subject->answered;
    view_devices_refusal refusal = {.object = VIEW_DEVICES_OBJECT_REPORT, .reason = answered->reason,
                                    .device = answered->device, .kind = answered->report,
                                    .source = answered->report_source, .month_day = answered->month_day};
    if (answered->refusal != VIEW_DEVICES_REFUSAL_PRINTED_ONLY) {
        view_devices_put_refusal(builder, subject->reads.fiscal, &refusal);
        return;
    }
    rows_literal(builder, "Refused: ");
    view_devices_put_label(builder, subject->reads.fiscal, answered->device);
    rows_literal(builder, " is mirrored through the POS; its reports are printed, not summed. Nothing changed.\n");
}

void view_devices_fill_report(rows *builder, const void *subject) {
    const view_devices_subject *held = subject;
    const books_answered *answered = held->answered;
    const books_fiscal_device_set *record = fiscal_device(held->reads.fiscal, answered->device);
    rows_begin(builder, VIEW_DEVICES_SHAPE_HEAD);
    if (answered->outcome == BOOKS_OUTCOME_REFUSED) {
        view_devices_report_refused(builder, held);
        return;
    }
    rows_literal(builder, answered->outcome == BOOKS_OUTCOME_UNCHANGED ? "Unchanged: " : "Recorded ");
    view_devices_put_named(builder, held);
    rows_literal(builder, answered->outcome == BOOKS_OUTCOME_UNCHANGED ? " is already recorded.\n" : ".\n");
    if (record != NULL) view_devices_put_register_block(builder, &held->reads, record->register_kind, answered->month_day);
}

static bool view_devices_month_ok(const view_devices_inputs *reads, int32_t month, bool *any_in_use) {
    bool all_ok = true;
    *any_in_use = false;
    for (uint8_t register_kind = BOOKS_REGISTER_DOOR; register_kind <= BOOKS_REGISTER_OTHER; register_kind++) {
        fiscal_month asked = {.month_day = month, .register_kind = register_kind};
        fiscal_compare compare;
        if (!view_devices_register_in_use(reads->fiscal, register_kind, month)) continue;
        *any_in_use = true;
        if (!fiscal_compare_of(reads->fiscal, reads->sales, &asked, &compare) || compare.in_order == 0u) all_ok = false;
    }
    return all_ok;
}

static void view_devices_put_names(rows *builder, uint8_t kind, uint8_t review) {
    const char *separator = ": ";
    for (uint8_t index = 0; index < BOOKS_AMOUNTS; index++) {
        if ((review & (1u << index)) == 0u) continue;
        rows_literal(builder, separator);
        rows_literal(builder, view_devices_figure_word(kind, index));
        separator = ", ";
    }
}

static void view_devices_put_waiting(rows *builder, const fiscal_book *book, int32_t month) {
    const char *separator = "Figures waiting for a person's check: ";
    bool listed = false;
    for (uint32_t position = 0; position < book->n_reports && position < FISCAL_REPORTS_CAP; position++) {
        const books_fiscal_report_set *report = &book->reports[position];
        if (report->month_day != month || report->review == 0u || (report->flags & BOOKS_REPORT_CHECKED) != 0u) continue;
        rows_literal(builder, separator);
        separator = "; ";
        listed = true;
        view_devices_put_label(builder, book, report->device);
        rows_literal(builder, " ");
        rows_literal(builder, view_devices_kind_word(report->kind));
        view_devices_put_names(builder, report->kind, report->review);
    }
    rows_literal(builder, listed ? ".\n" : "No figures wait for a check.\n");
}

static void view_devices_put_blocks(rows *builder, const view_devices_inputs *reads, int32_t month) {
    for (uint8_t register_kind = BOOKS_REGISTER_DOOR; register_kind <= BOOKS_REGISTER_OTHER; register_kind++) {
        if (view_devices_register_in_use(reads->fiscal, register_kind, month)) {
            view_devices_put_register_block(builder, reads, register_kind, month);
        }
    }
}

void view_devices_fill_month(rows *builder, const void *subject) {
    const view_devices_subject *held = subject;
    int32_t month = held->answered->month_day;
    bool any_in_use = false;
    bool all_ok = view_devices_month_ok(&held->reads, month, &any_in_use);
    rows_begin(builder, VIEW_DEVICES_SHAPE_HEAD);
    rows_literal(builder, "Fiscal reports ");
    words_put_month(builder, VIEW_DEVICES_KEY_DATE, month);
    if (!any_in_use) {
        rows_literal(builder, ": no fiscal device was in use.\n");
        return;
    }
    rows_literal(builder, all_ok ? ": ok.\n" : ": not ok.\n");
    rows_literal(builder, "The VAT split from receipts assumes the tip line is the only group A item.\n");
    view_devices_put_blocks(builder, &held->reads, month);
    view_devices_put_waiting(builder, held->reads.fiscal, month);
}

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/view_records/src/view_records_glue.h"

static const char *view_records_object(uint16_t tool) {
    if (tool == STAFF_TOOL_SET_ROLE) return "role";
    return tool == STAFF_TOOL_APPROVE_SCHEDULE ? "schedule" : "contract";
}

static void view_records_put_full(rows *builder, uint16_t tool) {
    if (tool == STAFF_TOOL_APPROVE_SCHEDULE) {
        rows_literal(builder, "the schedule store is full (240 approvals, 8192 rows)");
        return;
    }
    rows_literal(builder, "the list of contracts is full (64)");
}

static void view_records_put_other(rows *builder, uint8_t reason) {
    rows_literal(builder, "the change is not valid (reason ");
    rows_unsigned(builder, VIEW_RECORDS_KEY_NUMBER, reason);
    rows_literal(builder, ")");
}

static void view_records_put_bad_field(rows *builder, uint16_t tool) {
    rows_literal(builder, "the ");
    rows_literal(builder, view_records_object(tool));
    rows_literal(builder, " is not valid (a field outside its limits)");
}

static const char *view_records_fixed_words(uint8_t reason) {
    switch (reason) {
        case STAFF_CONTRACT_REASON_BAD_DATE:
            return "the dates are not valid (end_date before start_date, or a day outside its range)";
        case STAFF_CONTRACT_REASON_UNKNOWN: return "the person, contract or position is not known";
        case STAFF_CONTRACT_REASON_FIXED: return "the person of a contract cannot change; add a new contract";
        case STAFF_CONTRACT_REASON_STAGING: return "the shifts changed while approving";
        default: return NULL;
    }
}

static void view_records_put_words(rows *builder, const staff_answered_records *event) {
    const char *fixed = view_records_fixed_words(event->reason);
    if (fixed != NULL) {
        rows_literal(builder, fixed);
    } else if (event->reason == STAFF_CONTRACT_REASON_BAD_FIELD) {
        view_records_put_bad_field(builder, event->call.ticket.tool);
    } else if (event->reason == STAFF_CONTRACT_REASON_FULL) {
        view_records_put_full(builder, event->call.ticket.tool);
    } else {
        view_records_put_other(builder, event->reason);
    }
}

void view_records_put_refusal(rows *builder, const view_records_subject *subject, const char *done) {
    const staff_answered_records *event = subject->answered;
    rows_literal(builder, "Refused: ");
    view_records_put_words(builder, event);
    rows_literal(builder, event->reason == STAFF_CONTRACT_REASON_FIXED ? ". Nothing " : "; nothing ");
    rows_literal(builder, done);
    rows_literal(builder, ".\n");
}

void view_records_put_not_recorded(rows *builder, const char *done) {
    rows_literal(builder, "Not ");
    rows_literal(builder, done);
    rows_literal(builder, ": the change could not be recorded.\n");
}

static void view_records_put_overlap(rows *builder, const view_records_subject *subject) {
    const staff_answered_records *event = subject->answered;
    rows_literal(builder, "Refused: ");
    view_records_put_person(builder, subject, event->person);
    rows_literal(builder, " already has contract ");
    rows_unsigned(builder, VIEW_RECORDS_KEY_NUMBER, event->shifts);
    rows_literal(builder, " on ");
    words_put_date(builder, VIEW_RECORDS_KEY_DAY, event->month_day);
    rows_literal(builder, "; end it first. Nothing changed.\n");
}

void view_records_fill_refused(rows *builder, const void *subject) {
    const view_records_subject *view_subject = subject;
    const staff_answered_records *event = view_subject->answered;
    rows_begin(builder, VIEW_RECORDS_SHAPE_HEAD);
    if (event->call.ticket.tool == STAFF_TOOL_APPROVE_SCHEDULE) {
        view_records_fill_approve_refused(builder, subject);
    } else if (event->reason == STAFF_CONTRACT_REASON_OVERLAP && event->shifts != 0u) {
        view_records_put_overlap(builder, view_subject);
    } else {
        view_records_put_refusal(builder, view_subject, "changed");
    }
}

void view_records_fill_bad_arguments(rows *builder, const void *subject) {
    const view_records_subject *view_subject = subject;
    rows_begin(builder, VIEW_RECORDS_SHAPE_TEXT);
    rows_text_masked(builder, VIEW_RECORDS_KEY_TEXT, view_subject->text, ROWS_MASK_QUESTION);
    rows_literal(builder, "\n");
}

void view_records_fill_broken(rows *builder, const void *subject) {
    const view_records_subject *view_subject = subject;
    uint16_t tool = view_subject->answered->call.ticket.tool;
    rows_begin(builder, VIEW_RECORDS_SHAPE_HEAD);
    if (tool == STAFF_TOOL_SET_CONTRACT || tool == STAFF_TOOL_SET_ROLE) {
        view_records_put_not_recorded(builder, "changed");
    } else if (tool == STAFF_TOOL_APPROVE_SCHEDULE) {
        view_records_put_not_recorded(builder, "approved");
    } else {
        rows_literal(builder, "the labour tools are not available.\n");
    }
}

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/view_records/src/view_records_glue.h"

static const char *const view_records_role_words[] = {"none", "bar", "door"};
static const char *const view_records_counted_as[] = {"neither", "bar staff", "door staff"};

static void view_records_put_date_or(rows *builder, int32_t day, const char *none) {
    if (day == 0) {
        rows_literal(builder, none);
        return;
    }
    words_put_date(builder, VIEW_RECORDS_KEY_DAY, day);
}

static void view_records_put_daily(rows *builder, const staff_contract *contract) {
    if (contract->daily_minutes == 0) {
        rows_literal(builder, "no daily hours");
        return;
    }
    words_put_hours_minutes(builder, VIEW_RECORDS_KEY_TIME, contract->daily_minutes);
    rows_literal(builder, " a day");
}

static void view_records_put_summarised(rows *builder, const staff_contract *contract) {
    if (contract->reference_months == 0) {
        rows_literal(builder, "no summarised time");
        return;
    }
    rows_literal(builder, "summarised ");
    words_put_count(builder, VIEW_RECORDS_KEY_COUNT, contract->reference_months, &(words_noun){"month", "months"});
    rows_literal(builder, " from ");
    words_put_month(builder, VIEW_RECORDS_KEY_DAY, contract->period_start_day);
}

static void view_records_put_flags(rows *builder, const view_records_subject *subject, const staff_contract *contract) {
    if ((contract->flags & CONTRACTS_NIGHT_WORKER) != 0) rows_literal(builder, " | night worker");
    if (contract->position != 0) {
        rows_literal(builder, " | position ");
        view_records_put_position(builder, subject, contract->position);
    }
    if (contract->break_minutes == 0) return;
    rows_literal(builder, " | break ");
    rows_unsigned(builder, VIEW_RECORDS_KEY_NUMBER, contract->break_minutes);
    rows_literal(builder, " min");
}

static void view_records_put_dates(rows *builder, const staff_contract *contract) {
    words_put_date(builder, VIEW_RECORDS_KEY_DAY, contract->start_day);
    rows_literal(builder, " to ");
    view_records_put_date_or(builder, contract->end_day, "open");
    rows_literal(builder, " | register ");
    view_records_put_date_or(builder, contract->register_day, "not yet");
    rows_literal(builder, " | medical ");
    view_records_put_date_or(builder, contract->medical_day, "none");
}

void view_records_put_contract_line(rows *builder, const view_records_subject *subject, const staff_contract *contract) {
    rows_begin(builder, VIEW_RECORDS_SHAPE_LINE);
    rows_literal(builder, "Contract ");
    rows_unsigned(builder, VIEW_RECORDS_KEY_NUMBER, contract->contract);
    rows_literal(builder, " | ");
    view_records_put_person(builder, subject, contract->person);
    rows_literal(builder, " | ");
    rows_literal(builder, view_records_kind_word(contract->kind));
    rows_literal(builder, " | ");
    view_records_put_daily(builder, contract);
    rows_literal(builder, " | ");
    view_records_put_summarised(builder, contract);
    rows_literal(builder, " | ");
    view_records_put_dates(builder, contract);
    view_records_put_flags(builder, subject, contract);
    rows_literal(builder, "\n");
}

static void view_records_put_role_names(rows *builder, const view_records_subject *subject, uint8_t role) {
    bool any = false;
    for (unsigned position = 1; position <= SHIFTS_POSITIONS_CAP; position++) {
        if (shifts_position_of(subject->roster, (uint8_t)position) == NULL) continue;
        if (contracts_role_of(subject->book, (uint8_t)position) != role) continue;
        if (any) rows_literal(builder, ", ");
        view_records_put_position(builder, subject, (uint8_t)position);
        any = true;
    }
    if (!any) rows_literal(builder, "none");
}

void view_records_put_positions_line(rows *builder, const view_records_subject *subject) {
    rows_begin(builder, VIEW_RECORDS_SHAPE_LINE);
    rows_literal(builder, "Positions: bar ");
    view_records_put_role_names(builder, subject, STAFF_ROLE_BAR);
    rows_literal(builder, "; door ");
    view_records_put_role_names(builder, subject, STAFF_ROLE_DOOR);
    rows_literal(builder, "; others not counted.\n");
}

void view_records_fill_list(rows *builder, const void *subject) {
    const view_records_subject *view_subject = subject;
    uint32_t held = contracts_used(view_subject->book);
    rows_begin(builder, VIEW_RECORDS_SHAPE_HEAD);
    rows_literal(builder, "Contracts: ");
    rows_unsigned(builder, VIEW_RECORDS_KEY_COUNT, held);
    rows_literal(builder, ".\n");
    for (uint32_t index = 0; index < held; index++) {
        view_records_put_contract_line(builder, view_subject, &view_subject->book->contract[index]);
    }
    view_records_put_positions_line(builder, view_subject);
}

void view_records_fill_set_contract(rows *builder, const void *subject) {
    const view_records_subject *view_subject = subject;
    const staff_answered_records *event = view_subject->answered;
    const staff_contract *held = contracts_get(view_subject->book, event->contract);
    rows_begin(builder, VIEW_RECORDS_SHAPE_HEAD);
    if (event->outcome == STAFF_OUTCOME_UNCHANGED) {
        rows_literal(builder, "Unchanged.\n");
        view_records_put_contract_line(builder, view_subject, held);
        return;
    }
    rows_literal(builder, event->shifts != 0u ? "Added contract " : "Changed contract ");
    rows_unsigned(builder, VIEW_RECORDS_KEY_NUMBER, event->contract);
    if (event->shifts != 0u) {
        rows_literal(builder, " for ");
        view_records_put_person(builder, view_subject, held->person);
    }
    rows_literal(builder, ".\n");
    view_records_put_contract_line(builder, view_subject, held);
}

static void view_records_put_set(rows *builder, const view_records_subject *subject, const staff_answered_records *event) {
    rows_literal(builder, "Shifts of ");
    view_records_put_position(builder, subject, event->position);
    if (event->role == STAFF_ROLE_NONE) {
        rows_literal(builder, " no longer count as staff.\n");
        return;
    }
    rows_literal(builder, " now count as ");
    rows_literal(builder, view_records_role_words[event->role]);
    rows_literal(builder, " staff.\n");
}

static void view_records_put_unchanged(rows *builder, const view_records_subject *subject, uint8_t position) {
    uint8_t held = contracts_role_of(subject->book, position);
    rows_literal(builder, "Unchanged: ");
    view_records_put_position(builder, subject, position);
    rows_literal(builder, " already counts as ");
    rows_literal(builder, view_records_counted_as[held <= STAFF_ROLE_LAST ? held : 0]);
    rows_literal(builder, ".\n");
}

void view_records_fill_set_role(rows *builder, const void *subject) {
    const view_records_subject *view_subject = subject;
    const staff_answered_records *event = view_subject->answered;
    rows_begin(builder, VIEW_RECORDS_SHAPE_HEAD);
    if (event->outcome == STAFF_OUTCOME_CHANGED) {
        view_records_put_set(builder, view_subject, event);
    } else {
        view_records_put_unchanged(builder, view_subject, event->position);
    }
    view_records_put_positions_line(builder, view_subject);
}

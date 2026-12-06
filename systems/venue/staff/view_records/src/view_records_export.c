#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_records/src/view_records_glue.h"

bool view_records_page_begin(view_records_export *part) {
    view_records_page *page = &part->page;
    size_t index = page->index++;
    if (index < page->offset) return false;
    if (page->not_shown > 0) {
        page->not_shown++;
        return false;
    }
    page->mark = *part->builder;
    rows_begin(part->builder, VIEW_RECORDS_SHAPE_LINE);
    return true;
}

void view_records_page_end(view_records_export *part) {
    const uint32_t limit = VIEW_RECORDS_TEXT_BUDGET - VIEW_RECORDS_NOT_SHOWN_RESERVE;
    if (rows_shown(part->builder) > limit) {
        rows_restore(part->builder, &part->page.mark);
        part->page.not_shown++;
        return;
    }
    part->page.shown++;
}

void view_records_page_finish(view_records_export *part) {
    if (part->page.not_shown == 0) return;
    rows_begin(part->builder, VIEW_RECORDS_SHAPE_HEAD);
    rows_unsigned(part->builder, VIEW_RECORDS_KEY_COUNT, part->page.not_shown);
    rows_literal(part->builder, " more rows not shown; call again with offset ");
    rows_unsigned(part->builder, VIEW_RECORDS_KEY_COUNT, part->page.offset + part->page.shown);
    rows_literal(part->builder, ".\n");
}

static bool view_records_needs_quotes(core_str_t field) {
    for (size_t position = 0; position < field.len; position++) {
        char byte = field.ptr[position];
        if (byte == ';' || byte == '"' || byte == '\n' || byte == '\r') return true;
    }
    return false;
}

static void view_records_put_quoted(rows *builder, core_str_t field) {
    size_t start = 0;
    rows_literal(builder, "\"");
    for (size_t position = 0; position < field.len; position++) {
        if (field.ptr[position] != '"') continue;
        rows_text(builder, VIEW_RECORDS_KEY_NAME, (core_str_t){field.ptr + start, position - start});
        rows_literal(builder, "\"\"");
        start = position + 1u;
    }
    rows_text(builder, VIEW_RECORDS_KEY_NAME, (core_str_t){field.ptr + start, field.len - start});
    rows_literal(builder, "\"");
}

void view_records_put_csv(rows *builder, core_str_t field) {
    if (!view_records_needs_quotes(field)) {
        rows_text(builder, VIEW_RECORDS_KEY_NAME, field);
        return;
    }
    view_records_put_quoted(builder, field);
}

void view_records_put_csv_name(view_records_export *part, uint32_t person) {
    core_str_t name = venue_people_name(part->subject->people, person);
    if (name.len > 0) {
        view_records_put_csv(part->builder, name);
        return;
    }
    view_records_put_name(part->builder, part->subject, person);
}

void view_records_put_csv_position(view_records_export *part, uint8_t position) {
    const shifts_position *held = shifts_position_of(part->subject->roster, position);
    size_t length = 0;
    if (held == NULL) {
        view_records_put_position(part->builder, part->subject, position);
        return;
    }
    while (length < sizeof held->name && held->name[length] != 0) length++;
    view_records_put_csv(part->builder, (core_str_t){held->name, length});
}

void view_records_put_contract_id(view_records_export *part, uint32_t person, int32_t night) {
    const staff_contract *contract = contracts_of(part->subject->book, person, night);
    if (contract != NULL) rows_unsigned(part->builder, VIEW_RECORDS_KEY_NUMBER, contract->contract);
}

void view_records_put_minutes(rows *builder, const contracts_minutes *minutes) {
    words_put_hours_minutes(builder, VIEW_RECORDS_KEY_TIME, minutes->worked);
    rows_literal(builder, ";");
    words_put_hours_minutes(builder, VIEW_RECORDS_KEY_TIME, minutes->night);
    rows_literal(builder, ";");
    words_put_hours_minutes(builder, VIEW_RECORDS_KEY_TIME, minutes->converted);
}

static void view_records_put_approved_on(rows *builder, int32_t approved_on) {
    rows_literal(builder, ";");
    if (approved_on != 0) words_put_date(builder, VIEW_RECORDS_KEY_DAY, approved_on);
    rows_literal(builder, "\n");
}

static void view_records_put_approved_row(view_records_export *part, const staff_schedule_row *row, int32_t approved_on) {
    rows *builder = part->builder;
    int32_t night = eutime_night(row->start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    const staff_contract *contract = contracts_of(part->subject->book, row->person, night);
    contracts_minutes minutes = {0, 0, 0, 0};
    uint8_t break_minutes = contract == NULL ? 0 : contract->break_minutes;
    if (!contracts_shift_minutes(row->start_utc, row->end_utc, break_minutes, &minutes)) minutes.worked = 0;
    view_records_put_csv_name(part, row->person);
    rows_literal(builder, ";");
    view_records_put_contract_id(part, row->person, night);
    rows_literal(builder, ";");
    words_put_date(builder, VIEW_RECORDS_KEY_DAY, night);
    rows_literal(builder, ";");
    view_records_put_span(builder, row->start_utc, row->end_utc);
    rows_literal(builder, ";");
    view_records_put_csv_position(part, row->position);
    rows_literal(builder, ";");
    view_records_put_minutes(builder, &minutes);
    view_records_put_approved_on(builder, approved_on);
}

void view_records_export_schedule(view_records_export *part) {
    const contracts_book *book = part->subject->book;
    int32_t month_day = part->subject->answered->month_day;
    const staff_approval *approval = contracts_approval_of(book, month_day);
    int32_t approved_on = contracts_approved_on(book, month_day);
    const staff_schedule_row *row = NULL;
    contracts_rows_page page = {.rows = &row, .skip = 0, .cap = 1};
    rows_literal(part->builder, "person;contract;date;start;end;position;worked;night;converted;approved_on\n");
    if (approval == NULL) {
        rows_literal(part->builder, "not approved\n");
        return;
    }
    for (page.skip = 0; page.skip < approval->shifts; page.skip++) {
        if (contracts_approved_rows(book, month_day, &page) != 1u) break;
        if (!view_records_page_begin(part)) continue;
        view_records_put_approved_row(part, row, approved_on);
        view_records_page_end(part);
    }
}

void view_records_fill_export(rows *builder, const void *subject) {
    const view_records_subject *view_subject = subject;
    const staff_answered_records *event = view_subject->answered;
    view_records_export part = {.subject = view_subject, .builder = builder};
    part.page.offset = event->offset;
    part.days = (view_records_days){event->month_day, eutime_month_next(event->month_day) - 1};
    rows_begin(builder, VIEW_RECORDS_SHAPE_HEAD);
    if (event->part == STAFF_PART_SCHEDULE) {
        view_records_export_schedule(&part);
    } else {
        view_records_export_hours(&part);
        view_records_export_periods(&part);
    }
    view_records_page_finish(&part);
}

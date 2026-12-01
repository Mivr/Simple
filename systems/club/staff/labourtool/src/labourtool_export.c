#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/labourtool/src/labourtool_export.h"

static const char *const export_names[] = {"month", "part", "offset"};
static const char *const part_words[] = {"schedule", "hours"};

enum { PART_SCHEDULE = 0, PART_HOURS = 1 };

static bool needs_quotes(core_str_t field) {
    size_t position;
    for (position = 0; position < field.len; position++) {
        char byte = field.ptr[position];
        if (byte == ';' || byte == '"' || byte == '\n' || byte == '\r') return true;
    }
    return false;
}

void labourtool_put_csv(core_buf_t *text, core_str_t field) {
    size_t position;
    if (!needs_quotes(field)) {
        core_buf_put_str(text, field);
        return;
    }
    core_buf_put_char(text, '"');
    for (position = 0; position < field.len; position++) {
        if (field.ptr[position] == '"') core_buf_put_char(text, '"');
        core_buf_put_char(text, field.ptr[position]);
    }
    core_buf_put_char(text, '"');
}

void labourtool_put_csv_name(core_buf_t *text, const labourtool_run_t *run, uint32_t person) {
    core_str_t name = people_name(run->people, person);
    if (name.len > 0) {
        labourtool_put_csv(text, name);
        return;
    }
    labourtool_put_name(text, run, person);
}

void labourtool_put_csv_position(core_buf_t *text, const labourtool_run_t *run, uint8_t position) {
    const shifts_position_t *held = shifts_position(run->shifts, position);
    size_t length = 0;
    if (held == NULL) {
        labourtool_put_position(text, run, position);
        return;
    }
    while (length < sizeof held->name && held->name[length] != 0) length++;
    labourtool_put_csv(text, (core_str_t){held->name, length});
}

void labourtool_put_contract_id(core_buf_t *text, const labourtool_run_t *run, uint32_t person, int32_t night) {
    const contracts_contract_t *contract = contracts_of(run->contracts, person, night);
    if (contract != NULL) core_buf_put_u64(text, contract->contract);
}

void labourtool_put_minutes(core_buf_t *text, const contracts_minutes_t *minutes) {
    labourtool_put_hm(text, minutes->worked);
    core_buf_put_char(text, ';');
    labourtool_put_hm(text, minutes->night);
    core_buf_put_char(text, ';');
    labourtool_put_hm(text, minutes->converted);
}

static void put_approved_row(labourtool_export_t *part, const contracts_row_t *row, int32_t approved_on) {
    const labourtool_run_t *run = part->run;
    core_buf_t *text = part->page.text;
    int32_t night = eutime_night(row->start_utc, CLUB_UTC_OFFSET_S);
    const contracts_contract_t *contract = contracts_of(run->contracts, row->person, night);
    contracts_minutes_t minutes = {0, 0, 0, 0};
    if (!contracts_shift_minutes(row->start_utc, row->end_utc, contract == NULL ? 0 : contract->break_minutes,
                                 &minutes)) {
        minutes.worked = 0;
    }
    labourtool_page_begin(&part->page);
    labourtool_put_csv_name(text, run, row->person);
    core_buf_put_char(text, ';');
    labourtool_put_contract_id(text, run, row->person, night);
    core_buf_put_char(text, ';');
    labourtool_put_date(text, night);
    core_buf_put_char(text, ';');
    labourtool_put_clock(text, row->start_utc);
    core_buf_put_char(text, ';');
    labourtool_put_clock(text, row->end_utc);
    core_buf_put_char(text, ';');
    labourtool_put_csv_position(text, run, row->position);
    core_buf_put_char(text, ';');
    labourtool_put_minutes(text, &minutes);
    core_buf_put_char(text, ';');
    labourtool_put_date(text, approved_on);
    labourtool_page_end(&part->page);
}

void labourtool_export_schedule(labourtool_export_t *part) {
    const contracts_approval_t *approval = contracts_approval(part->run->contracts, part->month);
    const contracts_row_t *row = NULL;
    size_t skip;
    int32_t approved_on;
    labourtool_put_line(part->page.text, "person;contract;date;start;end;position;worked;night;converted;approved_on");
    labourtool_page_start(&part->page, part->page.text, part->page.offset);
    if (approval == NULL) {
        labourtool_put_line(part->page.text, "not approved");
        return;
    }
    approved_on = eutime_local_day(approval->decided_utc, CLUB_UTC_OFFSET_S);
    for (skip = 0; skip < approval->shifts; skip++) {
        if (contracts_approved_rows(part->run->contracts, part->month, skip, &row, 1) != 1) break;
        put_approved_row(part, row, approved_on);
    }
}

static bool export_args(labourtool_export_t *part, const json_value_t *args, uint8_t *which, core_buf_t *text) {
    labourtool_arg_t given;
    if (!labourtool_args_known(args, export_names, sizeof export_names / sizeof export_names[0], text)) return false;
    given = labourtool_arg_month(args, "month", &part->month, text);
    if (given == LABOURTOOL_ARG_BAD) return false;
    if (given == LABOURTOOL_ARG_ABSENT) return labourtool_required("month", text);
    given = labourtool_arg_choice(args, "part", part_words, sizeof part_words / sizeof part_words[0], which);
    if (given == LABOURTOOL_ARG_BAD) return labourtool_fail(text, "part: give schedule or hours.");
    if (given == LABOURTOOL_ARG_ABSENT) return labourtool_required("part", text);
    return labourtool_arg_offset(args, &part->page.offset, text);
}

bool labourtool_export(labourtool_run_t *run, const json_value_t *args, core_buf_t *text) {
    labourtool_export_t part;
    uint8_t which = PART_SCHEDULE;
    memset(&part, 0, sizeof part);
    part.run = run;
    part.page.text = text;
    if (!export_args(&part, args, &which, text)) return false;
    part.range.first_month = part.month;
    part.range.last_month = part.month;
    part.range.from_day = part.month;
    part.range.to_day = eutime_month_next(part.month) - 1;
    if (which == PART_SCHEDULE) {
        labourtool_export_schedule(&part);
    } else {
        labourtool_export_hours(&part);
        labourtool_export_periods(&part);
    }
    labourtool_page_finish(&part.page, " more rows");
    return true;
}

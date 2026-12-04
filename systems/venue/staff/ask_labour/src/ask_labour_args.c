#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argday/argday.h"
#include "lib/view/argpick/argpick.h"
#include "systems/venue/staff/ask_labour/src/ask_labour_glue.h"

static const char ask_labour_person_text[] = "person: give a person id or email from people.";
static const char ask_labour_position_text[] = "position: give a position name from shifts list_positions.";
static const char ask_labour_offset_text[] = "offset: give a whole number from 0 to 8192.";

static const args_field ask_labour_days[] = {
    {.name = "date", .wrong = "date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."},
    {.name = "from_date", .wrong = "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."},
    {.name = "to_date", .wrong = "to_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."},
    {.name = "start_date", .wrong = "start_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."},
    {.name = "end_date", .wrong = "end_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."},
    {.name = "register_date",
     .wrong = "register_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."},
    {.name = "medical_date", .wrong = "medical_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."},
};

static const args_field ask_labour_months[] = {
    {.name = "month", .wrong = "month: give a month as YYYY-MM."},
    {.name = "to_month", .wrong = "to_month: give a month as YYYY-MM."},
    {.name = "period_start", .wrong = "period_start: give a month as YYYY-MM."},
};

static const args_field ask_labour_offset_field = {.name = "offset", .wrong = ask_labour_offset_text, .low = 0,
                                                   .high = ASK_LABOUR_OFFSET_MAX};

static const args_field ask_labour_person_field = {.name = "person", .wrong = ask_labour_person_text, .low = 1,
                                                   .high = UINT32_MAX};

_Static_assert(ASK_LABOUR_OFFSET_MAX == 8192, "the offset text says 8192");

static const args_field *ask_labour_named(const args_field *fields, size_t count, const char *name) {
    for (size_t index = 0; index < count; index++) {
        if (strcmp(fields[index].name, name) == 0) return &fields[index];
    }
    return NULL;
}

void ask_labour_offset(const ask_labour_run *run, uint32_t *offset) {
    uint64_t read = 0;
    if (args_u64(run->reader, &ask_labour_offset_field, &read) == ARGS_GIVEN) *offset = (uint32_t)read;
}

static uint32_t ask_labour_person_of(const ask_labour_run *run, const args_ref *ref) {
    if (ref->by_name != 0u) return venue_people_by_email(run->people, ref->name);
    if (ref->number == 0u || ref->number > UINT32_MAX) return 0;
    return venue_people_exists(run->people, (uint32_t)ref->number) ? (uint32_t)ref->number : 0u;
}

void ask_labour_person(const ask_labour_run *run, uint32_t *person) {
    args_ref ref = {.number = 0};
    uint32_t found = 0;
    if (argpick_labour_person(run->reader, &ask_labour_person_field, &ref) != ARGS_GIVEN) return;
    found = ask_labour_person_of(run, &ref);
    if (found == 0u) {
        args_fail(run->reader, ask_labour_person_text);
        return;
    }
    *person = found;
}

void ask_labour_position(const ask_labour_run *run, bool required, uint8_t *position) {
    args_field field = {.name = "position", .missing = required ? "position: required." : NULL,
                        .wrong = ask_labour_position_text};
    args_ref ref = {.number = 0};
    uint8_t found = 0;
    if (argpick_position(run->reader, &field, &ref) != ARGS_GIVEN) return;
    found = shifts_position_by_name(run->state.roster, ref.name);
    if (found == 0u) {
        args_fail(run->reader, ask_labour_position_text);
        return;
    }
    *position = found;
}

args_rc ask_labour_day(const ask_labour_run *run, const char *name, int32_t *day) {
    const args_field *field = ask_labour_named(ask_labour_days, sizeof ask_labour_days / sizeof ask_labour_days[0], name);
    return argday_day_2000(run->reader, field, day);
}

args_rc ask_labour_clearable_day(const ask_labour_run *run, const char *name, int32_t *day) {
    const json_value_t *value = args_value(run->reader, name);
    core_str_t text = {NULL, 0};
    if (!args_failing(run->reader) && json_get_str(value, &text) && text.len == 0u) {
        *day = 0;
        return ARGS_GIVEN;
    }
    return ask_labour_day(run, name, day);
}

args_rc ask_labour_month(const ask_labour_run *run, const char *name, bool required, int32_t *month) {
    const args_field *named =
        ask_labour_named(ask_labour_months, sizeof ask_labour_months / sizeof ask_labour_months[0], name);
    args_field field = {.name = name};
    if (named != NULL) field = *named;
    if (required) field.missing = "month: required.";
    return argday_month(run->reader, &field, month);
}

args_rc ask_labour_whole(const ask_labour_run *run, const args_field *field, uint8_t *value) {
    uint64_t read = 0;
    args_rc given = args_u64(run->reader, field, &read);
    if (given == ARGS_GIVEN) *value = (uint8_t)read;
    return given;
}

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argtext/argtext.h"
#include "systems/venue/staff/ask_shifts/src/ask_shifts_glue.h"

static const char ask_shifts_person_text[] = "person must be a person id or an email";
static const char ask_shifts_position_text[] = "position must be a position name; list_positions shows them";
static const char ask_shifts_slot_text[] = "slot must be an integer from 1 to 255";
static const char ask_shifts_pay_text[] = "pay_cents must be an integer from 0 to 1000000, or null";
static const char ask_shifts_offset_text[] = "offset must be an integer, 0 or more";
static const char ask_shifts_series_text[] = "series_id must be a UUID";

static const args_field ask_shifts_offset_field = {.name = "offset", .missing = NULL,
                                                   .wrong = ask_shifts_offset_text, .bad = NULL, .low = 0,
                                                   .high = 0};

static const args_field ask_shifts_person_required = {.name = "person", .missing = ask_shifts_person_text,
                                                      .wrong = ask_shifts_person_text, .bad = NULL, .low = 0,
                                                      .high = 0};

static const args_field ask_shifts_person_optional = {.name = "person", .missing = NULL,
                                                      .wrong = ask_shifts_person_text, .bad = NULL, .low = 0,
                                                      .high = 0};

static const args_field ask_shifts_position_required = {.name = "position", .missing = ask_shifts_position_text,
                                                        .wrong = ask_shifts_position_text, .bad = NULL, .low = 0,
                                                        .high = 0};

static const args_field ask_shifts_position_optional = {.name = "position", .missing = NULL,
                                                        .wrong = ask_shifts_position_text, .bad = NULL, .low = 0,
                                                        .high = 0};

static const args_field ask_shifts_slot_field = {.name = "slot", .missing = NULL, .wrong = ask_shifts_slot_text,
                                                 .bad = NULL, .low = 1, .high = ASK_SHIFTS_SLOT_MAX};

static const args_field ask_shifts_pay_field = {.name = "pay_cents", .missing = NULL, .wrong = ask_shifts_pay_text,
                                                .bad = NULL, .low = 0, .high = SHIFTS_PAY_MAX_CENTS};

static const args_field ask_shifts_series_field = {.name = "series_id", .missing = ask_shifts_series_text,
                                                   .wrong = ask_shifts_series_text, .bad = NULL, .low = 0,
                                                   .high = 0};

bool ask_shifts_given(const ask_shifts_run *run, const char *name) {
    return args_value(run->reader, name) != NULL;
}

void ask_shifts_offset(const ask_shifts_run *run, uint32_t *offset) {
    const json_value_t *value = NULL;
    uint64_t read = 0;
    if (args_presence(run->reader, &ask_shifts_offset_field, &value) != ARGS_GIVEN) return;
    if (!json_get_u64(value, &read)) {
        args_fail(run->reader, ask_shifts_offset_text);
        return;
    }
    *offset = read > UINT32_MAX ? UINT32_MAX : (uint32_t)read;
}

static bool ask_shifts_has_at(core_str_t text) {
    return text.len != 0u && memchr(text.ptr, '@', text.len) != NULL;
}

void ask_shifts_person(const ask_shifts_run *run, bool required, uint32_t *person) {
    const args_field *field = required ? &ask_shifts_person_required : &ask_shifts_person_optional;
    const json_value_t *value = NULL;
    uint64_t number = 0;
    core_str_t email = {NULL, 0};
    if (args_presence(run->reader, field, &value) != ARGS_GIVEN) return;
    if (json_get_u64(value, &number) && number >= 1u && number <= UINT32_MAX) {
        *person = (uint32_t)number;
        return;
    }
    if (!json_get_str(value, &email) || !ask_shifts_has_at(email)) {
        args_fail(run->reader, ask_shifts_person_text);
        return;
    }
    *person = venue_people_by_email(run->people, email);
    if (*person == 0u) ask_shifts_fail_shown(run, "person: no person with the email ", email, "");
}

void ask_shifts_position(const ask_shifts_run *run, bool required, uint8_t *position) {
    const args_field *field = required ? &ask_shifts_position_required : &ask_shifts_position_optional;
    core_str_t name = {NULL, 0};
    if (args_string(run->reader, field, &name) != ARGS_GIVEN) return;
    if (name.len == 0u) {
        args_fail(run->reader, ask_shifts_position_text);
        return;
    }
    *position = shifts_position_by_name(run->state.roster, name);
    if (*position == 0u) ask_shifts_fail_shown(run, "unknown position ", name, "; list_positions shows them");
}

void ask_shifts_slot(const ask_shifts_run *run, uint8_t *slot) {
    uint64_t read = 0;
    if (args_u64(run->reader, &ask_shifts_slot_field, &read) == ARGS_GIVEN) *slot = (uint8_t)read;
}

void ask_shifts_pay(const ask_shifts_run *run, bool *given, int32_t *cents) {
    const json_value_t *value = NULL;
    int64_t read = 0;
    if (args_presence(run->reader, &ask_shifts_pay_field, &value) != ARGS_GIVEN) return;
    *given = true;
    if (json_type(value) == JSON_NULL) return;
    if (args_i64(run->reader, &ask_shifts_pay_field, &read) == ARGS_GIVEN) *cents = (int32_t)read;
}

void ask_shifts_series(const ask_shifts_run *run, uint8_t series[STAFF_ID_BYTES]) {
    (void)argtext_uuid(run->reader, &ask_shifts_series_field, series);
}

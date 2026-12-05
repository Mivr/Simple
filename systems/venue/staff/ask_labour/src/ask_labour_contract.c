#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argnum/argnum.h"
#include "lib/view/argpick/argpick.h"
#include "systems/venue/staff/ask_labour/src/ask_labour_glue.h"

enum { ASK_LABOUR_QUARTER_MINUTES = 15, ASK_LABOUR_QUARTERS_MIN = 4, ASK_LABOUR_QUARTERS_MAX = 32 };

static const char *const ask_labour_kind_words[] = {"part_time", "full_time", "owner", "civil"};

static const args_keys ask_labour_kinds = {.names = ask_labour_kind_words, .count = 4};

static const args_field ask_labour_contract_field = {.name = "contract",
                                                     .wrong = "contract: give a whole number from 1 to 64.",
                                                     .low = 1, .high = STAFF_CONTRACTS_MAX};

static const args_field ask_labour_kind_field = {.name = "kind",
                                                 .wrong = "kind: give part_time, full_time, owner or civil."};

static const args_field ask_labour_daily_field = {.name = "daily_hours",
                                                  .wrong = "daily_hours: give hours from 1 to 8 in quarter hours.",
                                                  .low = ASK_LABOUR_QUARTERS_MIN, .high = ASK_LABOUR_QUARTERS_MAX};

static const args_field ask_labour_reference_field = {.name = "reference_months",
                                                      .wrong = "reference_months: give 0 to 4.", .low = 0,
                                                      .high = STAFF_REFERENCE_MONTHS_MAX};

static const args_field ask_labour_break_field = {.name = "break_minutes",
                                                  .wrong = "break_minutes: give a whole number from 0 to 60.",
                                                  .low = 0, .high = STAFF_BREAK_MAX};

static const args_field ask_labour_night_field = {.name = "night_worker", .wrong = "night_worker: give true or false."};

_Static_assert(STAFF_CONTRACTS_MAX == 64 && STAFF_BREAK_MAX == 60, "the contract texts say 64 and 60");
_Static_assert(STAFF_REFERENCE_MONTHS_MAX == 4, "the reference text says 0 to 4");
_Static_assert(STAFF_KIND_PART_TIME == 1 && STAFF_KIND_CIVIL == 4, "the kind words are kinds 1 to 4 in order");

static bool ask_labour_hours_kind(uint8_t kind) {
    return kind == STAFF_KIND_PART_TIME || kind == STAFF_KIND_FULL_TIME;
}

static void ask_labour_mark(ask_labour_contract_args *args, args_rc given, uint32_t bit) {
    if (given == ARGS_GIVEN) args->given |= bit;
}

static void ask_labour_number(const ask_labour_run *run, ask_labour_contract_args *args) {
    uint64_t read = 0;
    core_buf_t *text = NULL;
    if (args_u64(run->reader, &ask_labour_contract_field, &read) != ARGS_GIVEN) return;
    if (contracts_get(run->book, (uint16_t)read) != NULL) {
        args->values.contract = (uint16_t)read;
        args->given |= ASK_LABOUR_GIVEN_CONTRACT;
        return;
    }
    text = ask_labour_failure(run);
    if (text == NULL) return;
    ask_labour_put(text, "contract: no contract ");
    core_buf_put_u64(text, read);
    ask_labour_put(text, ".");
}

static void ask_labour_kind_and_hours(const ask_labour_run *run, ask_labour_contract_args *args) {
    argpick_choice choice = {.words = &ask_labour_kinds};
    uint16_t quarters = 0;
    args_rc given = argpick_exact_word(run->reader, &ask_labour_kind_field, &choice);
    if (given == ARGS_GIVEN) args->values.kind = (uint8_t)(choice.choice + STAFF_KIND_PART_TIME);
    ask_labour_mark(args, given, ASK_LABOUR_GIVEN_KIND);
    given = argnum_daily_hours(run->reader, &ask_labour_daily_field, &quarters);
    if (given == ARGS_GIVEN) args->values.daily_minutes = (uint16_t)(quarters * ASK_LABOUR_QUARTER_MINUTES);
    ask_labour_mark(args, given, ASK_LABOUR_GIVEN_DAILY);
}

static void ask_labour_days(const ask_labour_run *run, ask_labour_contract_args *args) {
    staff_contract *values = &args->values;
    ask_labour_mark(args, ask_labour_day(run, "start_date", &values->start_day), ASK_LABOUR_GIVEN_START);
    ask_labour_mark(args, ask_labour_clearable_day(run, "end_date", &values->end_day), ASK_LABOUR_GIVEN_END);
}

static void ask_labour_reference(const ask_labour_run *run, ask_labour_contract_args *args) {
    staff_contract *values = &args->values;
    args_rc given = ask_labour_whole(run, &ask_labour_reference_field, &values->reference_months);
    ask_labour_mark(args, given, ASK_LABOUR_GIVEN_REFERENCE);
    given = ask_labour_month(run, "period_start", false, &values->period_start_day);
    ask_labour_mark(args, given, ASK_LABOUR_GIVEN_PERIOD);
    given = ask_labour_whole(run, &ask_labour_break_field, &values->break_minutes);
    ask_labour_mark(args, given, ASK_LABOUR_GIVEN_BREAK);
}

static void ask_labour_checks(const ask_labour_run *run, ask_labour_contract_args *args) {
    staff_contract *values = &args->values;
    args_rc given = ask_labour_clearable_day(run, "register_date", &values->register_day);
    ask_labour_mark(args, given, ASK_LABOUR_GIVEN_REGISTER);
    given = ask_labour_clearable_day(run, "medical_date", &values->medical_day);
    ask_labour_mark(args, given, ASK_LABOUR_GIVEN_MEDICAL);
    ask_labour_mark(args, args_bool(run->reader, &ask_labour_night_field, &args->night_worker), ASK_LABOUR_GIVEN_NIGHT);
    if (args_value(run->reader, "position") == NULL) return;
    ask_labour_position(run, false, &values->position);
    if (!args_failing(run->reader)) args->given |= ASK_LABOUR_GIVEN_POSITION;
}

static void ask_labour_required(const ask_labour_run *run, const ask_labour_contract_args *args) {
    uint32_t given = args->given;
    if (args_failing(run->reader) || (given & ASK_LABOUR_GIVEN_CONTRACT) != 0u) return;
    if ((given & ASK_LABOUR_GIVEN_PERSON) == 0u) {
        args_fail(run->reader, "person: required.");
    } else if ((given & ASK_LABOUR_GIVEN_KIND) == 0u) {
        args_fail(run->reader, "kind: required.");
    } else if ((given & ASK_LABOUR_GIVEN_START) == 0u) {
        args_fail(run->reader, "start_date: required.");
    } else if ((given & ASK_LABOUR_GIVEN_DAILY) == 0u && ask_labour_hours_kind(args->values.kind)) {
        args_fail(run->reader, "daily_hours: required.");
    }
}

void ask_labour_contract_read(const ask_labour_run *run, ask_labour_contract_args *args) {
    ask_labour_number(run, args);
    if (args_value(run->reader, "person") != NULL) {
        ask_labour_person(run, &args->values.person);
        if (!args_failing(run->reader)) args->given |= ASK_LABOUR_GIVEN_PERSON;
    }
    ask_labour_kind_and_hours(run, args);
    ask_labour_days(run, args);
    ask_labour_reference(run, args);
    ask_labour_checks(run, args);
    ask_labour_required(run, args);
}

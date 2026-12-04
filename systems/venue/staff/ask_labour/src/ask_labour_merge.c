#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/staff/ask_labour/src/ask_labour_glue.h"

static bool ask_labour_has(const ask_labour_contract_args *args, uint32_t bit) {
    return (args->given & bit) != 0u;
}

static bool ask_labour_without_hours(uint8_t kind) {
    return kind == STAFF_KIND_OWNER || kind == STAFF_KIND_CIVIL;
}

static bool ask_labour_declared_kind(uint8_t kind) {
    return kind >= STAFF_KIND_PART_TIME && kind <= STAFF_KIND_OWNER;
}

static void ask_labour_take_terms(const ask_labour_contract_args *args, staff_contract *merged) {
    const staff_contract *values = &args->values;
    if (ask_labour_has(args, ASK_LABOUR_GIVEN_PERSON)) merged->person = values->person;
    if (ask_labour_has(args, ASK_LABOUR_GIVEN_KIND)) merged->kind = values->kind;
    if (ask_labour_has(args, ASK_LABOUR_GIVEN_DAILY)) merged->daily_minutes = values->daily_minutes;
    if (ask_labour_has(args, ASK_LABOUR_GIVEN_START)) merged->start_day = values->start_day;
    if (ask_labour_has(args, ASK_LABOUR_GIVEN_END)) merged->end_day = values->end_day;
    if (ask_labour_has(args, ASK_LABOUR_GIVEN_REFERENCE)) merged->reference_months = values->reference_months;
}

static void ask_labour_take_checks(const ask_labour_contract_args *args, staff_contract *merged) {
    const staff_contract *values = &args->values;
    if (ask_labour_has(args, ASK_LABOUR_GIVEN_PERIOD)) merged->period_start_day = values->period_start_day;
    if (ask_labour_has(args, ASK_LABOUR_GIVEN_BREAK)) merged->break_minutes = values->break_minutes;
    if (ask_labour_has(args, ASK_LABOUR_GIVEN_REGISTER)) merged->register_day = values->register_day;
    if (ask_labour_has(args, ASK_LABOUR_GIVEN_MEDICAL)) merged->medical_day = values->medical_day;
    if (ask_labour_has(args, ASK_LABOUR_GIVEN_NIGHT)) merged->flags = args->night_worker ? CONTRACTS_NIGHT_WORKER : 0u;
    if (ask_labour_has(args, ASK_LABOUR_GIVEN_POSITION)) merged->position = values->position;
}

static void ask_labour_clear_implied(const ask_labour_contract_args *args, staff_contract *merged) {
    if (ask_labour_has(args, ASK_LABOUR_GIVEN_KIND) && ask_labour_without_hours(merged->kind)) {
        if (!ask_labour_has(args, ASK_LABOUR_GIVEN_DAILY)) merged->daily_minutes = 0;
        if (!ask_labour_has(args, ASK_LABOUR_GIVEN_REFERENCE)) merged->reference_months = 0;
    }
    if (merged->reference_months == 0u && !ask_labour_has(args, ASK_LABOUR_GIVEN_PERIOD)) merged->period_start_day = 0;
}

static bool ask_labour_daily_fits(const staff_contract *contract) {
    if (contract->kind == STAFF_KIND_PART_TIME) {
        return contract->daily_minutes >= CONTRACTS_PART_TIME_MINUTES_MIN &&
               contract->daily_minutes <= ASK_LABOUR_PART_TIME_MINUTES_MAX;
    }
    if (contract->kind == STAFF_KIND_FULL_TIME) return contract->daily_minutes == CONTRACTS_FULL_TIME_MINUTES;
    return contract->daily_minutes == 0u;
}

static void ask_labour_merged_ok(const ask_labour_run *run, const staff_contract *contract) {
    if (!ask_labour_daily_fits(contract)) {
        args_fail(run->reader, "daily_hours: give 1 to 7.75 for part_time, 8 for full_time, none for owner or civil.");
    } else if (ask_labour_without_hours(contract->kind) && contract->reference_months != 0u) {
        args_fail(run->reader, "reference_months: give 0 for owner or civil.");
    } else if (contract->reference_months > 0u && contract->period_start_day == 0) {
        args_fail(run->reader, "period_start: required with reference_months above 0.");
    } else if (contract->reference_months == 0u && contract->period_start_day != 0) {
        args_fail(run->reader, "period_start: only with reference_months above 0.");
    }
}

void ask_labour_contract_merge(const ask_labour_run *run, const ask_labour_contract_args *args,
                               staff_contract *merged) {
    const staff_contract *held = contracts_get(run->book, args->values.contract);
    memset(merged, 0, sizeof *merged);
    if (args_failing(run->reader)) return;
    if (ask_labour_has(args, ASK_LABOUR_GIVEN_CONTRACT) && held != NULL) *merged = *held;
    memset(merged->reserved, 0, sizeof merged->reserved);
    ask_labour_take_terms(args, merged);
    ask_labour_take_checks(args, merged);
    ask_labour_clear_implied(args, merged);
    ask_labour_merged_ok(run, merged);
}

static int32_t ask_labour_last_day(const staff_contract *contract) {
    return contract->end_day == 0 ? STAFF_DAY_MAX : contract->end_day;
}

static bool ask_labour_shares_days(const staff_contract *contract, const staff_contract *other) {
    if (other->contract == contract->contract || other->person != contract->person) return false;
    if (!ask_labour_declared_kind(other->kind)) return false;
    return other->start_day <= ask_labour_last_day(contract) && contract->start_day <= ask_labour_last_day(other);
}

static const staff_contract *ask_labour_overlapping(const ask_labour_run *run, const staff_contract *contract) {
    if (!ask_labour_declared_kind(contract->kind)) return NULL;
    for (uint16_t number = 1; number <= CONTRACTS_CAP; number++) {
        const staff_contract *other = contracts_get(run->book, number);
        if (other == NULL) return NULL;
        if (ask_labour_shares_days(contract, other)) return other;
    }
    return NULL;
}

static void ask_labour_refuse_overlap(const ask_labour_run *run, const staff_contract *contract,
                                      const staff_contract *other) {
    core_buf_t *text = ask_labour_failure(run);
    if (text == NULL) return;
    ask_labour_put(text, "Refused: ");
    ask_labour_put_person(run, text, other->person);
    ask_labour_put(text, " already has contract ");
    core_buf_put_u64(text, other->contract);
    ask_labour_put(text, " on ");
    ask_labour_put_day(text, other->start_day > contract->start_day ? other->start_day : contract->start_day);
    ask_labour_put(text, "; end it first. Nothing changed.");
}

void ask_labour_contract_checks(const ask_labour_run *run, const ask_labour_contract_args *args,
                                const staff_contract *merged) {
    const staff_contract *held = contracts_get(run->book, args->values.contract);
    const staff_contract *other = NULL;
    if (args_failing(run->reader)) return;
    if (held != NULL && ask_labour_has(args, ASK_LABOUR_GIVEN_CONTRACT) && held->person != merged->person) {
        args_fail(run->reader, "Refused: the person of a contract cannot change; add a new contract. Nothing changed.");
        return;
    }
    other = ask_labour_overlapping(run, merged);
    if (other != NULL) ask_labour_refuse_overlap(run, merged, other);
}

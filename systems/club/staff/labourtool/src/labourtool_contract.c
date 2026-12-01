#include <string.h>

#include "systems/club/staff/labourtool/src/labourtool_contract_args.h"

enum { PART_TIME_MINUTES_MAX = 465 };

static bool employed_or_owner(uint8_t kind) {
    return kind >= CONTRACTS_PART_TIME && kind <= CONTRACTS_OWNER;
}

static bool without_hours(uint8_t kind) {
    return kind == CONTRACTS_OWNER || kind == CONTRACTS_CIVIL;
}

static void take(uint32_t given, uint32_t bit, int32_t value, int32_t *field) {
    if ((given & bit) != 0) *field = value;
}

static void merge_values(const labourtool_contract_args_t *read, contracts_contract_t *out) {
    const contracts_contract_t *values = &read->values;
    uint32_t given = read->given;
    if ((given & LABOURTOOL_GIVEN_PERSON) != 0) out->person = values->person;
    if ((given & LABOURTOOL_GIVEN_KIND) != 0) out->kind = values->kind;
    if ((given & LABOURTOOL_GIVEN_DAILY) != 0) out->daily_minutes = values->daily_minutes;
    take(given, LABOURTOOL_GIVEN_START, values->start_day, &out->start_day);
    take(given, LABOURTOOL_GIVEN_END, values->end_day, &out->end_day);
    if ((given & LABOURTOOL_GIVEN_REFERENCE) != 0) out->reference_months = values->reference_months;
    take(given, LABOURTOOL_GIVEN_PERIOD, values->period_start_day, &out->period_start_day);
    if ((given & LABOURTOOL_GIVEN_BREAK) != 0) out->break_minutes = values->break_minutes;
    take(given, LABOURTOOL_GIVEN_REGISTER, values->register_day, &out->register_day);
    take(given, LABOURTOOL_GIVEN_MEDICAL, values->medical_day, &out->medical_day);
    if ((given & LABOURTOOL_GIVEN_NIGHT) != 0) {
        out->flags = read->night_worker ? CONTRACTS_NIGHT_WORKER : 0;
    }
    if ((given & LABOURTOOL_GIVEN_POSITION) != 0) out->position = values->position;
}

static void clear_implied(const labourtool_contract_args_t *read, contracts_contract_t *out) {
    uint32_t given = read->given;
    if ((given & LABOURTOOL_GIVEN_KIND) != 0 && without_hours(out->kind)) {
        if ((given & LABOURTOOL_GIVEN_DAILY) == 0) out->daily_minutes = 0;
        if ((given & LABOURTOOL_GIVEN_REFERENCE) == 0) out->reference_months = 0;
    }
    if (out->reference_months == 0 && (given & LABOURTOOL_GIVEN_PERIOD) == 0) out->period_start_day = 0;
}

static bool daily_fits(const contracts_contract_t *contract) {
    if (contract->kind == CONTRACTS_PART_TIME) {
        return contract->daily_minutes >= CONTRACTS_PART_TIME_MINUTES_MIN &&
               contract->daily_minutes <= PART_TIME_MINUTES_MAX;
    }
    if (contract->kind == CONTRACTS_FULL_TIME) return contract->daily_minutes == CONTRACTS_FULL_TIME_MINUTES;
    return contract->daily_minutes == 0;
}

static bool merged_ok(const contracts_contract_t *contract, core_buf_t *text) {
    if (!daily_fits(contract)) {
        return labourtool_fail(text,
                               "daily_hours: give 1 to 7.75 for part_time, 8 for full_time, none for owner or civil.");
    }
    if (without_hours(contract->kind) && contract->reference_months != 0) {
        return labourtool_fail(text, "reference_months: give 0 for owner or civil.");
    }
    if (contract->reference_months > 0 && contract->period_start_day == 0) {
        return labourtool_fail(text, "period_start: required with reference_months above 0.");
    }
    if (contract->reference_months == 0 && contract->period_start_day != 0) {
        return labourtool_fail(text, "period_start: only with reference_months above 0.");
    }
    return true;
}

bool labourtool_merge_contract(const labourtool_run_t *run, const labourtool_contract_args_t *read,
                               contracts_contract_t *out, core_buf_t *text) {
    const contracts_contract_t *held = contracts_get(run->contracts, read->values.contract);
    memset(out, 0, sizeof *out);
    if ((read->given & LABOURTOOL_GIVEN_CONTRACT) != 0 && held != NULL) *out = *held;
    merge_values(read, out);
    clear_implied(read, out);
    return merged_ok(out, text);
}

static int32_t last_day(const contracts_contract_t *contract) {
    return contract->end_day == 0 ? CONTRACTS_DAY_MAX : contract->end_day;
}

static const contracts_contract_t *overlapping(const labourtool_run_t *run, const contracts_contract_t *contract,
                                               int32_t *first_shared) {
    uint32_t index;
    if (!employed_or_owner(contract->kind)) return NULL;
    for (index = 0; index < run->contracts->n_contracts && index < CONTRACTS_CAP; index++) {
        const contracts_contract_t *other = &run->contracts->contracts[index];
        if (other->contract == contract->contract || other->person != contract->person) continue;
        if (!employed_or_owner(other->kind)) continue;
        if (other->start_day > last_day(contract) || contract->start_day > last_day(other)) continue;
        *first_shared = other->start_day > contract->start_day ? other->start_day : contract->start_day;
        return other;
    }
    return NULL;
}

static bool refuse_overlap(core_buf_t *text, const labourtool_run_t *run, const contracts_contract_t *other,
                           int32_t first_shared) {
    labourtool_put(text, "Refused: ");
    labourtool_put_person(text, run, other->person);
    labourtool_put(text, " already has contract ");
    core_buf_put_u64(text, other->contract);
    labourtool_put(text, " on ");
    labourtool_put_date(text, first_shared);
    return labourtool_fail(text, "; end it first. Nothing changed.");
}

static bool prechecked(const labourtool_run_t *run, const labourtool_contract_args_t *read,
                       const contracts_contract_t *merged, core_buf_t *text) {
    const contracts_contract_t *held = contracts_get(run->contracts, read->values.contract);
    const contracts_contract_t *other;
    int32_t first_shared = 0;
    if (held != NULL && (read->given & LABOURTOOL_GIVEN_CONTRACT) != 0 && held->person != merged->person) {
        return labourtool_fail(text, "Refused: the person of a contract cannot change; add a new contract. Nothing "
                                     "changed.");
    }
    other = overlapping(run, merged, &first_shared);
    if (other != NULL) return refuse_overlap(text, run, other, first_shared);
    return true;
}

static bool answer(labourtool_run_t *run, const labourtool_result_t *result, const contracts_contract_t *merged,
                   core_buf_t *text) {
    contracts_contract_t set;
    const contracts_contract_t *shown;
    if (result->outcome == LABOURTOOL_NO_FACT) {
        labourtool_put_line(text, "Unchanged.");
        labourtool_put_contract_line(text, run, merged);
        return true;
    }
    if (!labourtool_fact(run->ctx, result, CONTRACTS_CONTRACT_SET, &set, sizeof set)) {
        return labourtool_not_recorded(text, merged->contract == 0 ? "added" : "changed");
    }
    shown = contracts_get(run->contracts, set.contract);
    labourtool_put(text, merged->contract == 0 ? "Added contract " : "Changed contract ");
    core_buf_put_u64(text, set.contract);
    if (merged->contract == 0) {
        labourtool_put(text, " for ");
        labourtool_put_person(text, run, set.person);
    }
    labourtool_put_line(text, ".");
    labourtool_put_contract_line(text, run, shown != NULL ? shown : &set);
    return true;
}

bool labourtool_set_contract(labourtool_run_t *run, const json_value_t *args, core_buf_t *text) {
    labourtool_contract_args_t read;
    contracts_contract_t merged;
    labourtool_result_t result;
    int32_t first_shared = 0;
    memset(&read, 0, sizeof read);
    if (!labourtool_read_contract_args(run, args, &read, text)) return false;
    if (!labourtool_merge_contract(run, &read, &merged, text)) return false;
    if (!prechecked(run, &read, &merged, text)) return false;
    result = labourtool_submit(run->ctx, CONTRACTS_PUT, &merged, sizeof merged, CONTRACTS_CONTRACT_SET);
    if (result.outcome == LABOURTOOL_NOT_RECORDED) {
        return labourtool_not_recorded(text, merged.contract == 0 ? "added" : "changed");
    }
    if (result.outcome != LABOURTOOL_REFUSED) return answer(run, &result, &merged, text);
    if (result.reason == CONTRACTS_REJECT_OVERLAP && overlapping(run, &merged, &first_shared) != NULL) {
        return refuse_overlap(text, run, overlapping(run, &merged, &first_shared), first_shared);
    }
    return labourtool_refuse(text, LABOURTOOL_OBJECT_CONTRACT, result.reason, "changed");
}

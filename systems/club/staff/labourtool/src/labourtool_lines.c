#include "systems/club/staff/labourtool/src/labourtool_internal.h"

static void put_date_or(core_buf_t *text, int32_t day, const char *none) {
    if (day == 0) {
        labourtool_put(text, none);
        return;
    }
    labourtool_put_date(text, day);
}

static void put_daily(core_buf_t *text, const contracts_contract_t *contract) {
    if (contract->daily_minutes == 0) {
        labourtool_put(text, "no daily hours");
        return;
    }
    labourtool_put_hm(text, contract->daily_minutes);
    labourtool_put(text, " a day");
}

static void put_summarised(core_buf_t *text, const contracts_contract_t *contract) {
    if (contract->reference_months == 0) {
        labourtool_put(text, "no summarised time");
        return;
    }
    labourtool_put(text, "summarised ");
    labourtool_put_count(text, contract->reference_months, "month", "months");
    labourtool_put(text, " from ");
    labourtool_put_month(text, contract->period_start_day);
}

void labourtool_put_terms(core_buf_t *text, const contracts_contract_t *contract) {
    put_daily(text, contract);
    labourtool_put(text, ", ");
    put_summarised(text, contract);
}

static void put_flags(core_buf_t *text, const labourtool_run_t *run, const contracts_contract_t *contract) {
    if ((contract->flags & CONTRACTS_NIGHT_WORKER) != 0) labourtool_put(text, " | night worker");
    if (contract->position != 0) {
        labourtool_put(text, " | position ");
        labourtool_put_position(text, run, contract->position);
    }
    if (contract->break_minutes == 0) return;
    labourtool_put(text, " | break ");
    core_buf_put_u64(text, contract->break_minutes);
    labourtool_put(text, " min");
}

void labourtool_put_contract_line(core_buf_t *text, const labourtool_run_t *run, const contracts_contract_t *contract) {
    labourtool_put(text, "Contract ");
    core_buf_put_u64(text, contract->contract);
    labourtool_put(text, " | ");
    labourtool_put_person(text, run, contract->person);
    labourtool_put(text, " | ");
    labourtool_put(text, labourtool_kind_word(contract->kind));
    labourtool_put(text, " | ");
    put_daily(text, contract);
    labourtool_put(text, " | ");
    put_summarised(text, contract);
    labourtool_put(text, " | ");
    labourtool_put_date(text, contract->start_day);
    labourtool_put(text, " to ");
    put_date_or(text, contract->end_day, "open");
    labourtool_put(text, " | register ");
    put_date_or(text, contract->register_day, "not yet");
    labourtool_put(text, " | medical ");
    put_date_or(text, contract->medical_day, "none");
    put_flags(text, run, contract);
    core_buf_put_char(text, '\n');
}

static void put_role_names(core_buf_t *text, const labourtool_run_t *run, uint8_t role) {
    uint8_t position;
    bool any = false;
    for (position = 1; position <= SHIFTS_POSITIONS_CAP; position++) {
        if (shifts_position(run->shifts, position) == NULL) continue;
        if (contracts_role(run->contracts, position) != role) continue;
        if (any) labourtool_put(text, ", ");
        labourtool_put_position(text, run, position);
        any = true;
    }
    if (!any) labourtool_put(text, "none");
}

void labourtool_put_positions_line(core_buf_t *text, const labourtool_run_t *run) {
    labourtool_put(text, "Positions: bar ");
    put_role_names(text, run, CONTRACTS_ROLE_BAR);
    labourtool_put(text, "; door ");
    put_role_names(text, run, CONTRACTS_ROLE_DOOR);
    labourtool_put_line(text, "; others not counted.");
}

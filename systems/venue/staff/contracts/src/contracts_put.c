#include <string.h>

#include "systems/venue/staff/contracts/src/contracts_glue.h"

static uint8_t unknown_problem(const contracts_scene *scene, const staff_contract *contract) {
    if (!venue_people_exists(scene->people, contract->person)) return STAFF_CONTRACT_REASON_UNKNOWN;
    if (contract->contract != 0 && contracts_get(scene->book, contract->contract) == NULL) {
        return STAFF_CONTRACT_REASON_UNKNOWN;
    }
    if (contract->position != 0 && shifts_position_of(scene->roster, contract->position) == NULL) {
        return STAFF_CONTRACT_REASON_UNKNOWN;
    }
    return CONTRACTS_VALID;
}

static uint8_t put_problem(const contracts_scene *scene, const staff_contract *contract, contracts_result *result) {
    const staff_contract *held;
    const staff_contract *other;
    uint8_t problem = contracts_contract_problem(contract);
    if (problem == CONTRACTS_VALID) problem = contracts_contract_date_problem(contract);
    if (problem == CONTRACTS_VALID) problem = unknown_problem(scene, contract);
    if (problem != CONTRACTS_VALID) return problem;
    held = contracts_get(scene->book, contract->contract);
    if (held != NULL && held->person != contract->person) return STAFF_CONTRACT_REASON_FIXED;
    other = contracts_overlaps(scene->book, contract);
    if (other == NULL) return CONTRACTS_VALID;
    result->shifts = other->contract;
    result->month_day = other->start_day > contract->start_day ? other->start_day : contract->start_day;
    return STAFF_CONTRACT_REASON_OVERLAP;
}

static void put_decide(ev_out *out, const contracts_scene *scene, const contracts_request *request,
                       staff_contract *contract) {
    const staff_contract *held = contracts_get(scene->book, contract->contract);
    contracts_result result = {.person = contract->person, .contract = contract->contract,
                               .subject = contract->contract};
    if (held != NULL && memcmp(held, contract, sizeof *held) == 0) {
        result.outcome = STAFF_OUTCOME_UNCHANGED;
    } else if (held == NULL && contracts_used(scene->book) >= CONTRACTS_CAP) {
        result.reason = STAFF_CONTRACT_REASON_FULL;
        (void)contracts_refuse(out, request, &result);
        return;
    } else {
        if (held == NULL) contract->contract = (uint16_t)(contracts_used(scene->book) + 1u);
        if (!contracts_emit_contract_set(out, contract)) return;
        result.outcome = STAFF_OUTCOME_CHANGED;
        result.contract = contract->contract;
        result.shifts = held == NULL ? 1u : 0u;
    }
    (void)contracts_answer(out, request, &result);
}

void contracts_on_put(const ev_view *view, const ev_head *head, const staff_put_contract *event, ev_out *out) {
    contracts_scene scene;
    contracts_request request = {.call = &event->call, .command = STAFF_CONTRACT_COMMAND_PUT};
    staff_contract contract = contracts_contract_of_request(event);
    contracts_result result = {.person = contract.person, .contract = contract.contract,
                               .subject = contract.contract};
    (void)head;
    if (!contracts_open_scene(&scene, view) || !contracts_call_holds(&event->call)) return;
    result.reason = put_problem(&scene, &contract, &result);
    if (result.reason != CONTRACTS_VALID) {
        (void)contracts_refuse(out, &request, &result);
        return;
    }
    put_decide(out, &scene, &request, &contract);
}

static uint8_t role_problem(const contracts_scene *scene, const staff_put_role *event) {
    if (event->role > STAFF_ROLE_LAST || !contracts_bytes_zero(event->reserved, sizeof event->reserved)) {
        return STAFF_CONTRACT_REASON_BAD_FIELD;
    }
    if (event->position > CONTRACTS_ROLES_CAP || shifts_position_of(scene->roster, event->position) == NULL) {
        return STAFF_CONTRACT_REASON_UNKNOWN;
    }
    return CONTRACTS_VALID;
}

static void role_decide(ev_out *out, const contracts_scene *scene, const contracts_request *request,
                        const staff_put_role *event) {
    staff_role fact = {.position = event->position, .role = event->role};
    contracts_result result = {.position = event->position, .role = event->role, .subject = event->position};
    if (contracts_role_of(scene->book, event->position) == event->role) {
        result.outcome = STAFF_OUTCOME_UNCHANGED;
    } else if (contracts_emit_role_set(out, &fact)) {
        result.outcome = STAFF_OUTCOME_CHANGED;
    } else {
        return;
    }
    (void)contracts_answer(out, request, &result);
}

void contracts_on_put_role(const ev_view *view, const ev_head *head, const staff_put_role *event, ev_out *out) {
    contracts_scene scene;
    contracts_request request = {.call = &event->call, .command = STAFF_CONTRACT_COMMAND_PUT_ROLE};
    contracts_result result = {.position = event->position, .subject = event->position};
    result.role = event->role <= STAFF_ROLE_LAST ? event->role : STAFF_ROLE_NONE;
    (void)head;
    if (!contracts_open_scene(&scene, view) || !contracts_call_holds(&event->call)) return;
    result.reason = role_problem(&scene, event);
    if (result.reason != CONTRACTS_VALID) {
        (void)contracts_refuse(out, &request, &result);
        return;
    }
    role_decide(out, &scene, &request, event);
}

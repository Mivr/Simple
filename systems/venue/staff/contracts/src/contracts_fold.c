#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/contracts/src/contracts_glue.h"

static bool contract_fact_ok(const contracts_book *book, const staff_contract *contract) {
    if (contracts_contract_problem(contract) != CONTRACTS_VALID) return false;
    if (contracts_contract_date_problem(contract) != CONTRACTS_VALID || contract->person == 0) return false;
    return contract->contract >= 1 && contract->contract <= contracts_used(book) + 1u &&
           contract->contract <= CONTRACTS_CAP;
}

void contracts_book_on_contract_set(contracts_book *state, const ev_head *head, const staff_contract *event) {
    (void)head;
    if (!contract_fact_ok(state, event)) {
        contracts_count_up(&state->n_rejected);
        return;
    }
    state->contract[event->contract - 1u] = *event;
    if (event->contract > contracts_used(state)) state->n_contracts = event->contract;
}

void contracts_book_on_role_set(contracts_book *state, const ev_head *head, const staff_role *event) {
    (void)head;
    if (event->position == 0 || event->position > CONTRACTS_ROLES_CAP || event->role > STAFF_ROLE_LAST ||
        !contracts_bytes_zero(event->reserved, sizeof event->reserved)) {
        contracts_count_up(&state->n_rejected);
        return;
    }
    memset(&state->role[event->position - 1u], 0, sizeof state->role[0]);
    state->role[event->position - 1u].position = event->position;
    state->role[event->position - 1u].role = event->role;
}

void contracts_book_on_rejected(contracts_book *state, const ev_head *head, const staff_contract_refusal *event) {
    (void)head;
    (void)event;
    contracts_count_up(&state->n_rejected);
}

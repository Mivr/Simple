#include <string.h>

#include "systems/club/people/peopletool/src/peopletool_impl.h"

peopletool_result_t peopletool_unchanged(void) {
    peopletool_result_t result;
    memset(&result, 0, sizeof result);
    result.outcome = PEOPLETOOL_UNCHANGED;
    return result;
}

peopletool_result_t peopletool_not_recorded(void) {
    peopletool_result_t result = peopletool_unchanged();
    result.outcome = PEOPLETOOL_NOT_RECORDED;
    return result;
}

static void read_rejected(const ev_t *fact, peopletool_result_t *result) {
    result->outcome = PEOPLETOOL_REFUSED;
    if (!ev_get(fact, people_type(PEOPLE_REJECTED), &result->rejected, sizeof result->rejected)) {
        memset(&result->rejected, 0, sizeof result->rejected);
    }
}

static void read_fact(const ev_t *fact, peopletool_result_t *result) {
    people_text_t added;
    if (fact->h.type == PEOPLE_REJECTED) {
        read_rejected(fact, result);
        return;
    }
    if (result->outcome == PEOPLETOOL_REFUSED) return;
    result->outcome = PEOPLETOOL_CHANGED;
    if (fact->h.type == PEOPLE_ADDED && ev_get(fact, people_type(PEOPLE_ADDED), &added, sizeof added)) {
        result->added = added.person;
    }
}

peopletool_result_t peopletool_submit(const peopletool_call_t *call, const ev_t *command) {
    ev_t facts[PEOPLETOOL_FACTS_CAP];
    size_t n_facts = 0;
    size_t i;
    peopletool_result_t result = peopletool_unchanged();
    if (club_submit(call->env, command, facts, PEOPLETOOL_FACTS_CAP, &n_facts) != CLUB_SUBMIT_OK) {
        return peopletool_not_recorded();
    }
    for (i = 0; i < n_facts && i < PEOPLETOOL_FACTS_CAP; i++) read_fact(&facts[i], &result);
    return result;
}

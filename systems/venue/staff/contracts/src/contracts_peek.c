#include "systems/venue/staff/contracts/src/contracts_glue.h"

size_t contracts_peek(contracts_peek_run *run) {
    shifts_person_shift seen[CONTRACTS_PEEK];
    shifts_query query = {.person = run->pick->person, .from_utc = run->low, .to_utc = run->pick->to_utc};
    return contracts_peek_choose(run, seen, shifts_of_person(run->pick->world->reader, &query, seen, CONTRACTS_PEEK));
}

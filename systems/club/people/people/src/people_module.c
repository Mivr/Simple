#include "systems/club/people/people/people.h"

static const ev_type_t people_types[] = {
    {PEOPLE_ADD, PEOPLE_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(people_add_t), "people.add"},
    {PEOPLE_RENAME, PEOPLE_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(people_text_t), "people.rename"},
    {PEOPLE_SET_EMAIL, PEOPLE_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(people_text_t), "people.set_email"},
    {PEOPLE_REMOVE, PEOPLE_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(people_ref_t), "people.remove"},
    {PEOPLE_ADDED, PEOPLE_TYPE_VERSION, EV_DURABLE, 0, sizeof(people_text_t), "people.added"},
    {PEOPLE_NAMED, PEOPLE_TYPE_VERSION, EV_DURABLE, 0, sizeof(people_text_t), "people.named"},
    {PEOPLE_EMAIL_SET, PEOPLE_TYPE_VERSION, EV_DURABLE, 0, sizeof(people_text_t), "people.email_set"},
    {PEOPLE_REMOVED, PEOPLE_TYPE_VERSION, EV_DURABLE, 0, sizeof(people_ref_t), "people.removed"},
    {PEOPLE_REJECTED, PEOPLE_TYPE_VERSION, EV_DURABLE, 0, sizeof(people_rejected_t), "people.rejected"},
};

static const uint16_t people_commands[] = {PEOPLE_ADD, PEOPLE_RENAME, PEOPLE_SET_EMAIL, PEOPLE_REMOVE};

static const uint16_t people_facts[] = {PEOPLE_ADDED, PEOPLE_NAMED, PEOPLE_EMAIL_SET, PEOPLE_REMOVED, PEOPLE_REJECTED};

static const uint8_t people_reads[] = {CLUB_SLICE_PEOPLE};

static const club_fold_t people_folds[] = {
    {CLUB_SLICE_PEOPLE, sizeof(people_slice_t), people_fold, people_facts, 5, "people.fold"},
};

static const club_reactor_t people_reactors[] = {
    {people_react, people_commands, 4, people_reads, 1, people_facts, 5, PEOPLE_MAX_EMIT, CLUB_RANK_DOMAIN,
     "people.react"},
};

_Static_assert(sizeof(people_types) / sizeof(people_types[0]) == 9, "four commands and five facts");
_Static_assert(sizeof(people_commands) / sizeof(people_commands[0]) == 4, "the reactor takes the four commands");
_Static_assert(sizeof(people_facts) / sizeof(people_facts[0]) == 5, "the fold takes the five facts");

const club_module_t people_module = {
    "people", people_types, 9, people_folds, 1, people_reactors, 1,
};

const ev_type_t *people_type(uint16_t id) {
    size_t i;
    for (i = 0; i < sizeof people_types / sizeof people_types[0]; i++) {
        if (people_types[i].id == id) return &people_types[i];
    }
    return NULL;
}

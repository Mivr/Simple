#include "systems/venue/shared/venue_people/venue_people.h"
#include "tools/dump/new/dump_new.h"

static void print_person(dump_new_writer *writer, const venue_people_people *people, uint32_t person) {
    dump_new_begin(writer, "people.person");
    dump_new_unsigned(writer, "id", person);
    dump_new_unsigned(writer, "active", venue_people_active(people, person) ? 1u : 0u);
    dump_new_string(writer, "name", venue_people_name(people, person));
    dump_new_string(writer, "email", venue_people_email(people, person));
    dump_new_end(writer);
}

void dump_new_people(dump_new_writer *writer) {
    const venue_people_people *people = dump_new_state_of(writer, "venue.people", sizeof(venue_people_people));
    uint32_t person = 1;
    if (people == NULL) return;
    while (venue_people_exists(people, person) && dump_new_status(writer) == DUMP_NEW_OK) {
        print_person(writer, people, person);
        person++;
    }
    dump_new_begin(writer, "people.counts");
    dump_new_unsigned(writer, "people", venue_people_count(people));
    dump_new_unsigned(writer, "rejected", people->n_rejected);
    dump_new_end(writer);
}

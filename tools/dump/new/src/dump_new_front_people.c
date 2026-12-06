#include "systems/front/shared/front_people/front_people.h"
#include "tools/dump/new/dump_new.h"

static void print_person(dump_new_writer *writer, const front_people_people *people, uint32_t person) {
    dump_new_begin(writer, "front.person");
    dump_new_unsigned(writer, "id", person);
    dump_new_unsigned(writer, "active", front_people_active(people, person) ? 1u : 0u);
    dump_new_string(writer, "name", front_people_name(people, person));
    dump_new_string(writer, "email", front_people_email(people, person));
    dump_new_end(writer);
}

void dump_new_front_people(dump_new_writer *writer) {
    const front_people_people *people = dump_new_state_of(writer, "front.people", sizeof(front_people_people));
    uint32_t person = 1;
    if (people == NULL) return;
    while (front_people_exists(people, person) && dump_new_status(writer) == DUMP_NEW_OK) {
        print_person(writer, people, person);
        person++;
    }
    dump_new_begin(writer, "front.people_counts");
    dump_new_unsigned(writer, "people", front_people_count(people));
    dump_new_unsigned(writer, "rejected", people->n_rejected);
    dump_new_end(writer);
}

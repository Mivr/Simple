#include "systems/club/people/people/people.h"
#include "tools/dump/old/dump_old.h"

static void print_person(dump_old_writer *writer, const people_slice_t *slice, uint32_t person) {
    dump_old_begin(writer, "people.person");
    dump_old_unsigned(writer, "id", person);
    dump_old_unsigned(writer, "active", people_active(slice, person) ? 1u : 0u);
    dump_old_string(writer, "name", people_name(slice, person));
    dump_old_string(writer, "email", people_email(slice, person));
    dump_old_end(writer);
}

void dump_old_people(dump_old_writer *writer) {
    const people_slice_t *slice = dump_old_slice(writer, CLUB_SLICE_PEOPLE, sizeof(people_slice_t));
    uint32_t person = 1;
    if (slice == NULL) return;
    while (people_exists(slice, person) && dump_old_status(writer) == DUMP_OLD_OK) {
        print_person(writer, slice, person);
        person++;
    }
    dump_old_begin(writer, "people.counts");
    dump_old_unsigned(writer, "people", people_count(slice));
    dump_old_unsigned(writer, "rejected", slice->n_rejected);
    dump_old_end(writer);
}

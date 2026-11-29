#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/people/people/people.h"

typedef struct {
    uint16_t id;
    uint8_t cls;
    uint16_t payload;
    const char *name;
} row_t;

static const row_t k_rows[] = {
    {0x0200, EV_EPHEMERAL, 72, "people.add"},      {0x0201, EV_EPHEMERAL, 72, "people.rename"},
    {0x0202, EV_EPHEMERAL, 72, "people.set_email"}, {0x0203, EV_EPHEMERAL, 8, "people.remove"},
    {0x0240, EV_DURABLE, 72, "people.added"},      {0x0241, EV_DURABLE, 72, "people.named"},
    {0x0242, EV_DURABLE, 72, "people.email_set"},  {0x0243, EV_DURABLE, 8, "people.removed"},
    {0x0244, EV_DURABLE, 12, "people.rejected"},
};

static void t_payload_sizes_are_fixed(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(people_add_t), 72);
    CHECK_EQ_U64(t, sizeof(people_text_t), 72);
    CHECK_EQ_U64(t, sizeof(people_ref_t), 8);
    CHECK_EQ_U64(t, sizeof(people_rejected_t), 12);
}

static void t_add_and_text_offsets_are_fixed(ctest_t *t) {
    CHECK_EQ_U64(t, offsetof(people_add_t, name_len), 0);
    CHECK_EQ_U64(t, offsetof(people_add_t, email_len), 1);
    CHECK_EQ_U64(t, offsetof(people_add_t, reserved), 2);
    CHECK_EQ_U64(t, offsetof(people_add_t, text), 4);
    CHECK_EQ_U64(t, sizeof(((people_add_t *)0)->text), 68);
    CHECK_EQ_U64(t, offsetof(people_text_t, person), 0);
    CHECK_EQ_U64(t, offsetof(people_text_t, reserved), 4);
    CHECK_EQ_U64(t, offsetof(people_text_t, text), 8);
}

static void t_ref_and_rejected_offsets_are_fixed(ctest_t *t) {
    CHECK_EQ_U64(t, offsetof(people_ref_t, person), 0);
    CHECK_EQ_U64(t, offsetof(people_ref_t, reserved), 4);
    CHECK_EQ_U64(t, offsetof(people_rejected_t, person), 0);
    CHECK_EQ_U64(t, offsetof(people_rejected_t, holder), 4);
    CHECK_EQ_U64(t, offsetof(people_rejected_t, command), 8);
    CHECK_EQ_U64(t, offsetof(people_rejected_t, reason), 10);
    CHECK_EQ_U64(t, offsetof(people_rejected_t, reserved), 11);
}

static void t_person_and_slice_layout_is_fixed(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(people_person_t), 136);
    CHECK_EQ_U64(t, offsetof(people_person_t, id), 0);
    CHECK_EQ_U64(t, offsetof(people_person_t, active), 4);
    CHECK_EQ_U64(t, offsetof(people_person_t, reserved), 5);
    CHECK_EQ_U64(t, offsetof(people_person_t, name), 8);
    CHECK_EQ_U64(t, offsetof(people_person_t, email), 72);
    CHECK_EQ_U64(t, sizeof(people_slice_t), 17416);
    CHECK_EQ_U64(t, offsetof(people_slice_t, person), 0);
    CHECK_EQ_U64(t, offsetof(people_slice_t, n_people), 17408);
    CHECK_EQ_U64(t, offsetof(people_slice_t, n_rejected), 17412);
}

static void t_type_table_passes_ev_table_check(ctest_t *t) {
    CHECK_EQ_U64(t, people_module.n_types, 9);
    CHECK(t, ev_table_check(people_module.types, people_module.n_types));
}

static void t_rows_have_their_ids_classes_sizes_and_names(ctest_t *t) {
    size_t i;
    for (i = 0; i < sizeof k_rows / sizeof k_rows[0]; i++) {
        const ev_type_t *row = &people_module.types[i];
        CHECK_EQ_U64(t, row->id, k_rows[i].id);
        CHECK_EQ_U64(t, row->cls, k_rows[i].cls);
        CHECK_EQ_U64(t, row->payload, k_rows[i].payload);
        CHECK_EQ_U64(t, row->ver, PEOPLE_TYPE_VERSION);
        CHECK_EQ_U64(t, row->rank, 0);
        CHECK_EQ_STR(t, row->name, k_rows[i].name);
    }
}

static void t_people_type_finds_every_row_and_nothing_else(ctest_t *t) {
    size_t i;
    for (i = 0; i < sizeof k_rows / sizeof k_rows[0]; i++) {
        CHECK(t, people_type(k_rows[i].id) == &people_module.types[i]);
    }
    CHECK(t, people_type(0) == NULL);
    CHECK(t, people_type(0x0204) == NULL);
    CHECK(t, people_type(0x0245) == NULL);
    CHECK(t, people_type(0x0100) == NULL);
}

static void t_ids_sit_in_the_people_ranges(ctest_t *t) {
    CHECK_EQ_U64(t, PEOPLE_ADD, 0x0200);
    CHECK_EQ_U64(t, PEOPLE_REMOVE, 0x0203);
    CHECK_EQ_U64(t, PEOPLE_ADDED, 0x0240);
    CHECK_EQ_U64(t, PEOPLE_REJECTED, 0x0244);
    CHECK_EQ_U64(t, PEOPLE_REJECT_FULL, 1);
    CHECK_EQ_U64(t, PEOPLE_REJECT_REMOVED, 7);
}

static void t_module_names_its_fold(ctest_t *t) {
    const club_fold_t *f = &people_module.folds[0];
    size_t i;
    CHECK_EQ_STR(t, people_module.name, "people");
    CHECK_EQ_U64(t, people_module.n_folds, 1);
    CHECK_EQ_U64(t, f->slice, CLUB_SLICE_PEOPLE);
    CHECK_EQ_U64(t, f->bytes, sizeof(people_slice_t));
    CHECK(t, f->fn == people_fold);
    CHECK_EQ_U64(t, f->n_in, 5);
    for (i = 0; i < 5; i++) CHECK_EQ_U64(t, f->in[i], PEOPLE_ADDED + i);
}

static void t_module_names_its_reactor(ctest_t *t) {
    const club_reactor_t *r = &people_module.reactors[0];
    size_t i;
    CHECK_EQ_U64(t, people_module.n_reactors, 1);
    CHECK(t, r->fn == people_react);
    CHECK_EQ_U64(t, r->n_in, 4);
    for (i = 0; i < 4; i++) CHECK_EQ_U64(t, r->in[i], PEOPLE_ADD + i);
    CHECK_EQ_U64(t, r->n_reads, 1);
    CHECK_EQ_U64(t, r->reads[0], CLUB_SLICE_PEOPLE);
    CHECK_EQ_U64(t, r->n_emits, 5);
    for (i = 0; i < 5; i++) CHECK_EQ_U64(t, r->emits[i], PEOPLE_ADDED + i);
    CHECK_EQ_U64(t, r->max_emit, PEOPLE_MAX_EMIT);
    CHECK_EQ_U64(t, r->rank, CLUB_RANK_DOMAIN);
}

CTEST_SUITE("people_layout",
    {"payload_sizes_are_fixed", t_payload_sizes_are_fixed},
    {"add_and_text_offsets_are_fixed", t_add_and_text_offsets_are_fixed},
    {"ref_and_rejected_offsets_are_fixed", t_ref_and_rejected_offsets_are_fixed},
    {"person_and_slice_layout_is_fixed", t_person_and_slice_layout_is_fixed},
    {"type_table_passes_ev_table_check", t_type_table_passes_ev_table_check},
    {"rows_have_their_ids_classes_sizes_and_names", t_rows_have_their_ids_classes_sizes_and_names},
    {"people_type_finds_every_row_and_nothing_else", t_people_type_finds_every_row_and_nothing_else},
    {"ids_sit_in_the_people_ranges", t_ids_sit_in_the_people_ranges},
    {"module_names_its_fold", t_module_names_its_fold},
    {"module_names_its_reactor", t_module_names_its_reactor})

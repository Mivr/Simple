#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/venue/shared/venue_people/tests/venue_people_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 8, OP_MAX = 64, OPS = 6, TEXT_MAX = 72, PAYLOAD_CAP = 160, PRESET_CHOICES = 6 };

typedef struct model_person {
    uint32_t number;
    bool active;
    uint8_t name_len;
    uint8_t email_len;
    char name[PEOPLE_NAME_MAX];
    char email[PEOPLE_EMAIL_MAX];
} model_person;

typedef struct model {
    model_person person[PEOPLE_CAP];
    uint32_t n_people;
    uint32_t n_rejected;
} model;

typedef struct operation {
    uint32_t person;
    uint16_t name_bytes;
    uint16_t email_bytes;
    char name[TEXT_MAX];
    char email[TEXT_MAX];
} operation;

static model expected;

static void require(bool holds) {
    if (!holds) abort();
}

static char lower(char letter) {
    return letter >= 'A' && letter <= 'Z' ? (char)(letter + ('a' - 'A')) : letter;
}

static uint32_t read_u32(const uint8_t *bytes) {
    uint32_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

static uint32_t extreme_person(uint8_t selector, uint32_t raw) {
    static const uint32_t edges[] = {0, 1, 127, 128, 129, UINT32_MAX};
    if (selector % 4u == 0u) return raw % 6u;
    if (selector % 4u == 1u) return edges[raw % 6u];
    if (selector % 4u == 2u) return expected.n_people + raw % 3u;
    return raw;
}

static void fill_text(char *text, uint16_t length, uint8_t seed) {
    static const char alphabet[] = "aAbB@.";
    for (uint16_t index = 0; index < length; index++) text[index] = alphabet[(seed + index * (seed % 3u)) % 6u];
}

static operation operation_of(const uint8_t *record) {
    operation current = {.person = extreme_person(record[1], read_u32(record + 2))};
    current.name_bytes = (uint16_t)(record[6] % 4u == 0u ? record[6] % (TEXT_MAX + 1u) : record[6] % 6u);
    current.email_bytes = (uint16_t)(record[7] % 4u == 0u ? record[7] % (TEXT_MAX + 1u) : record[7] % 24u);
    fill_text(current.name, current.name_bytes, record[6]);
    fill_text(current.email, current.email_bytes, record[7]);
    return current;
}

static void count_unapplied(void) {
    if (expected.n_rejected < UINT32_MAX) expected.n_rejected++;
}

static model_person *model_known(uint32_t person) {
    if (person == 0 || person > expected.n_people || person > PEOPLE_CAP) return NULL;
    return &expected.person[person - 1u];
}

static void set_text(char *field, uint8_t *length, const char *text, uint16_t count) {
    memset(field, 0, PEOPLE_NAME_MAX);
    memcpy(field, text, count);
    *length = (uint8_t)count;
}

static void model_added(const operation *current) {
    model_person *target;
    bool fits = current->name_bytes <= PEOPLE_NAME_MAX && current->email_bytes <= PEOPLE_EMAIL_MAX;
    if (current->person == 0 || current->person > PEOPLE_CAP || current->person - 1u > expected.n_people || !fits) {
        count_unapplied();
        return;
    }
    target = &expected.person[current->person - 1u];
    target->number = current->person;
    target->active = true;
    set_text(target->name, &target->name_len, current->name, current->name_bytes);
    set_text(target->email, &target->email_len, current->email, current->email_bytes);
    if (current->person > expected.n_people) expected.n_people = current->person;
}

static void model_named(const operation *current) {
    model_person *target = model_known(current->person);
    if (target == NULL || current->name_bytes > PEOPLE_NAME_MAX) {
        count_unapplied();
        return;
    }
    set_text(target->name, &target->name_len, current->name, current->name_bytes);
}

static void model_email_set(const operation *current) {
    model_person *target = model_known(current->person);
    if (target == NULL || current->email_bytes > PEOPLE_EMAIL_MAX) {
        count_unapplied();
        return;
    }
    set_text(target->email, &target->email_len, current->email, current->email_bytes);
}

static void model_removed(const operation *current) {
    model_person *target = model_known(current->person);
    if (target == NULL) count_unapplied();
    else target->active = false;
}

static evtest_rc deliver_texts(uint16_t kind, const operation *current, uint32_t name_part, uint32_t email_part) {
    unsigned char payload[PAYLOAD_CAP] = {0};
    uint32_t fixed = kind == PEOPLE_ADDED ? sizeof(people_added) : sizeof(people_named);
    people_added added = {.person = current->person, .name_bytes = current->name_bytes, .email_bytes = current->email_bytes};
    people_named named = {.person = current->person, .name_bytes = current->name_bytes};
    people_email_set email = {.person = current->person, .email_bytes = current->email_bytes};
    memcpy(payload, kind == PEOPLE_ADDED ? (const void *)&added : kind == PEOPLE_NAMED ? (const void *)&named : (const void *)&email, fixed);
    memcpy(payload + fixed, current->name, name_part);
    memcpy(payload + fixed + name_part, current->email, email_part);
    return venue_people_bench_fold(kind, payload, fixed + name_part + email_part, true);
}

static evtest_rc deliver(uint8_t choice, const operation *current) {
    people_removed removed = {.person = current->person};
    people_rejected rejected = {.person = current->person, .holder = current->person, .request = 1, .reason = 1};
    if (choice == 0) return deliver_texts(PEOPLE_ADDED, current, current->name_bytes, current->email_bytes);
    if (choice == 1) return deliver_texts(PEOPLE_NAMED, current, current->name_bytes, 0);
    if (choice == 2) return deliver_texts(PEOPLE_EMAIL_SET, current, 0, current->email_bytes);
    if (choice == 3) return venue_people_bench_fold(PEOPLE_REMOVED, &removed, sizeof removed, true);
    return venue_people_bench_fold(PEOPLE_REJECTED, &rejected, sizeof rejected, true);
}

static void apply(uint8_t selector, const operation *current) {
    uint8_t choice = selector % OPS;
    evtest_rc result = deliver(choice, current);
    if (result == EVTEST_INVALID) return;
    require(result == EVTEST_OK);
    if (choice == 0) model_added(current);
    if (choice == 1) model_named(current);
    if (choice == 2) model_email_set(current);
    if (choice == 3) model_removed(current);
    if (choice >= 4) count_unapplied();
}

static bool equal_text(const char *field, const char *wanted, uint8_t length) {
    for (size_t index = 0; index < PEOPLE_NAME_MAX; index++) {
        char expected_byte = index < length ? wanted[index] : 0;
        if (field[index] != expected_byte) return false;
    }
    return true;
}

static uint32_t model_holder(const uint8_t *email, uint8_t length) {
    for (uint32_t person = 1; person <= PEOPLE_CAP && person <= expected.n_people; person++) {
        const model_person *candidate = &expected.person[person - 1u];
        bool same = candidate->email_len == length;
        for (uint8_t index = 0; same && index < length; index++) same = lower(candidate->email[index]) == lower((char)email[index]);
        if (candidate->active && same && length > 0) return person;
    }
    return 0;
}

static void check_person(const venue_people_people *state, uint32_t person) {
    const venue_people_person *actual = &state->person[person - 1u];
    const model_person *wanted = &expected.person[person - 1u];
    require(actual->number == wanted->number && actual->active == (wanted->active ? 1u : 0u));
    require(actual->reserved[0] == 0 && actual->reserved[1] == 0 && actual->reserved[2] == 0);
    require(equal_text(actual->name, wanted->name, wanted->name_len));
    require(equal_text(actual->email, wanted->email, wanted->email_len));
    require(venue_people_by_email(state, venue_people_email(state, person)) ==
            model_holder((const uint8_t *)wanted->email, wanted->email_len));
}

static void check_counts(void) {
    const venue_people_people *state = venue_people_bench_people();
    require(state != NULL);
    require(state->n_people == expected.n_people && state->n_rejected == expected.n_rejected);
}

static void check_state(void) {
    const venue_people_people *state = venue_people_bench_people();
    check_counts();
    for (uint32_t person = 1; person <= PEOPLE_CAP; person++) {
        require(venue_people_exists(state, person) == (person <= expected.n_people));
        check_person(state, person);
    }
}

static void check_touched(const operation *current) {
    check_counts();
    if (current->person >= 1u && current->person <= PEOPLE_CAP) check_person(venue_people_bench_people(), current->person);
}

static bool preset_counts(uint8_t selector, uint32_t raw) {
    static const uint32_t counts[] = {0, 127, 128, 129, UINT32_MAX};
    static venue_people_people preset;
    uint8_t choice = selector % PRESET_CHOICES;
    if (choice == 5) return false;
    memset(&preset, 0, sizeof preset);
    expected.n_people = counts[choice];
    expected.n_rejected = raw % 2u == 0u ? UINT32_MAX - raw % 3u : 0;
    preset.n_people = expected.n_people;
    preset.n_rejected = expected.n_rejected;
    require(evtest_kit_preset(venue_people_bench_kit(), "venue.people", &preset, sizeof preset) == EVTEST_OK);
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static venue_people_people before;
    bool preset;
    size_t count = size < OP_BYTES ? 0 : (size - OP_BYTES) / OP_BYTES;
    memset(&expected, 0, sizeof expected);
    require(venue_people_bench_open());
    preset = size >= OP_BYTES && preset_counts(data[0], read_u32(data + 2));
    if (count > OP_MAX) count = OP_MAX;
    for (size_t index = 0; index < count; index++) {
        const uint8_t *record = data + OP_BYTES + index * OP_BYTES;
        operation current = operation_of(record);
        apply(record[0], &current);
        check_touched(&current);
    }
    check_state();
    before = *venue_people_bench_people();
    require(preset || evtest_kit_refold(venue_people_bench_kit()) == EVTEST_OK);
    require(memcmp(&before, venue_people_bench_people(), sizeof before) == 0);
    return 0;
}

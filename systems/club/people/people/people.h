#ifndef PEOPLE_H
#define PEOPLE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"

enum {
    PEOPLE_CAP = 128,
    PEOPLE_NAME_BYTES = 64,
    PEOPLE_EMAIL_BYTES = 64,
    PEOPLE_ADD_TEXT_BYTES = 68,
    PEOPLE_MAX_EMIT = 2,
    PEOPLE_TYPE_VERSION = 1
};

enum {
    PEOPLE_ADD = CLUB_BASE_PEOPLE + CLUB_COMMANDS_AT,
    PEOPLE_RENAME,
    PEOPLE_SET_EMAIL,
    PEOPLE_REMOVE,
    PEOPLE_ADDED = CLUB_BASE_PEOPLE + CLUB_FACTS_AT,
    PEOPLE_NAMED,
    PEOPLE_EMAIL_SET,
    PEOPLE_REMOVED,
    PEOPLE_REJECTED
};

typedef enum {
    PEOPLE_REJECT_FULL = 1,
    PEOPLE_REJECT_BAD_COMMAND = 2,
    PEOPLE_REJECT_BAD_NAME = 3,
    PEOPLE_REJECT_BAD_EMAIL = 4,
    PEOPLE_REJECT_EMAIL_TAKEN = 5,
    PEOPLE_REJECT_NO_PERSON = 6,
    PEOPLE_REJECT_REMOVED = 7
} people_reject_t;

typedef struct {
    uint8_t name_len;
    uint8_t email_len;
    uint8_t reserved[2];
    char text[PEOPLE_ADD_TEXT_BYTES];
} people_add_t;

typedef struct {
    uint32_t person;
    uint8_t reserved[4];
    char text[PEOPLE_NAME_BYTES];
} people_text_t;

typedef struct {
    uint32_t person;
    uint32_t reserved;
} people_ref_t;

typedef struct {
    uint32_t person;
    uint32_t holder;
    uint16_t command;
    uint8_t reason;
    uint8_t reserved;
} people_rejected_t;

typedef struct {
    uint32_t id;
    uint8_t active;
    uint8_t reserved[3];
    char name[PEOPLE_NAME_BYTES];
    char email[PEOPLE_EMAIL_BYTES];
} people_person_t;

typedef struct {
    people_person_t person[PEOPLE_CAP];
    uint32_t n_people;
    uint32_t n_rejected;
} people_slice_t;

_Static_assert(sizeof(people_add_t) == EV_PAYLOAD_BYTES, "PEOPLE_ADD payload is 72 bytes");
_Static_assert(offsetof(people_add_t, text) == 4, "people_add_t has no implicit padding");
_Static_assert(sizeof(people_text_t) == EV_PAYLOAD_BYTES, "text payloads are 72 bytes");
_Static_assert(offsetof(people_text_t, text) == 8, "people_text_t has no implicit padding");
_Static_assert(PEOPLE_EMAIL_BYTES == PEOPLE_NAME_BYTES, "people_text_t carries a name or an email");
_Static_assert(sizeof(people_ref_t) == 8, "PEOPLE_REMOVE / PEOPLE_REMOVED payload is 8 bytes");
_Static_assert(sizeof(people_rejected_t) == 12, "PEOPLE_REJECTED payload is 12 bytes");
_Static_assert(offsetof(people_rejected_t, holder) == 4, "people_rejected_t has no implicit padding");
_Static_assert(offsetof(people_rejected_t, command) == 8, "people_rejected_t has no implicit padding");
_Static_assert(offsetof(people_rejected_t, reason) == 10, "people_rejected_t has no implicit padding");
_Static_assert(sizeof(people_person_t) == 136, "a person record is 136 bytes");
_Static_assert(offsetof(people_person_t, name) == 8, "people_person_t has no implicit padding");
_Static_assert(offsetof(people_person_t, email) == 72, "people_person_t has no implicit padding");
_Static_assert(sizeof(people_slice_t) == 17416, "the people slice is 17416 bytes");
_Static_assert(PEOPLE_MAX_EMIT <= RX_MAX_EMIT, "a command fits one emit buffer");

extern const club_module_t people_module;

const ev_type_t *people_type(uint16_t id);

void people_fold(void *slice, const ev_t *e);
void people_react(const void *const *slices, const ev_t *e, rx_emit_t *out);

uint32_t people_by_email(const people_slice_t *s, core_str_t email);
bool people_exists(const people_slice_t *s, uint32_t person);
bool people_active(const people_slice_t *s, uint32_t person);
core_str_t people_name(const people_slice_t *s, uint32_t person);
core_str_t people_email(const people_slice_t *s, uint32_t person);
uint32_t people_count(const people_slice_t *s);

bool people_name_ok(core_str_t name);
bool people_email_ok(core_str_t email);

bool people_make_add(ev_t *command, core_str_t email, core_str_t name);
bool people_make_rename(ev_t *command, uint32_t person, core_str_t name);
bool people_make_set_email(ev_t *command, uint32_t person, core_str_t email);
bool people_make_remove(ev_t *command, uint32_t person);
#endif

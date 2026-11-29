#include "systems/club/people/people/people.h"

uint32_t people_by_email(const people_slice_t *s, core_str_t email) {
    (void)s;
    (void)email;
    return 0;
}

bool people_exists(const people_slice_t *s, uint32_t person) {
    (void)s;
    (void)person;
    return false;
}

bool people_active(const people_slice_t *s, uint32_t person) {
    (void)s;
    (void)person;
    return false;
}

core_str_t people_name(const people_slice_t *s, uint32_t person) {
    (void)s;
    (void)person;
    return (core_str_t){NULL, 0};
}

core_str_t people_email(const people_slice_t *s, uint32_t person) {
    (void)s;
    (void)person;
    return (core_str_t){NULL, 0};
}

uint32_t people_count(const people_slice_t *s) {
    (void)s;
    return 0;
}

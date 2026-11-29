#include "systems/club/people/people/people.h"

bool people_name_ok(core_str_t name) {
    (void)name;
    return false;
}

bool people_email_ok(core_str_t email) {
    (void)email;
    return false;
}

bool people_make_add(ev_t *command, core_str_t email, core_str_t name) {
    (void)command;
    (void)email;
    (void)name;
    return false;
}

bool people_make_rename(ev_t *command, uint32_t person, core_str_t name) {
    (void)command;
    (void)person;
    (void)name;
    return false;
}

bool people_make_set_email(ev_t *command, uint32_t person, core_str_t email) {
    (void)command;
    (void)person;
    (void)email;
    return false;
}

bool people_make_remove(ev_t *command, uint32_t person) {
    (void)command;
    (void)person;
    return false;
}

#ifndef APPS_CLUB_APP_TESTS_CLUB_KIT_H
#define APPS_CLUB_APP_TESTS_CLUB_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/club_app.h"
#include "lib/mod/declare/declare.h"

typedef struct club_rows {
    uint16_t system;
    const declare_state *state;
} club_rows;

const ev_entry *club_entry_of(const ev_system *system, uint16_t kind);
bool club_outlet_of(const ev_system *system, uint16_t kind);
bool club_input_of(const ev_system *system, uint16_t kind);
bool club_binding_fits(const root_binding *binding);
bool club_bound(uint16_t system, uint16_t kind);
uint16_t club_rows_find(club_rows *found, uint16_t capacity);

#endif

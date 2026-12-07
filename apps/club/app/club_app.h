#ifndef APPS_CLUB_APP_CLUB_APP_H
#define APPS_CLUB_APP_CLUB_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/root/root.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/view/declare/declare.h"

enum { CLUB_VENUE = 0, CLUB_MONEY = 1, CLUB_OUTSIDE = 2, CLUB_FRONT = 3, CLUB_SYSTEMS = 4 };

enum { CLUB_PLAN_KINDS = 264, CLUB_PLAN_REFS = 266, CLUB_PLAN_INSTANCES = 50, CLUB_ROUTES = 25, CLUB_TABLES = 6, CLUB_BINDINGS = 12 };

typedef struct club_list {
    const declare_table *const *tables;
    uint16_t count;
    uint16_t reserved[3];
} club_list;

extern const ev_system club_money_placeholder;
extern const ev_system club_outside_placeholder;
extern const ev_application club_application;
extern const declare_table *const club_tables[CLUB_TABLES];
extern const root_binding club_bindings[CLUB_BINDINGS];
extern const evhost_config club_host;

bool club_check(void *context, char *problem, uint32_t capacity);

#endif

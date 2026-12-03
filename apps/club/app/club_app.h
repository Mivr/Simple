#ifndef APPS_CLUB_APP_CLUB_APP_H
#define APPS_CLUB_APP_CLUB_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/root/root.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/view/declare/declare.h"

enum { CLUB_VENUE = 0, CLUB_FRONT = 1 };

enum { CLUB_PLAN_KINDS = 119, CLUB_PLAN_REFS = 152, CLUB_PLAN_INSTANCES = 22, CLUB_ROUTES = 10, CLUB_TABLES = 3, CLUB_BINDINGS = 9 };

typedef struct {
    const declare_table *const *tables;
    uint16_t count;
    uint16_t reserved[3];
} club_list;

extern const ev_application club_application;
extern const declare_table *const club_tables[CLUB_TABLES];
extern const root_binding club_bindings[CLUB_BINDINGS];
extern const evhost_config club_host;

bool club_check(void *context, char *problem, uint32_t capacity);

#endif

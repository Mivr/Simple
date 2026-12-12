#ifndef APPS_DEMO_APP_DEMO_APP_H
#define APPS_DEMO_APP_DEMO_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/root/root.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/view/declare/declare.h"

enum { DEMO_KIOSK = 0, DEMO_TALLY = 1 };

enum { DEMO_PLAN_KINDS = 26, DEMO_PLAN_REFS = 19, DEMO_PLAN_INSTANCES = 4 };

enum { DEMO_SERVED_KIOSK = 0, DEMO_SERVED_TALLY = 1, DEMO_SERVED_FRONT = 2 };

enum {
    DEMO_SERVED_PLAN_KINDS = 77,
    DEMO_SERVED_PLAN_REFS = 127,
    DEMO_SERVED_PLAN_INSTANCES = 18,
    DEMO_SERVED_ROUTES = 11,
    DEMO_SERVED_TABLES = 2,
    DEMO_SERVED_BINDINGS = 13
};

typedef struct demo_served_list {
    const declare_table *const *tables;
    uint16_t count;
    uint16_t reserved[3];
} demo_served_list;

extern const ev_application demo_application;
extern const ev_application demo_served_application;

extern const declare_table *const demo_served_tables[DEMO_SERVED_TABLES];
extern const root_binding demo_served_bindings[DEMO_SERVED_BINDINGS];
extern const evhost_config demo_served_host;

bool demo_served_check(void *context, char *problem, uint32_t capacity);

#endif

#ifndef LIB_DRV_ROOT_TESTS_CLOCKBIND_H
#define LIB_DRV_ROOT_TESTS_CLOCKBIND_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/root/root.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct clockbind_gap {
    uint16_t system;
    uint16_t kind;
} clockbind_gap;

typedef struct clockbind_table {
    const ev_application *application;
    const root_binding *bindings;
    uint16_t count;
    uint16_t reserved[3];
} clockbind_table;

bool clockbind_wake_gap(const clockbind_table *table, clockbind_gap *gap);
bool clockbind_refusal_gap(const clockbind_table *table, clockbind_gap *gap);

#endif

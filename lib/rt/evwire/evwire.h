#ifndef LIB_RT_EVWIRE_EVWIRE_H
#define LIB_RT_EVWIRE_EVWIRE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evdecl/evdecl.h"

enum { EVWIRE_NONE = 0xFFFF };

typedef enum evwire_mode { EVWIRE_STRICT = 0, EVWIRE_BENCH } evwire_mode;

typedef enum evwire_finding {
    EVWIRE_OK = 0,
    EVWIRE_ARG,
    EVWIRE_TOO_MANY,
    EVWIRE_NAME,
    EVWIRE_NAME_TWICE,
    EVWIRE_CATALOG,
    EVWIRE_SCOPE,
    EVWIRE_ENTRY_CLASH,
    EVWIRE_FOREIGN,
    EVWIRE_INSTANCE,
    EVWIRE_SLOT,
    EVWIRE_UNKNOWN_KIND,
    EVWIRE_ENTRY_MISMATCH,
    EVWIRE_RUNTIME_KIND,
    EVWIRE_HANDLER_TWICE,
    EVWIRE_INTERNAL_CROSSES,
    EVWIRE_MODULE_CLASH,
    EVWIRE_UNKNOWN_SELECTOR,
    EVWIRE_READ_OUTSIDE,
    EVWIRE_READ_SIZE,
    EVWIRE_ROUTE,
    EVWIRE_CROSS_WITHOUT_LINK,
    EVWIRE_NO_SUBSCRIBER,
    EVWIRE_CYCLE,
    EVWIRE_STEP_BUDGET,
    EVWIRE_INBOX
} evwire_finding;

typedef struct evwire_report {
    evwire_finding finding;
    uint16_t system;
    uint16_t subsystem;
    uint16_t instance;
    uint16_t kind;
    uint16_t other;
    uint64_t bytes;
    uint64_t limit;
    evcat_report catalog;
} evwire_report;

typedef struct evwire_place {
    uint16_t system;
    uint16_t subsystem;
    uint16_t instance;
} evwire_place;

typedef struct evwire_args {
    const ev_application *application;
    evwire_mode mode;
} evwire_args;

evwire_finding evwire_check(const evwire_args *args, evwire_report *report);
const char *evwire_finding_name(evwire_finding finding);
const ev_instance *evwire_instance(const ev_application *application, const evwire_place *place);
const ev_entry *evwire_kind_entry(const ev_application *application, uint16_t system, uint16_t kind);
uint16_t evwire_slot_kind(const ev_application *application, const evwire_place *place, uint16_t slot);

#endif

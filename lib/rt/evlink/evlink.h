#ifndef LIB_RT_EVLINK_EVLINK_H
#define LIB_RT_EVLINK_EVLINK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/rawfile/rawfile.h"

typedef enum {
    EVLINK_OK = 0,
    EVLINK_END,
    EVLINK_ARG,
    EVLINK_IO,
    EVLINK_CORRUPT,
    EVLINK_CATALOG,
    EVLINK_SYSTEMS,
    EVLINK_ORDER,
    EVLINK_BACKFILL,
    EVLINK_SKIPPED,
    EVLINK_MISMATCH,
    EVLINK_IMPORT,
    EVLINK_DROPPED
} evlink_rc;

typedef struct evlink_route {
    uint16_t from;
    uint16_t from_kind;
    uint16_t into;
    uint16_t into_kind;
    uint64_t since;
    bool known;
} evlink_route;

typedef struct evlink_outlets {
    uint16_t count;
    uint16_t kinds[EV_MAX_OUTLETS];
} evlink_outlets;

typedef struct evlink_target {
    uint64_t next;
    rawfile_cursor cursor;
    rawfile_record record;
    uint16_t kind;
    bool ready;
    bool known;
} evlink_target;

typedef struct evlink_args {
    const evplan *plan;
    const rawfile *file;
    unsigned char *windows;
    uint32_t window_bytes;
    bool replay;
} evlink_args;

typedef struct evlink {
    evlink_args args;
    uint64_t starts;
    uint64_t import_end;
    uint64_t opened_at;
    uint64_t last_step_group;
    uint16_t route_count;
    uint8_t import_state;
    bool opened;
    bool stepped_since_open;
    evlink_route routes[EV_MAX_ROUTES];
    evlink_target targets[EV_MAX_SYSTEMS];
    evlink_outlets latest[EV_MAX_SYSTEMS];
    evlink_outlets prior[EV_MAX_SYSTEMS];
    uint64_t dropped_offset;
    uint16_t dropped_route;
    bool dropped;
    uint8_t dropped_reserved[5];
    const unsigned char *area;
    uint64_t area_base;
    uint32_t area_used;
} evlink;

typedef struct evlink_delivery {
    uint16_t target;
    uint16_t kind;
    rawfile_record record;
} evlink_delivery;

bool evlink_init(evlink *links, const evlink_args *args);
evlink_rc evlink_apply(evlink *links, const rawfile_record *record);
evlink_rc evlink_begin(evlink *links);
uint32_t evlink_body(const evlink *links, unsigned char *body, uint32_t cap);
evlink_rc evlink_peek(evlink *links, uint16_t target, evlink_delivery *delivery);
void evlink_take(evlink *links, uint16_t target);
void evlink_area(evlink *links, const unsigned char *area, uint64_t base, uint32_t used);
bool evlink_routed(const evlink *links, const rawfile_record *record, uint16_t target, uint16_t *kind);
uint64_t evlink_pending(evlink *links, uint16_t target);
uint64_t evlink_starts(const evlink *links);
uint64_t evlink_import_end(const evlink *links);
uint64_t evlink_last_step_group(const evlink *links);
bool evlink_prior_outlet(const evlink *links, uint16_t system, uint16_t kind);
bool evlink_dropped_at(const evlink *links, uint16_t *route, uint64_t *offset);

#endif

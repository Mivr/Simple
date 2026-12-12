#ifndef LIB_RT_EVREPLAY_EVREPLAY_H
#define LIB_RT_EVREPLAY_EVREPLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evstep/evstep.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/rawfile/rawfile.h"

typedef enum {
    EVREPLAY_SAME = 0,
    EVREPLAY_ARG,
    EVREPLAY_MEMORY,
    EVREPLAY_WIRING,
    EVREPLAY_MISSING,
    EVREPLAY_POISONED,
    EVREPLAY_IO,
    EVREPLAY_CORRUPT,
    EVREPLAY_CATALOG,
    EVREPLAY_SYSTEMS,
    EVREPLAY_SEQUENCE,
    EVREPLAY_ORPHAN,
    EVREPLAY_LINK,
    EVREPLAY_IMPORT,
    EVREPLAY_DIFFERENT
} evreplay_rc;

typedef struct evreplay_config {
    const ev_application *application;
    ports_kfs_t files;
    core_str_t file_name;
    rawfile_guard *guard;
    evplan_tables tables;
    unsigned char *memory;
    size_t memory_bytes;
    void *scratch;
    uint32_t scratch_bytes;
    uint32_t group_bytes;
    uint32_t window_bytes;
    evstep_blob_fn blobs;
    void *blob_context;
    uint64_t verify_from;
    uint64_t verify_to;
    bool fold_only;
} evreplay_config;

enum { EVREPLAY_PAGES = 256, EVREPLAY_PLANNED = 0x504C414E };

typedef struct evreplay_report {
    evreplay_rc result;
    evwire_report wiring;
    evlink_rc links;
    uint64_t steps;
    uint64_t imported;
    uint64_t unrouted;
    uint64_t records;
    uint64_t torn_bytes;
    uint64_t pending;
    uint16_t system;
    uint64_t step_seq;
    uint64_t offset;
    uint32_t byte;
} evreplay_report;

typedef struct evreplay {
    evreplay_config config;
    rawfile file;
    evlink links;
    uint64_t next_seq[EV_MAX_SYSTEMS];
    unsigned char *area;
    uint32_t area_cap;
    uint32_t compared;
    uint32_t produced;
    uint16_t step_system;
    bool in_step;
    bool refused;
    evreplay_report report;
    bool unrouted_step;
    uint8_t unrouted_reserved[7];
    evstep_page pages[EVREPLAY_PAGES];
    evplan plan;
    evwire_report planned_wiring;
    uint32_t planned;
} evreplay;

size_t evreplay_memory_bytes(const evreplay_config *config);
evreplay_rc evreplay_plan(evreplay *replay, const ev_application *application, evplan_tables tables,
                          evwire_report *wiring);
evreplay_rc evreplay_run(evreplay *replay, const evreplay_config *config, evreplay_report *report);
uint64_t evreplay_next_seq(const evreplay *replay, uint16_t system);
uint16_t evreplay_selector(const evreplay *replay, uint16_t system, const char *name);
const void *evreplay_state(const evreplay *replay, uint16_t system, uint16_t selector, uint32_t *bytes);

#endif

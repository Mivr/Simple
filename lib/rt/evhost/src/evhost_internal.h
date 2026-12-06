#ifndef LIB_RT_EVHOST_SRC_EVHOST_INTERNAL_H
#define LIB_RT_EVHOST_SRC_EVHOST_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evhost/evhost.h"
#include "lib/rt/evstep/evstep.h"

enum {
    EVHOST_ALIGN = 8,
    EVHOST_MIN_BLOCK = 512,
    EVHOST_MAX_BLOCK = 65536,
    EVHOST_SLACK_BLOCKS = 2,
    EVHOST_STARTED_BYTES = 8,
    EVHOST_FLUSH_GROUPS = 64
};

typedef struct evhost_group {
    evhost *host;
    evstep_area area;
    uint64_t base;
    uint32_t steps;
    uint32_t records;
    uint32_t refused;
    uint32_t outlets;
    uint32_t trail;
    uint16_t refused_system;
    bool full;
    bool late;
} evhost_group;

uint64_t evhost_round8(uint64_t value);
uint64_t evhost_add(uint64_t left, uint64_t right);
uint32_t evhost_largest_scratch(const ev_application *application);
void evhost_marks(evhost *host);
bool evhost_layout(evhost *host);
evhost_rc evhost_config_check(const evhost_config *config);

evhost_rc evhost_file_failure(rawfile_rc result);
evhost_rc evhost_link_failure(evlink_rc result);
evhost_rc evhost_recover(evhost *host, evhost_report *report);

evhost_rc evhost_open_space(evhost *host, evhost_report *report);
evhost_rc evhost_write_open_group(evhost *host, evhost_report *report);
evhost_rc evhost_redeliver(evhost *host, uint64_t *count);
evhost_rc evhost_start_group(evhost *host);

int64_t evhost_wall_stamp(const evhost *host);
void evhost_group_start(evhost_group *group, evhost *host);
bool evhost_group_fits(const evhost_group *group, uint16_t system, uint16_t kind, bool routed);
evhost_rc evhost_group_step(evhost_group *group, const evstep_input *input, evhost_rc failure);
bool evhost_trail(const unsigned char *bytes, uint32_t from, uint32_t upto, uint32_t *digest);
evhost_rc evhost_group_finish(evhost_group *group);

bool evhost_is_outlet(const evhost *host, const rawfile_record *record);
bool evhost_deliver_record(evhost *host, const rawfile_record *record, bool again);
evhost_rc evhost_refold(evhost *host, uint16_t system);

bool evhost_waits_listed(const evhost_config *config);
bool evhost_waits_hold(const evhost *host);
bool evhost_wait_holds(const evhost *host, const evhost_input *input);
void evhost_wait_hold(evhost *host, const evhost_input *input);
bool evhost_wait_ready(const evhost *host, uint16_t system, bool late);
bool evhost_waits_due(evhost *host);
bool evhost_inbox_left(const evhost *host);
void evhost_flush(evhost *host);

void evhost_shut(evhost *host);
evhost_rc evhost_fail(evhost *host, evhost_rc result);

#endif

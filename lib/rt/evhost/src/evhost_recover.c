#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evhost/src/evhost_internal.h"

typedef struct evhost_walk {
    evhost *host;
    evhost_report *report;
    evhost_rc result;
} evhost_walk;

static const evhost_rc FILE_RESULTS[] = {
    [RAWFILE_OK] = EVHOST_OK,          [RAWFILE_END] = EVHOST_IO,       [RAWFILE_ARG] = EVHOST_GROUP,
    [RAWFILE_MISSING] = EVHOST_IO,     [RAWFILE_IO] = EVHOST_IO,        [RAWFILE_NO_SPACE] = EVHOST_NO_SPACE,
    [RAWFILE_CORRUPT] = EVHOST_CORRUPT, [RAWFILE_REFUSED] = EVHOST_IO,  [RAWFILE_CLOSED] = EVHOST_IO,
    [RAWFILE_POISONED] = EVHOST_POISONED, [RAWFILE_DAMAGED] = EVHOST_DAMAGED, [RAWFILE_UNSAVED] = EVHOST_UNSAVED,
};

static const evhost_rc LINK_RESULTS[] = {
    [EVLINK_OK] = EVHOST_OK,           [EVLINK_END] = EVHOST_LINKS,     [EVLINK_ARG] = EVHOST_LINKS,
    [EVLINK_IO] = EVHOST_IO,           [EVLINK_CORRUPT] = EVHOST_CORRUPT, [EVLINK_CATALOG] = EVHOST_CATALOG,
    [EVLINK_SYSTEMS] = EVHOST_SYSTEMS, [EVLINK_ORDER] = EVHOST_LINKS,   [EVLINK_BACKFILL] = EVHOST_LINKS,
    [EVLINK_SKIPPED] = EVHOST_LINKS,   [EVLINK_MISMATCH] = EVHOST_LINKS, [EVLINK_IMPORT] = EVHOST_LINKS,
    [EVLINK_DROPPED] = EVHOST_LINKS,
};

evhost_rc evhost_file_failure(rawfile_rc result) {
    if ((uint32_t)result >= sizeof FILE_RESULTS / sizeof FILE_RESULTS[0]) return EVHOST_IO;
    return FILE_RESULTS[result];
}

evhost_rc evhost_link_failure(evlink_rc result) {
    if ((uint32_t)result >= sizeof LINK_RESULTS / sizeof LINK_RESULTS[0]) return EVHOST_LINKS;
    return LINK_RESULTS[result];
}

static evhost_rc apply_link(evhost_walk *walk, const rawfile_record *record) {
    evlink_rc result = evlink_apply(&walk->host->links, record);
    walk->report->links = result;
    return evhost_link_failure(result);
}

static evhost_rc check_event(const evhost *host, const rawfile_record *record) {
    uint16_t system = (uint16_t)(record->system - 1u);
    const evplan_kind *kind;
    if (record->system == 0 || system >= evplan_system_count(&host->plan)) return EVHOST_SYSTEMS;
    kind = evplan_kind_of(&host->plan, system, record->head.kind);
    if (kind == NULL || kind->entry == NULL) return EVHOST_SEQUENCE;
    if (evcat_layout(kind->entry, record->payload, record->head.len) != EVCAT_VALID) return EVHOST_SEQUENCE;
    return record->head.seq == host->next_seq[system] ? EVHOST_OK : EVHOST_SEQUENCE;
}

static evhost_rc recover_event(evhost_walk *walk, const rawfile_record *record) {
    evhost *host = walk->host;
    uint16_t system = (uint16_t)(record->system - 1u);
    ev_head head = record->head;
    evhost_rc result = check_event(host, record);
    if (result == EVHOST_OK) result = apply_link(walk, record);
    if (result != EVHOST_OK) return result;
    evstep_fold(&host->plan, system, &head, record->payload);
    host->next_seq[system] = record->head.seq + 1u;
    walk->report->records++;
    return EVHOST_OK;
}

static bool visit(void *context, const rawfile_record *record) {
    evhost_walk *walk = context;
    bool stepped = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
    evhost_rc result = stepped ? recover_event(walk, record) : apply_link(walk, record);
    if (result == EVHOST_OK) return true;
    walk->result = result;
    walk->report->system = record->system == 0 ? EVHOST_NONE : (uint16_t)(record->system - 1u);
    walk->report->seq = stepped ? record->head.seq : 0;
    walk->report->offset = record->offset;
    return false;
}

static rawfile_open_args open_args(evhost *host, evhost_walk *walk) {
    const evhost_config *config = &host->config;
    rawfile_open_args args;
    memset(&args, 0, sizeof args);
    args.files = config->files;
    args.random = config->random;
    args.name = config->file_name;
    args.guard = config->guard;
    args.group_max = config->group_bytes;
    args.buffer = host->area;
    args.buffer_bytes = host->area_cap;
    args.visit = visit;
    args.context = walk;
    return args;
}

evhost_rc evhost_recover(evhost *host, evhost_report *report) {
    evhost_walk walk = {.host = host, .report = report, .result = EVHOST_OK};
    rawfile_open_args args = open_args(host, &walk);
    rawfile_opened opened = {.records = 0, .groups = 0, .end = 0, .torn_bytes = 0, .created = false};
    rawfile_rc result = rawfile_open(&host->file, &args, &opened);
    report->file = result;
    report->torn_bytes = opened.torn_bytes;
    report->saved = opened.saved;
    report->saved_at = opened.saved_at;
    memset(host->area, 0, host->area_cap);
    if (result == RAWFILE_REFUSED) return walk.result;
    return evhost_file_failure(result);
}

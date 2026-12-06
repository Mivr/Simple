#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/rawfile/tests/walk_kit.h"

typedef struct kit_group {
    uint64_t start;
    uint64_t bytes;
    uint32_t first;
    uint32_t count;
    uint32_t steps;
    bool excluded;
    bool opening;
} kit_group;

static kit_group kit_groups[WALK_KIT_RECORDS];

void walk_kit_clear(walk_kit_file *file) {
    file->count = 0;
    file->overflow = false;
}

bool walk_kit_keep(void *context, const rawfile_record *record) {
    walk_kit_file *file = context;
    walk_kit_record *kept;
    uint32_t crc = 0;
    if (file->count >= WALK_KIT_RECORDS) {
        file->overflow = true;
        return false;
    }
    memcpy(&crc, record->bytes, sizeof crc);
    kept = &file->records[file->count];
    file->count++;
    *kept = (walk_kit_record){.offset = record->offset, .group = record->group, .cause = record->head.cause,
                              .origin_offset = record->origin.offset, .crc = crc, .size = record->size,
                              .system = record->system, .kind = record->head.kind, .type = record->type};
    return true;
}

static bool stepped(const walk_kit_record *record) {
    return record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
}

static bool set_aside(const walk_kit_rule *rule, uint16_t kind) {
    for (uint32_t index = 0; index < WALK_KIT_SET_ASIDE; index++) {
        if (rule->set_aside[index] == kind) return true;
    }
    return false;
}

static void count_record(kit_group *group, const walk_kit_record *record, const walk_kit_rule *rule) {
    group->count++;
    group->bytes += record->size;
    if (record->type == RAWFILE_OPEN) group->opening = true;
    if (!stepped(record)) return;
    if (record->cause == 0) group->steps++;
    if (set_aside(rule, record->kind)) group->excluded = true;
}

static uint32_t split_groups(const walk_kit_file *file, const walk_kit_rule *rule) {
    uint32_t groups = 0;
    for (uint32_t index = 0; index < file->count; index++) {
        const walk_kit_record *record = &file->records[index];
        if (index == 0 || record->group != file->records[index - 1u].group) {
            kit_groups[groups] = (kit_group){.start = record->group, .first = index};
            groups++;
        }
        count_record(&kit_groups[groups - 1u], record, rule);
    }
    return groups;
}

static bool takes_older(const walk_kit_file *file, const kit_group *next, uint64_t before) {
    for (uint32_t index = next->first; index < next->first + next->count; index++) {
        const walk_kit_record *record = &file->records[index];
        if (record->type == RAWFILE_RECEIVED && record->cause == 0 && record->origin_offset < before) return true;
    }
    return false;
}

static bool closed_short(const walk_kit_file *file, uint32_t index, const walk_kit_rule *rule) {
    const kit_group *group = &kit_groups[index];
    const kit_group *next = &kit_groups[index + 1u];
    if (group->excluded || group->opening || next->opening) return false;
    if (group->steps >= rule->bound || group->bytes > rule->room) return false;
    return takes_older(file, next, group->start);
}

void walk_kit_group_steps(const walk_kit_file *file, const walk_kit_rule *rule, walk_kit_groups *groups) {
    uint32_t count = split_groups(file, rule);
    memset(groups, 0, sizeof *groups);
    groups->groups = count;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t steps = kit_groups[index].steps;
        if (steps > groups->most_steps) groups->most_steps = steps;
        if (steps > rule->bound) groups->over_bound++;
        if (index + 1u < count && closed_short(file, index, rule)) groups->closed_short++;
    }
}

static bool same_record(const walk_kit_record *first, const walk_kit_record *second) {
    return first->offset == second->offset && first->crc == second->crc && first->size == second->size &&
           first->type == second->type;
}

bool walk_kit_prefix(const walk_kit_file *clean, const walk_kit_file *crashed) {
    uint32_t count = crashed->count;
    if (count > clean->count || clean->overflow || crashed->overflow) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (!same_record(&clean->records[index], &crashed->records[index])) return false;
    }
    if (count == 0 || count == clean->count) return true;
    return clean->records[count].group != clean->records[count - 1u].group;
}

uint32_t walk_kit_kinds(const walk_kit_file *file, uint16_t system, uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < file->count; index++) {
        const walk_kit_record *record = &file->records[index];
        if (stepped(record) && record->system == system && record->kind == kind) found++;
    }
    return found;
}

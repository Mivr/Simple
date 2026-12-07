#ifndef LIB_RT_RAWFILE_TESTS_WALK_KIT_H
#define LIB_RT_RAWFILE_TESTS_WALK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/rawfile/rawfile.h"

enum { WALK_KIT_RECORDS = 16384, WALK_KIT_SET_ASIDE = 2 };

typedef struct walk_kit_record {
    uint64_t offset;
    uint64_t group;
    uint64_t cause;
    uint64_t origin_offset;
    uint32_t crc;
    uint32_t size;
    uint16_t system;
    uint16_t kind;
    rawfile_type type;
} walk_kit_record;

typedef struct walk_kit_file {
    walk_kit_record records[WALK_KIT_RECORDS];
    uint32_t count;
    bool overflow;
} walk_kit_file;

typedef struct walk_kit_rule {
    uint32_t bound;
    uint64_t room;
    uint16_t set_aside[WALK_KIT_SET_ASIDE];
} walk_kit_rule;

typedef struct walk_kit_groups {
    uint32_t groups;
    uint32_t most_steps;
    uint32_t over_bound;
    uint32_t closed_short;
} walk_kit_groups;

void walk_kit_clear(walk_kit_file *file);
bool walk_kit_keep(void *context, const rawfile_record *record);
void walk_kit_group_steps(const walk_kit_file *file, const walk_kit_rule *rule, walk_kit_groups *groups);
bool walk_kit_prefix(const walk_kit_file *clean, const walk_kit_file *crashed);
uint32_t walk_kit_kinds(const walk_kit_file *file, uint16_t system, uint16_t kind);

#endif

#ifndef LIB_RT_EVCAT_TESTS_FIXTURES_FIXTURES_H
#define LIB_RT_EVCAT_TESTS_FIXTURES_FIXTURES_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

typedef struct counts_add {
    uint64_t ticket;
    uint32_t counter;
    int32_t amount;
    uint16_t label_bytes;
    uint8_t reserved[6];
} counts_add;

typedef struct counts_added {
    uint64_t ticket;
    int64_t total;
    uint32_t counter;
    uint32_t reserved;
} counts_added;

typedef struct counts_refused {
    uint64_t ticket;
    uint32_t counter;
    uint16_t reason;
    uint16_t reserved;
} counts_refused;

typedef struct roll_present {
    uint64_t starts;
    uint16_t system;
    uint16_t base;
    uint16_t label_bytes;
    uint16_t reserved;
} roll_present;

typedef struct desk_ask {
    uint32_t request;
    uint32_t counter;
    int32_t amount;
    uint16_t label_bytes;
    uint8_t reserved[2];
} desk_ask;

typedef struct desk_waiting {
    uint32_t request;
    uint32_t reserved;
} desk_waiting;

typedef struct desk_answer {
    int64_t total;
    uint32_t counter;
    uint32_t request;
    uint16_t outcome;
    uint8_t reserved[6];
} desk_answer;

typedef struct probe_nested {
    struct {
        uint32_t scope;
        uint16_t kind;
        uint16_t reserved;
    } call;
    char name[16];
    uint32_t count;
    uint32_t reserved;
} probe_nested;

typedef struct probe_record {
    int64_t value;
} probe_record;

_Static_assert(sizeof(counts_add) == 24, "counts.add has a 24-byte fixed part");
_Static_assert(offsetof(counts_add, reserved) == 18, "counts_add has no implicit padding");
_Static_assert(sizeof(counts_added) == 24, "counts.added is 24 bytes");
_Static_assert(sizeof(counts_refused) == 16, "counts.refused is 16 bytes");
_Static_assert(sizeof(roll_present) == 16, "roll.present is 16 bytes");
_Static_assert(sizeof(desk_ask) == 16, "desk.ask is 16 bytes");
_Static_assert(sizeof(desk_waiting) == 8, "desk.waiting is 8 bytes");
_Static_assert(sizeof(desk_answer) == 24, "desk.answer is 24 bytes");
_Static_assert(sizeof(probe_nested) == 32, "probe.nested is 32 bytes");

extern const ev_entry evcat_counts_add_entry;
extern const ev_entry evcat_counts_added_entry;
extern const ev_entry evcat_counts_refused_entry;
extern const ev_entry evcat_roll_present_entry;
extern const ev_entry evcat_desk_ask_entry;
extern const ev_entry evcat_desk_waiting_entry;
extern const ev_entry evcat_desk_answer_entry;
extern const ev_entry probe_nested_entry;

extern const ev_catalog evcat_counts_catalog;
extern const ev_catalog evcat_roll_library;
extern const ev_catalog evcat_desk_catalog;
extern const ev_catalog evcat_kiosk_foreign_catalog;

#endif

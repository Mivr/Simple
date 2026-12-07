#ifndef LIB_RT_EVREPLAY_TESTS_REPLAY_APP_H
#define LIB_RT_EVREPLAY_TESTS_REPLAY_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    APP_OWN = EV_SCOPE_KINDS,
    APP_FOREIGN = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS,
    FRONT = 0,
    TALLY = 1,
    DESK_ASK = APP_OWN + 0,
    DESK_REPLY = APP_OWN + 1,
    FRONT_MARK = APP_OWN + 2,
    FRONT_ADD = APP_FOREIGN + 0,
    FRONT_ADDED = APP_FOREIGN + 1,
    COUNT_ADD = APP_OWN + 0,
    COUNT_ADDED = APP_OWN + 1,
    TALLY_MARK = APP_OWN + 2,
    NOTE_MAX = 32,
    NOTE_KEY = 1000,
    SUM_SLOTS = 8,
    APP_STEP_BYTES = 2048
};

typedef enum { ASK_FORWARD = 0, ASK_REFUSE = 1, ASK_BLOB = 2, ASK_REFUSE_THERE = 3 } ask_mode;

typedef struct desk_ask {
    uint64_t key;
    int32_t amount;
    uint16_t mode;
    uint16_t note_bytes;
} desk_ask;

typedef struct desk_reply {
    uint64_t key;
    int64_t total;
} desk_reply;

typedef struct count_add {
    uint64_t key;
    int32_t amount;
    uint16_t mode;
    uint16_t serial;
} count_add;

typedef struct count_added {
    uint64_t key;
    int64_t total;
} count_added;

typedef struct mark_note {
    uint64_t starts;
    uint16_t system;
    uint16_t reserved;
    uint32_t spare;
} mark_note;

typedef struct desk_book {
    uint64_t asks;
    int64_t amount;
    uint64_t replies;
    int64_t totals;
    uint64_t added;
    uint64_t marks;
    uint64_t starts;
    uint64_t refused;
} desk_book;

typedef struct count_totals {
    int64_t sums[SUM_SLOTS];
    uint64_t added;
    uint64_t marks;
    uint64_t refused;
    uint64_t starts;
} count_totals;

extern const ev_entry evreplay_desk_ask_entry;
extern const ev_entry evreplay_desk_reply_entry;
extern const ev_entry count_add_entry;
extern const ev_entry count_added_entry;
extern const ev_entry mark_note_entry;

extern const ev_application replay_app;
extern const ev_application replay_app_unmarked;
extern const ev_application replay_app_skewed;
extern const ev_application replay_app_broken;

desk_book *app_book(void);
count_totals *app_totals(void);
int64_t app_blob_total(const unsigned char *blob, uint32_t bytes);

#endif

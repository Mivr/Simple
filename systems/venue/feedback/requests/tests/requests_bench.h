#ifndef SYSTEMS_VENUE_FEEDBACK_REQUESTS_TESTS_REQUESTS_BENCH_H
#define SYSTEMS_VENUE_FEEDBACK_REQUESTS_TESTS_REQUESTS_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/venue/feedback/requests/requests.h"

enum {
    BENCH_NOW = 1795600000,
    BENCH_SYSTEM = 1,
    BENCH_SLOT = 5,
    BENCH_NO_KIND = 0xFFFF,
    BENCH_MIRA = 3,
    BENCH_TEO = 5,
    BENCH_SENT_BYTES = 4352
};

typedef struct bench_span {
    const void *bytes;
    uint32_t count;
} bench_span;

typedef struct bench_message {
    uint16_t kind;
    const void *fixed;
    uint32_t fixed_bytes;
    bench_span first;
    bench_span second;
} bench_message;

typedef struct bench_edit {
    uint32_t person;
    uint32_t request;
    uint8_t edits;
    const char *title;
    const char *body;
} bench_edit;

typedef struct bench_status {
    uint32_t person;
    uint32_t request;
    uint32_t duplicate_of;
    uint8_t status;
    const char *note;
} bench_status;

typedef struct bench_refusal {
    uint8_t command;
    uint8_t reason;
    uint8_t field;
    uint32_t subject;
    uint16_t tool;
} bench_refusal;

bool requests_bench_open(void);
evtest_kit *requests_bench_kit(void);
const requests_book *requests_bench_book(void);
requests_book *bench_image(void);
bool bench_preset_image(void);
void bench_set_time(int64_t time_us);
int64_t bench_step_time(void);
int64_t bench_seconds(int64_t seconds);

call_request requests_bench_call(uint32_t person, uint16_t tool);
evtest_rc requests_bench_step(const bench_message *message);
evtest_rc requests_bench_deliver(const bench_message *message);
bool requests_bench_fold_stored(const bench_message *message);

evtest_rc bench_open_request(uint32_t person, uint8_t kind, const char *title, const char *body);
evtest_rc bench_edit_request(const bench_edit *change);
evtest_rc bench_status_request(const bench_status *change);
evtest_rc bench_comment_request(uint32_t person, uint32_t request, const char *text);

uint32_t bench_seed_request(uint32_t author, uint8_t kind, const char *title, const char *body);
uint32_t bench_seed_comment(uint32_t request, uint32_t author, const char *text);
bool bench_seed_status(const bench_status *change);
bool bench_seed_edit(const bench_edit *change);

uint32_t requests_bench_outputs(void);
uint16_t requests_bench_kind(uint32_t index);
int64_t requests_bench_time(uint32_t index);
const unsigned char *bench_payload(uint32_t index);
uint32_t bench_length(uint32_t index);
bool bench_only_kind(uint16_t kind);
bool bench_refused_as(const bench_refusal *refusal);
bool bench_changed_as(uint16_t tool, uint32_t request);
bool bench_answered_as(uint32_t index, uint16_t tool, uint8_t outcome, uint32_t request);
bool requests_bench_text_is(core_str_t text, const char *expected);

#endif

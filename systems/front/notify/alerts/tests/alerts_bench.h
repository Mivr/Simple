#ifndef SYSTEMS_FRONT_NOTIFY_ALERTS_TESTS_ALERTS_BENCH_H
#define SYSTEMS_FRONT_NOTIFY_ALERTS_TESTS_ALERTS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/front/notify/alerts/alerts.h"

enum {
    BENCH_SYSTEM = 4,
    BENCH_SLOT = 4,
    BENCH_TEXT_MAX = 400,
    BENCH_NOW_S = 1796000000,
    BENCH_NIGHT = 20787,
    BENCH_PERSON = 7,
    BENCH_AMOUNT = 41280,
    BENCH_NO_REASON = 0
};

typedef struct bench_raise {
    uint16_t kind;
    uint32_t number;
    int32_t night;
    int64_t amount;
    const char *title;
} bench_raise;

typedef struct bench_mark {
    uint32_t notification;
    uint32_t person;
    const char *note;
} bench_mark;

typedef struct bench_answer {
    uint32_t notification;
    uint32_t person;
    uint8_t outcome;
    uint8_t reason;
    uint8_t note_given;
} bench_answer;

void alerts_bench_subject(uint8_t subject[NOTIFY_SUBJECT_BYTES], uint32_t number);
bench_raise alerts_bench_spec(uint16_t kind, uint32_t number);
int64_t alerts_bench_now_us(void);
int64_t alerts_bench_later_us(void);
bool alerts_bench_open(void);
evtest_kit *alerts_bench_kit(void);
const alerts_list *alerts_bench_list(void);
void alerts_bench_refusing(bool refusing);
void alerts_bench_preset_used(uint32_t used);

evtest_rc alerts_bench_fold_opened(const bench_raise *spec, int64_t time_us);
evtest_rc alerts_bench_fold_done(const bench_mark *mark, int64_t time_us);
evtest_rc alerts_bench_fold_rejected(uint16_t kind, uint32_t number, uint8_t reason);
evtest_rc alerts_bench_fold_refused(uint32_t notification, uint8_t request, uint8_t reason);
uint32_t alerts_bench_record(uint16_t kind, uint32_t number);
bool alerts_bench_fill(uint32_t count);

evtest_rc alerts_bench_raise(const bench_raise *spec, bool step);
evtest_rc alerts_bench_mark(const bench_mark *mark, bool step);
evtest_rc alerts_bench_deliver(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail);
evtest_rc alerts_bench_fold(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail);
call_request alerts_bench_call(uint32_t person);

uint16_t alerts_bench_kind(uint32_t index);
uint32_t alerts_bench_count(void);
bool alerts_bench_opened(uint32_t index, const bench_raise *spec);
bool alerts_bench_rejected(uint32_t index, const bench_raise *spec, uint8_t reason);
bool alerts_bench_refused(uint32_t index, uint32_t notification, uint8_t reason);
bool alerts_bench_done(uint32_t index, const bench_mark *mark);
bool alerts_bench_answered(uint32_t index, const bench_answer *answer);
bench_answer alerts_bench_answer(uint32_t notification, uint8_t outcome, uint8_t reason);

#endif

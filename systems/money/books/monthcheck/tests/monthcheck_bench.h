#ifndef SYSTEMS_MONEY_BOOKS_MONTHCHECK_TESTS_MONTHCHECK_BENCH_H
#define SYSTEMS_MONEY_BOOKS_MONTHCHECK_TESTS_MONTHCHECK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/books/monthcheck/src/monthcheck_glue.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"
#include "systems/money/foreign/money_foreign.h"

enum { BENCH_SYSTEM = 2, BENCH_OTHER_SYSTEM = 5, BENCH_NEVER_SEQ = 999999 };

bool monthcheck_bench_open(void);
evtest_kit *monthcheck_bench_kit(void);
void monthcheck_bench_refusing(bool value);
const bankbook_book *monthcheck_bench_bank(void);
const monthend_months *monthcheck_bench_months(void);
const monthcheck_raises *monthcheck_bench_raises(void);
evtest_rc bench_preset_world(void);
evtest_rc monthcheck_bench_preset(const char *selector, const void *bytes, uint32_t length);

int64_t monthcheck_bench_at(const char *day);
evtest_rc monthcheck_bench_tick(int64_t now_s);
evtest_rc monthcheck_bench_step(const evtest_event *event);
evtest_rc monthcheck_bench_start(int64_t time_us);
monthcheck_world monthcheck_bench_world(void);
clockwake_need monthcheck_bench_need(int64_t time_us);
uint16_t monthcheck_bench_bound_kind(uint16_t bind);
evtest_rc monthcheck_bench_fold(uint16_t kind, const void *payload, uint32_t length);
evtest_rc monthcheck_bench_refusal(uint64_t origin_seq, uint16_t origin_system);
evtest_rc monthcheck_bench_opened(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
evtest_rc monthcheck_bench_rejected(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
evtest_rc monthcheck_bench_fold_raise(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);

uint32_t monthcheck_bench_outputs(void);
uint32_t monthcheck_bench_count(uint16_t kind);
bool monthcheck_bench_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload);
uint64_t monthcheck_bench_seq_of(uint16_t kind);
bool monthcheck_bench_raised(notify_raise *raise);
bool monthcheck_bench_raised_about(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
void bench_month_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], const char *month, uint8_t closes);
void bench_numbered_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], uint8_t number, const char *month);

#endif

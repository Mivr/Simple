#ifndef SYSTEMS_MONEY_BOOKS_MONTHCHECK_TESTS_MONTHCHECK_BENCH_H
#define SYSTEMS_MONEY_BOOKS_MONTHCHECK_TESTS_MONTHCHECK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/books/monthcheck/src/monthcheck_glue.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"
#include "systems/money/foreign/money_foreign.h"

enum { BENCH_SYSTEM = 2, BENCH_OTHER_SYSTEM = 5, BENCH_NEVER_SEQ = 999999 };

bool bench_open(void);
evtest_kit *bench_kit(void);
void bench_refusing(bool value);
const monthcheck_bank *bench_bank(void);
const monthcheck_months *bench_months(void);
const monthcheck_raises *bench_raises(void);
evtest_rc bench_preset_world(void);
evtest_rc bench_preset(const char *selector, const void *bytes, uint32_t length);

int64_t bench_at(const char *day);
evtest_rc bench_tick(int64_t now_s);
evtest_rc bench_fold(uint16_t kind, const void *payload, uint32_t length);
evtest_rc bench_refusal(uint64_t origin_seq, uint16_t origin_system);
evtest_rc bench_opened(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
evtest_rc bench_rejected(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
evtest_rc bench_fold_raise(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);

uint32_t bench_outputs(void);
uint32_t bench_count(uint16_t kind);
bool bench_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload);
uint64_t bench_seq_of(uint16_t kind);
bool bench_raised(notify_raise *raise);
bool bench_raised_about(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
void bench_month_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], const char *month, uint8_t closes);
void bench_numbered_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], uint8_t number, const char *month);

#endif

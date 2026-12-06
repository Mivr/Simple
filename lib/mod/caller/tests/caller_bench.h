#ifndef LIB_MOD_CALLER_TESTS_CALLER_BENCH_H
#define LIB_MOD_CALLER_TESTS_CALLER_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/caller/caller.h"
#include "lib/rt/evtest/evtest.h"

enum {
    CALLER_BENCH_SCOPE = 1,
    CALLER_BENCH_KNOWN = CALLER_BENCH_SCOPE * EV_SCOPE_KINDS + 1,
    CALLER_BENCH_GONE = CALLER_BENCH_SCOPE * EV_SCOPE_KINDS + 2,
    CALLER_BENCH_AREA_BYTES = 65536,
    CALLER_BENCH_JOURNAL_BYTES = 1048576,
    CALLER_BENCH_TIME = 777,
    CALLER_BENCH_GUARD_BYTES = 64,
    CALLER_BENCH_GUARD_FILL = 0xA5,
    CALLER_BENCH_NOBODY = 0
};

typedef struct caller_bench_record {
    unsigned char bytes[CALLER_KNOWN_BYTES + CALLER_EMAIL_MAX + 8];
    uint32_t length;
} caller_bench_record;

bool caller_bench_open(void);
evtest_kit *caller_bench_kit(void);
const caller_emails *caller_bench_emails(void);
bool caller_bench_guards_hold(void);
void caller_bench_known_record(caller_bench_record *record, uint32_t person, const void *email, uint32_t email_bytes);
void caller_bench_gone_record(caller_bench_record *record, uint32_t person);
evtest_rc caller_bench_fold(uint16_t kind, const caller_bench_record *record, bool stored);
evtest_rc caller_bench_known(uint32_t person, const char *email);
evtest_rc caller_bench_known_bytes(uint32_t person, const void *email, uint32_t email_bytes);
evtest_rc caller_bench_gone(uint32_t person);
evtest_rc caller_bench_start(uint64_t starts);
evtest_rc caller_bench_fold_started(uint64_t starts);
void caller_bench_fold_directly(uint16_t row, const caller_bench_record *record, uint32_t head_bytes);
uint32_t caller_bench_find(core_str_t email);
uint32_t caller_bench_find_text(const char *email);
uint32_t caller_bench_find_bytes(const void *email, uint32_t email_bytes);
bool caller_bench_holds(uint32_t person, const char *email);
core_str_t caller_bench_email_of(uint32_t index);

#endif

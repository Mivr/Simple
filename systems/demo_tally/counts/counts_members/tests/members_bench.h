#ifndef SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_MEMBERS_TESTS_MEMBERS_BENCH_H
#define SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_MEMBERS_TESTS_MEMBERS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counts_members/counts_members.h"

enum { MEMBERS_BENCH_EMAIL_TEXT = 320 };

typedef struct members_bench_book {
    unsigned char bytes[512];
    uint32_t reserves;
    uint32_t commits;
} members_bench_book;

uint64_t members_bench_conn(void);
bool members_bench_open(void);
evtest_kit *members_bench_kit(void);
const counts_members_book *members_bench_book_state(void);
evtest_rc members_bench_ask(const char *email);
evtest_rc members_bench_ask_bytes(const void *email, uint32_t email_bytes, const char *name);
evtest_rc members_bench_fold_known(uint32_t person, const void *email, uint32_t email_bytes, bool stored);
bool members_bench_admit(const char *email);
bool members_bench_only_known(uint32_t person, const char *email);
bool members_bench_only_refused(const void *email, uint32_t email_bytes, uint8_t reason);
bool members_bench_is_known(uint32_t index, uint64_t conn, uint32_t person, const char *email);
void members_bench_direct(const counts_members_book *book, const void *tail, uint32_t tail_bytes, members_bench_book *out);

#endif

#ifndef SYSTEMS_VENUE_PEOPLE_PEOPLE_ASK_TESTS_PEOPLE_ASK_BENCH_H
#define SYSTEMS_VENUE_PEOPLE_PEOPLE_ASK_TESTS_PEOPLE_ASK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/people/people_ask/people_ask.h"

enum { ASK_BENCH_TAIL_MAX = 65472, ASK_BENCH_BOOK_BYTES = 65536 };

typedef struct ask_bench_book {
    unsigned char bytes[ASK_BENCH_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    uint32_t scratch_bytes;
} ask_bench_book;

typedef struct ask_bench_scene {
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t scratch_bytes;
} ask_bench_scene;

bool people_ask_bench_open(void);
evtest *people_ask_bench_get(void);
call_request people_ask_bench_call(uint16_t tool, uint32_t args_bytes);
evtest_rc people_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored);
evtest_rc people_ask_bench_ask(uint16_t tool, const char *arguments);
bool people_ask_bench_only_answered(const call_request *call, const people_answered *answered, const char *text);
bool ask_bench_only_request(uint16_t kind, const void *request, uint32_t bytes);
bool people_ask_bench_refused(uint16_t tool, const char *arguments, const char *text);
bool people_ask_bench_broken(uint16_t tool, const char *arguments);
bool ask_bench_read(const char *arguments, uint8_t include_removed);
bool ask_bench_added(const char *arguments, const char *name, const char *email);
bool ask_bench_updated(const char *arguments, const people_update *fields, const char *name, const char *email);
bool ask_bench_removed(const char *arguments, uint32_t person);
void people_ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book);

#endif

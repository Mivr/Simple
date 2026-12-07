#ifndef LIB_MOD_CALL_TESTS_CALL_BENCH_H
#define LIB_MOD_CALL_TESTS_CALL_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/call.h"
#include "lib/rt/evtest/evtest.h"

enum {
    CALL_BENCH_AREA_BYTES = 262144,
    CALL_BENCH_JOURNAL_BYTES = 1048576,
    CALL_BENCH_TIME = 4242,
    CALL_BENCH_REPLY_INDEX = 1
};

typedef struct call_bench_book {
    unsigned char bytes[CALL_REQUEST_BYTES + CALL_ARGS_MAX + 16];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    bool refuse;
} call_bench_book;

typedef struct call_bench_scene {
    uint16_t system;
    uint16_t scope;
    uint64_t own_starts;
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint16_t base_shift;
    bool starts_part;
} call_bench_scene;

extern const ev_catalog call_bench_foreign;

const ev_module *call_bench_module(uint16_t number);
bool call_bench_open(uint16_t number, uint16_t system, uint16_t scope);
bool call_bench_open_stepping(uint16_t number, uint16_t system, uint16_t scope);
evtest_kit *call_bench_kit(void);
uint16_t call_bench_request_kind(uint16_t number);
uint16_t call_bench_asked_kind(uint16_t scope);
uint16_t call_bench_reply_kind(uint16_t scope);
call_request call_bench_envelope(uint16_t system, uint16_t slot, uint64_t starts);
evtest_event call_bench_event(const call_request *request, const void *tail, uint32_t tail_bytes);
evtest_rc call_bench_send(const call_request *request, const void *tail, uint32_t tail_bytes);
evtest_rc call_bench_send_stored(const call_request *request, const void *tail, uint32_t tail_bytes);
bool call_bench_is_asked(const call_request *request, const void *tail, uint32_t tail_bytes);
bool call_bench_silent(void);
evtest_rc call_bench_fold_started(uint64_t starts);
uint64_t call_bench_starts(void);
void call_bench_run_direct(const call_bench_scene *scene, uint16_t number, const call_request *request,
                           call_bench_book *book);
void call_bench_fill(unsigned char *bytes, uint32_t length, unsigned char seed);

#endif

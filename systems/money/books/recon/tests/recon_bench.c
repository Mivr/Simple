#include <string.h>

#include "systems/money/books/recon/tests/recon_bench.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 1048576, STEP_BYTES = 16384, BENCH_SYSTEM = 2 };

static const int64_t BENCH_TIME_US = 1793966400000000;

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static recon_state instance_state;
static recon_matches before;
static evtest_kit kit;

static const ev_instance instances[] = {
    {.module = &recon_module, .state = &instance_state, .state_bytes = sizeof instance_state},
};

static const ev_subsystem subsystem = {.name = "books", .catalog = &books_catalog, .instances = instances,
                                       .instance_count = 1};

evtest_rc recon_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .module = "books.recon", .area = area,
                            .area_bytes = sizeof area, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES};
    return evtest_kit_open(&kit, &config, &extra, NULL);
}

evtest_kit *recon_bench_kit(void) {
    return &kit;
}

const recon_matches *recon_bench_book(void) {
    return evtest_state(&kit.bench, "books.matches", NULL);
}

evtest_rc recon_bench_fold(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = BENCH_TIME_US, .stored = true};
    return evtest_kit_fold(&kit, &event);
}

bool bench_fold_log(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; world_log_entry(index, &head, &payload); index++) {
        if (recon_bench_fold(head.kind, payload, head.len) != EVTEST_OK) return false;
    }
    return true;
}

bool recon_bench_refold_same(void) {
    const recon_matches *book = recon_bench_book();
    if (book == NULL) return false;
    memcpy(&before, book, sizeof before);
    if (evtest_kit_refold(&kit) != EVTEST_OK) return false;
    return memcmp(&before, recon_bench_book(), sizeof before) == 0;
}

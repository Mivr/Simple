#include <stdio.h>
#include <string.h>
#include <time.h>

#include "ctest/ctest.h"
#include "apps/demo/root/tests/kit.h"

static bool count(void *context, const kit_record *record) { (void)record; (*(uint64_t *)context)++; return true; }

static void t_smoke(ctest_t *test) {
    uint64_t records = 0;
    CHECK(test, kit_serving(&demo_root_config));
    clock_t began = clock();
    CHECK_EQ_I64(test, hostsim_run_for(&kit_sim, 3700000), HOSTSIM_RUNNING);
    fprintf(stderr, "idle: %f cpu s, turns %u\n", (double)(clock() - began) / CLOCKS_PER_SEC, kit_sim.turns);
    began = clock();
    CHECK(test, kit_stopped());
    fprintf(stderr, "stop: %f\n", (double)(clock() - began) / CLOCKS_PER_SEC);
    began = clock();
    CHECK(test, kit_records(count, &records));
    fprintf(stderr, "records %llu: %f bytes %llu\n", (unsigned long long)records, (double)(clock() - began) / CLOCKS_PER_SEC, (unsigned long long)kit_file_bytes());
    began = clock();
    CHECK(test, kit_replays_same());
    fprintf(stderr, "replay: %f\n", (double)(clock() - began) / CLOCKS_PER_SEC);
}

CTEST_SUITE("smoke", {"smoke", t_smoke})

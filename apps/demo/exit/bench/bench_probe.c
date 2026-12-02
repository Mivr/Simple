#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/demo/app/demo_app.h"
#include "apps/demo/exit/bench/bench.h"
#include "apps/demo/exit/variant/variant.h"

enum {
    PROBE_CALLS = 1000,
    PROBE_LARGE_BYTES = 4096,
    PROBE_SMALL_BYTES = 40,
    PROBE_FILE_MODE = 0600,
    REFOLD_REQUESTS = 255,
    REFOLD_REQUEST = 255,
    REFOLD_AMOUNT = 1
};

static const char PROBE_NAME[] = "probe";
static const double NS_PER_US = 1000.0;
static const double BYTES_PER_MIB = 1048576.0;

static unsigned char probe_bytes[PROBE_LARGE_BYTES];
static int64_t large_ns[PROBE_CALLS];
static int64_t small_ns[PROBE_CALLS];

static int by_value(const void *left, const void *right) {
    int64_t first = *(const int64_t *)left;
    int64_t second = *(const int64_t *)right;
    return (first > second) - (first < second);
}

static double median_us(int64_t *values, uint32_t count) {
    qsort(values, count, sizeof values[0], by_value);
    return (double)values[count / 2u] / NS_PER_US;
}

static bool timed_append(core_str_t name, uint32_t bytes, int64_t *spent) {
    ports_kfs_t files = bench_files();
    int64_t start = bench_now_ns();
    ports_kfs_err_t result = files.ops->append_sync(files.ctx, name, probe_bytes, bytes);
    *spent = bench_now_ns() - start;
    return result == PORTS_KFS_OK;
}

static bool probe_calls(core_str_t name) {
    ports_kfs_t files = bench_files();
    memset(probe_bytes, 0x5A, sizeof probe_bytes);
    if (files.ops->replace(files.ctx, name, probe_bytes, 0, PROBE_FILE_MODE) != PORTS_KFS_OK) return false;
    for (uint32_t index = 0; index < PROBE_CALLS; index++) {
        if (!timed_append(name, PROBE_LARGE_BYTES, &large_ns[index])) return false;
        if (!timed_append(name, PROBE_SMALL_BYTES, &small_ns[index])) return false;
    }
    return true;
}

int bench_sync_probe(const char *directory) {
    core_str_t name = {.ptr = PROBE_NAME, .len = sizeof PROBE_NAME - 1u};
    bool done;
    if (!bench_open_disk(directory) || !bench_remove(name)) return 1;
    done = probe_calls(name);
    (void)bench_remove(name);
    posix_fs_close(&bench_disk);
    if (!done) return 1;
    printf("{\"probe\":\"append_sync\",\"calls\":%u,\"us_4096\":%.1f,\"us_40\":%.1f}\n", 2u * PROBE_CALLS,
           median_us(large_ns, PROBE_CALLS), median_us(small_ns, PROBE_CALLS));
    return 0;
}

static bool refusing_run(uint32_t asks) {
    demo_load_tally tally;
    demo_load_plan plan = {.seed = BENCH_SEED, .asks = asks, .requests = REFOLD_REQUESTS,
                           .avoid_counter = VARIANT_REFUSING_COUNTER};
    demo_load_ask refusing = {.request = REFOLD_REQUEST, .counter = VARIANT_REFUSING_COUNTER,
                              .amount = REFOLD_AMOUNT, .label_bytes = 0, .reserved = 0, .label = {0}};
    memset(&tally, 0, sizeof tally);
    if (!demo_load_run(&bench_host, &plan, &tally)) return false;
    if (bench_watched.refold_ns != 0) return false;
    if (demo_load_push(&bench_host, &refusing) != EVHOST_OK) return false;
    return demo_load_drain(&bench_host, &tally) == EVHOST_IDLE && bench_watched.refold_ns != 0;
}

static void print_refold(uint32_t asks) {
    double nanoseconds = (double)bench_watched.refold_ns;
    double bytes = (double)bench_watched.refold_bytes;
    printf("{\"asks\":%u,\"refold_ns\":%.0f,\"bytes_refolded\":%.0f,\"ns_per_mib\":%.0f}\n", asks, nanoseconds, bytes,
           bytes > 0 ? nanoseconds * BYTES_PER_MIB / bytes : 0.0);
}

int bench_refold(const char *directory, uint32_t asks) {
    core_str_t name = demo_load_file_name();
    evhost_config config;
    bool done;
    if (!bench_open_disk(directory) || !bench_remove(name)) return 1;
    config = bench_config(&variant_undeclared_application, DEMO_LOAD_GROUP_STEPS);
    if (evhost_open(&bench_host, &config, NULL) != EVHOST_OK) return 1;
    done = refusing_run(asks);
    evhost_close(&bench_host);
    posix_fs_close(&bench_disk);
    if (!done) return 1;
    print_refold(asks);
    return 0;
}

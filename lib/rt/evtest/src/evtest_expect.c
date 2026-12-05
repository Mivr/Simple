#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/src/evtest_internal.h"

bool evtest_output_is(const evtest *bench, uint32_t index, const evtest_expect *expected) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (expected == NULL || (expected->payload == NULL && expected->len > 0)) return false;
    if (!evtest_output(bench, index, &head, &payload)) return false;
    if (head.kind != expected->kind || head.len != expected->len) return false;
    return expected->len == 0 || memcmp(payload, expected->payload, expected->len) == 0;
}

bool evtest_only_output(const evtest *bench, const evtest_expect *expected) {
    return evtest_output_count(bench) == 1 && evtest_output_is(bench, 0, expected);
}

static bool caused_in_order(const ev_head *head, uint64_t cause, int64_t time_us, uint32_t index) {
    if (head->cause != cause || head->time_us != time_us) return false;
    if (cause > UINT64_MAX - 1u - index) return false;
    return head->seq == cause + 1u + index;
}

bool evtest_outputs_caused_by(const evtest *bench, uint64_t cause, int64_t time_us) {
    rawfile_record record;
    if (!evtest_ready(bench) || bench->outputs == 0) return false;
    for (uint32_t index = 0; index < bench->outputs; index++) {
        if (!evtest_record_at(bench, index, &record) || !caused_in_order(&record.head, cause, time_us, index)) {
            return false;
        }
    }
    return true;
}

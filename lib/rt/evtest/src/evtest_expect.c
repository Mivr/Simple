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

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/assign/tests/assign_bench.h"

bool assign_bench_output_at(uint32_t index, ev_head *head, const unsigned char **payload) {
    uint32_t seen = 0;
    for (uint32_t place = 0; evtest_output(&assign_bench_kit()->bench, place, head, payload); place++) {
        if (head->kind == STAFF_CLOCK_WAKE) continue;
        if (seen == index) return true;
        seen++;
    }
    return false;
}

uint32_t assign_bench_count(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t count = 0;
    while (assign_bench_output_at(count, &head, &payload)) count++;
    return count;
}

const unsigned char *assign_bench_output(uint32_t index, ev_head *head) {
    const unsigned char *payload = NULL;
    return assign_bench_output_at(index, head, &payload) ? payload : NULL;
}

uint16_t assign_bench_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    return assign_bench_output_at(index, &head, &payload) ? head.kind : EV_NO_KIND;
}

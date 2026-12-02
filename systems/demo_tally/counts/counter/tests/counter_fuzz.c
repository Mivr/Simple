#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/counter/tests/counter_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 4, PAYLOAD_CAP = 80 };

typedef struct {
    counter_totals before;
    uint32_t preset_counter;
    int64_t preset_total;
    bool stored;
} fuzz_case;

static void require(bool holds) {
    if (!holds) abort();
}

static int64_t preset_total_of(const uint8_t *data) {
    int64_t total = (int16_t)(data[2] | (data[3] << 8));
    if ((data[0] & 4u) != 0) total = (int64_t)(COUNTS_TOTAL_LIMIT - (data[2] & 3u)) * ((data[0] & 8u) != 0 ? -1 : 1);
    return total;
}

static void start_case(fuzz_case *current, const uint8_t *data) {
    const counter_totals *totals;
    current->stored = (data[0] & 1u) != 0;
    current->preset_counter = 1u + data[1] % COUNTS_COUNTERS;
    current->preset_total = preset_total_of(data);
    require(counter_bench_open());
    require(counter_bench_added(current->preset_counter, current->preset_total, true) == EVTEST_OK);
    totals = counter_bench_totals();
    require(totals != NULL);
    current->before = *totals;
}

static bool reserved_is_zero(const uint8_t *reserved, size_t bytes) {
    for (size_t index = 0; index < bytes; index++)
        if (reserved[index] != 0) return false;
    return true;
}

static bool add_fits_layout(const unsigned char *payload, uint32_t length) {
    counts_add add;
    if (length < sizeof add) return false;
    memcpy(&add, payload, sizeof add);
    return length - sizeof add == add.label_bytes && add.label_bytes <= COUNTS_LABEL_MAX &&
           reserved_is_zero(add.reserved, sizeof add.reserved);
}

static bool add_fits_ranges(const unsigned char *payload) {
    counts_add add;
    memcpy(&add, payload, sizeof add);
    return add.counter >= 1 && add.counter <= COUNTS_COUNTER_MAX && add.amount >= -COUNTS_AMOUNT_LIMIT &&
           add.amount <= COUNTS_AMOUNT_LIMIT;
}

static uint16_t refusal_reason(const fuzz_case *current, const counts_add *add, int64_t *total) {
    *total = 0;
    if (add->counter == 0u || add->counter > COUNTS_COUNTERS) return COUNTS_REFUSED_UNKNOWN;
    *total = current->before.total[add->counter - 1u] + add->amount;
    if (*total > COUNTS_TOTAL_LIMIT || *total < -COUNTS_TOTAL_LIMIT) return COUNTS_REFUSED_FULL;
    return 0;
}

static void check_refused(const ev_head *head, const unsigned char *payload, const counts_add *add, uint16_t reason) {
    counts_refused refused;
    require(head->kind == COUNTS_REFUSED && head->len == sizeof refused);
    memcpy(&refused, payload, sizeof refused);
    require(refused.ticket == add->ticket && refused.counter == add->counter && refused.reserved == 0);
    require(refused.reason == reason);
}

static void check_confirmed(const ev_head *head, const unsigned char *payload, const counts_add *add, int64_t total) {
    counts_added added;
    require(head->kind == COUNTS_ADDED && head->len == sizeof added);
    memcpy(&added, payload, sizeof added);
    require(added.ticket == add->ticket && added.counter == add->counter && added.total == total && added.reserved == 0);
}

static void check_add_output(const fuzz_case *current, const counts_add *add) {
    ev_head head;
    const unsigned char *payload = NULL;
    int64_t total;
    uint16_t reason = refusal_reason(current, add, &total);
    require(evtest_output_count(counter_bench_get()) == 1);
    require(evtest_output(counter_bench_get(), 0, &head, &payload));
    if (reason != 0) check_refused(&head, payload, add, reason);
    else check_confirmed(&head, payload, add, total);
}

static void check_delivery(const fuzz_case *current, evtest_rc result, const unsigned char *payload, uint32_t length) {
    const counter_totals *totals = counter_bench_totals();
    counts_add add;
    require(result == EVTEST_OK || result == EVTEST_INVALID);
    require(totals != NULL && memcmp(totals, &current->before, sizeof *totals) == 0);
    if (result == EVTEST_OK) require(add_fits_layout(payload, length));
    if (add_fits_layout(payload, length) && (current->stored || add_fits_ranges(payload))) require(result == EVTEST_OK);
    if (result != EVTEST_OK) return;
    memcpy(&add, payload, sizeof add);
    check_add_output(current, &add);
}

static bool added_is_valid(const fuzz_case *current, const unsigned char *payload, uint32_t length) {
    counts_added added;
    if (length != sizeof added) return false;
    memcpy(&added, payload, sizeof added);
    if (added.reserved != 0) return false;
    if (current->stored) return true;
    return added.counter >= 1 && added.counter <= COUNTS_COUNTERS && added.total >= -COUNTS_TOTAL_LIMIT &&
           added.total <= COUNTS_TOTAL_LIMIT;
}

static void apply_added(counter_totals *expected, const unsigned char *payload) {
    counts_added added;
    memcpy(&added, payload, sizeof added);
    if (added.counter < 1 || added.counter > COUNTS_COUNTERS) return;
    expected->total[added.counter - 1u] = added.total;
    expected->changes++;
}

static void check_fold(const fuzz_case *current, evtest_rc result, const unsigned char *payload, uint32_t length) {
    const counter_totals *totals = counter_bench_totals();
    static counter_totals expected;
    expected = current->before;
    require(totals != NULL);
    require(result == (added_is_valid(current, payload, length) ? EVTEST_OK : EVTEST_INVALID));
    if (result == EVTEST_OK) apply_added(&expected, payload);
    require(memcmp(totals, &expected, sizeof expected) == 0);
}

static void run_case(const uint8_t *data, const unsigned char *payload, uint32_t length) {
    static fuzz_case current;
    start_case(&current, data);
    if ((data[0] & 2u) != 0) {
        check_fold(&current, counter_bench_fold(COUNTS_ADDED, payload, length, current.stored), payload, length);
        return;
    }
    check_delivery(&current, counter_bench_deliver(COUNTS_ADD, payload, length, current.stored), payload, length);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    unsigned char payload[PAYLOAD_CAP] = {0};
    uint32_t length;
    if (size < HEADER_BYTES) return 0;
    length = (uint32_t)(size - HEADER_BYTES < PAYLOAD_CAP ? size - HEADER_BYTES : PAYLOAD_CAP);
    memcpy(payload, data + HEADER_BYTES, length);
    if ((data[0] & 16u) != 0 && length > COUNTS_ADD_BYTES) length = COUNTS_ADD_BYTES;
    run_case(data, payload, length);
    return 0;
}

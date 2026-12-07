#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/counter/tests/counter_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 2, PRESET_BYTES = 10, PRESET_MAX = 8, PAYLOAD_CAP = 80 };

typedef struct fuzz_case {
    counter_totals before;
    counter_totals model;
    uint32_t last_counter;
    bool stored;
} fuzz_case;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t preset_counter(uint8_t selector) {
    if (selector <= 70u) return selector;
    if (selector == 71u) return COUNTS_COUNTER_MAX;
    if (selector == 72u) return UINT32_MAX;
    return 1u + selector % COUNTS_COUNTERS;
}

static int64_t preset_total(uint8_t mode, const uint8_t *raw_bytes) {
    uint64_t raw;
    int64_t total;
    memcpy(&raw, raw_bytes, sizeof raw);
    memcpy(&total, raw_bytes, sizeof total);
    if ((mode & 3u) == 1u) return INT64_MAX - (int64_t)(raw % 4u);
    if ((mode & 3u) == 2u) return INT64_MIN + (int64_t)(raw % 4u);
    if ((mode & 3u) == 3u) return (int64_t)(raw % 12001u) - 6000;
    return total;
}

static void apply_added(counter_totals *expected, const counts_added *added) {
    if (added->counter < 1 || added->counter > COUNTS_COUNTERS) return;
    expected->total[added->counter - 1u] = added->total;
    expected->changes++;
}

static bool total_in_range(int64_t total) {
    return total >= -COUNTS_TOTAL_LIMIT && total <= COUNTS_TOTAL_LIMIT;
}

static void apply_answered(counter_totals *expected, const counts_answered *answered) {
    if (answered->outcome != COUNTS_OUTCOME_ADDED || !total_in_range(answered->total)) return;
    if (answered->counter < 1 || answered->counter > COUNTS_COUNTERS) return;
    expected->total[answered->counter - 1u] = answered->total;
    expected->changes++;
}

static void fold_answered_preset(fuzz_case *current, const uint8_t *record) {
    counts_answered answered = {.call = counter_bench_call(), .counter = preset_counter(record[0]),
                                .total = preset_total(record[1], record + 2),
                                .outcome = (record[1] & 128u) != 0 ? COUNTS_OUTCOME_ADDED : (uint8_t)((record[1] >> 2) & 7u)};
    require(counter_bench_answered(&answered, true) == EVTEST_OK);
    apply_answered(&current->model, &answered);
    current->last_counter = answered.counter;
}

static void fold_preset(fuzz_case *current, const uint8_t *record) {
    counts_added added = {.ticket = 3, .counter = preset_counter(record[0]), .total = preset_total(record[1], record + 2)};
    require(counter_bench_added(added.counter, added.total, true) == EVTEST_OK);
    apply_added(&current->model, &added);
    current->last_counter = added.counter;
}

static size_t start_case(fuzz_case *current, const uint8_t *data, size_t size) {
    const counter_totals *totals;
    size_t count = data[1] % (PRESET_MAX + 1u);
    if (count > (size - HEADER_BYTES) / PRESET_BYTES) count = (size - HEADER_BYTES) / PRESET_BYTES;
    current->stored = (data[0] & 1u) != 0;
    memset(&current->model, 0, sizeof current->model);
    current->last_counter = 1;
    require(counter_bench_open());
    for (size_t index = 0; index < count; index++) {
        if ((data[0] & 4u) != 0) fold_answered_preset(current, data + HEADER_BYTES + index * PRESET_BYTES);
        else fold_preset(current, data + HEADER_BYTES + index * PRESET_BYTES);
    }
    totals = counter_bench_totals();
    require(totals != NULL && memcmp(totals, &current->model, sizeof *totals) == 0);
    current->before = *totals;
    return HEADER_BYTES + count * PRESET_BYTES;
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
    __int128 wide;
    int64_t held;
    *total = 0;
    if (add->counter == 0u || add->counter > COUNTS_COUNTERS) return COUNTS_REFUSED_UNKNOWN;
    held = current->before.total[add->counter - 1u];
    wide = (__int128)held + add->amount;
    if (held > COUNTS_TOTAL_LIMIT || held < -COUNTS_TOTAL_LIMIT) return COUNTS_REFUSED_FULL;
    if (wide > COUNTS_TOTAL_LIMIT || wide < -COUNTS_TOTAL_LIMIT) return COUNTS_REFUSED_FULL;
    *total = (int64_t)wide;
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

static void apply_event(counter_totals *expected, const unsigned char *payload) {
    counts_added added;
    memcpy(&added, payload, sizeof added);
    apply_added(expected, &added);
}

static void check_fold(const fuzz_case *current, evtest_rc result, const unsigned char *payload, uint32_t length) {
    const counter_totals *totals = counter_bench_totals();
    static counter_totals expected;
    expected = current->before;
    require(totals != NULL);
    require(result == (added_is_valid(current, payload, length) ? EVTEST_OK : EVTEST_INVALID));
    if (result == EVTEST_OK) apply_event(&expected, payload);
    require(memcmp(totals, &expected, sizeof expected) == 0);
}

static uint32_t shape_add(const fuzz_case *current, unsigned char *payload, uint32_t length, uint8_t flags) {
    if ((flags & 64u) != 0) {
        length = COUNTS_ADD_BYTES;
        memset(payload + 16, 0, COUNTS_ADD_BYTES - 16);
    }
    if ((flags & 32u) != 0 && length >= COUNTS_ADD_BYTES) memcpy(payload + 8, &current->last_counter, sizeof current->last_counter);
    return length;
}

static bool call_holds(const call_request *call) {
    return call->ticket.tool <= CALL_TOOL_MAX && call->ticket.caller >= CALL_CALLER_PERSON &&
           call->ticket.caller <= CALL_CALLER_LOGGED && call->args_bytes <= CALL_ARGS_MAX &&
           call->address.system >= 1 && call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1 &&
           call->address.slot <= CALL_SLOT_MAX;
}

static bool answered_values_ok(const counts_answered *answered) {
    return call_holds(&answered->call) && total_in_range(answered->total) && answered->counter <= COUNTS_COUNTERS &&
           answered->amount >= -COUNTS_AMOUNT_LIMIT && answered->amount <= COUNTS_AMOUNT_LIMIT &&
           answered->outcome >= COUNTS_OUTCOME_ADDED && answered->outcome <= COUNTS_OUTCOME_BROKEN;
}

static void fold_answered_case(const fuzz_case *current, const unsigned char *payload, uint8_t flags) {
    counts_answered answered;
    static counter_totals expected;
    evtest_rc result;
    memcpy(&answered, payload, sizeof answered);
    answered.call.ticket.reserved = 0;
    answered.text_bytes = 0;
    memset(answered.reserved, 0, sizeof answered.reserved);
    if ((flags & 16u) != 0) answered.call = counter_bench_call();
    if ((flags & 32u) != 0) answered.outcome = COUNTS_OUTCOME_ADDED;
    if ((flags & 64u) != 0) answered.counter = current->last_counter;
    if ((flags & 128u) != 0) answered.total = (int64_t)((uint64_t)answered.total % 10001u) - COUNTS_TOTAL_LIMIT;
    result = counter_bench_answered(&answered, current->stored);
    require(result == (current->stored || answered_values_ok(&answered) ? EVTEST_OK : EVTEST_INVALID));
    expected = current->before;
    if (result == EVTEST_OK) apply_answered(&expected, &answered);
    require(memcmp(counter_bench_totals(), &expected, sizeof expected) == 0);
}

static counts_answered expected_answer(const fuzz_case *current, const counts_ask_add *ask, bool show) {
    counts_answered answered = {.call = ask->call, .outcome = COUNTS_OUTCOME_BROKEN};
    int64_t held = 0;
    bool known = ask->counter >= 1 && ask->counter <= COUNTS_COUNTERS;
    if (known) held = current->before.total[ask->counter - 1u];
    if (!known || !total_in_range(held)) return answered;
    if (show) {
        answered.counter = ask->counter;
        answered.total = held;
        answered.outcome = COUNTS_OUTCOME_SHOWN;
        return answered;
    }
    if (ask->amount < -COUNTS_AMOUNT_LIMIT || ask->amount > COUNTS_AMOUNT_LIMIT) return answered;
    answered.counter = ask->counter;
    answered.amount = ask->amount;
    answered.total = total_in_range(held + ask->amount) ? held + ask->amount : held;
    answered.outcome = total_in_range(held + ask->amount) ? COUNTS_OUTCOME_ADDED : COUNTS_OUTCOME_FULL;
    return answered;
}

static bool ask_values_ok(const counts_ask_add *ask, bool show) {
    if (!call_holds(&ask->call) || ask->counter < 1 || ask->counter > COUNTS_COUNTERS) return false;
    return show || (ask->amount >= -COUNTS_AMOUNT_LIMIT && ask->amount <= COUNTS_AMOUNT_LIMIT);
}

static void check_ask(const fuzz_case *current, evtest_rc result, const counts_ask_add *ask, bool show) {
    counts_answered answered = expected_answer(current, ask, show);
    require(result == (current->stored || ask_values_ok(ask, show) ? EVTEST_OK : EVTEST_INVALID));
    require(memcmp(counter_bench_totals(), &current->before, sizeof current->before) == 0);
    if (result != EVTEST_OK) return;
    if (!call_holds(&ask->call)) {
        require(evtest_output_count(counter_bench_get()) == 0);
        return;
    }
    require(counter_bench_only_answered_of(&answered));
}

static void deliver_ask_case(const fuzz_case *current, const unsigned char *payload, uint8_t flags) {
    counts_ask_add ask;
    bool show = (flags & 128u) != 0;
    memcpy(&ask, payload, sizeof ask);
    ask.call.ticket.reserved = 0;
    if ((flags & 16u) != 0) ask.call = counter_bench_call();
    if ((flags & 32u) != 0) ask.counter = current->last_counter;
    if ((flags & 64u) != 0) ask.amount = (int32_t)((uint32_t)ask.amount % 2001u) - COUNTS_AMOUNT_LIMIT;
    if (show) ask.amount = 0;
    check_ask(current, counter_bench_deliver(show ? COUNTS_ASK_SHOW : COUNTS_ASK_ADD, &ask, sizeof ask, current->stored),
              &ask, show);
}

static void run_case(const uint8_t *data, size_t size) {
    static fuzz_case current;
    unsigned char payload[PAYLOAD_CAP] = {0};
    size_t offset = start_case(&current, data, size);
    uint32_t length = (uint32_t)(size - offset < PAYLOAD_CAP ? size - offset : PAYLOAD_CAP);
    memcpy(payload, data + offset, length);
    if ((data[0] & 8u) != 0) {
        if ((data[0] & 2u) != 0) fold_answered_case(&current, payload, data[0]);
        else deliver_ask_case(&current, payload, data[0]);
        return;
    }
    if ((data[0] & 16u) != 0 && length > COUNTS_ADD_BYTES) length = COUNTS_ADD_BYTES;
    if ((data[0] & 2u) != 0) {
        check_fold(&current, counter_bench_fold(COUNTS_ADDED, payload, length, current.stored), payload, length);
        return;
    }
    length = shape_add(&current, payload, length, data[0]);
    check_delivery(&current, counter_bench_deliver(COUNTS_ADD, payload, length, current.stored), payload, length);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) return 0;
    run_case(data, size);
    return 0;
}

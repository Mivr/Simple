#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/demo_kiosk/desk/desk/tests/desk_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 2, PRESET_BYTES = 12, PRESET_MAX = 12, PAYLOAD_CAP = 80, KIND_COUNT = 5, SEQUENCE_MAX = 48,
       SEQUENCE_REQUESTS = 8 };

typedef struct {
    desk_book book;
    desk_roster roster;
    bool stored;
} fuzz_case;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t read_u32(const uint8_t *bytes) {
    uint32_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

static uint32_t extreme_request(uint8_t selector, uint32_t raw) {
    if (selector % 4u == 0u) return raw % (DESK_REQUEST_MAX + 1u);
    if (selector % 4u == 1u) return DESK_REQUEST_MAX + raw % 3u;
    if (selector % 4u == 2u) return UINT32_MAX - raw % 3u;
    return raw;
}

static void mark(uint64_t *bitmap, uint32_t request) {
    if (request > DESK_REQUEST_MAX) return;
    bitmap[request / 64u] |= (uint64_t)1 << (request % 64u);
}

static void model_waiting_down(desk_book *model) {
    if (model->waiting > 0u) model->waiting--;
}

static void model_answer(desk_book *model, uint32_t request, uint16_t outcome) {
    if (request > DESK_REQUEST_MAX) return;
    if (outcome == DESK_OUTCOME_DUPLICATE) return;
    mark(model->answered, request);
    if ((outcome >= DESK_OUTCOME_ADDED && outcome <= DESK_OUTCOME_UNKNOWN) || outcome == DESK_OUTCOME_OTHER)
        model_waiting_down(model);
}

static void fold_ask_preset(fuzz_case *current, uint32_t request) {
    unsigned char payload[DESK_ASK_BYTES + DESK_LABEL_MAX] = {0};
    desk_ask ask = {.request = request, .counter = UINT32_MAX, .amount = INT32_MIN, .label_bytes = request % 33u};
    memcpy(payload, &ask, sizeof ask);
    require(desk_bench_fold(DESK_ASK, payload, (uint32_t)sizeof ask + ask.label_bytes, true) == EVTEST_OK);
    mark(current->book.seen, request);
}

static void fold_answer_preset(fuzz_case *current, uint32_t request, uint16_t outcome) {
    desk_answer answer = {.total = INT64_MIN, .counter = UINT32_MAX, .request = request, .outcome = outcome};
    require(desk_bench_fold(DESK_ANSWER, &answer, sizeof answer, true) == EVTEST_OK);
    model_answer(&current->book, request, outcome);
}

static void fold_present_preset(fuzz_case *current, uint16_t system) {
    unsigned char payload[ROLL_PRESENT_BYTES + DESK_LABEL_MAX] = {0};
    roll_present present = {.starts = UINT64_MAX, .system = system, .base = UINT16_MAX, .label_bytes = system % 33u};
    memcpy(payload, &present, sizeof present);
    require(desk_bench_fold(DESK_ROLL_PRESENT, payload, (uint32_t)sizeof present + present.label_bytes, true) == EVTEST_OK);
    if (system >= 1u && system <= DESK_ROSTER_SYSTEMS) current->roster.presents[system - 1u]++;
}

static void fold_preset(fuzz_case *current, const uint8_t *record) {
    uint32_t request = extreme_request(record[1], read_u32(record + 2));
    uint16_t word = (uint16_t)(read_u32(record + 6) & 0xFFFFu);
    uint16_t outcome = record[10] % 3u == 0u ? word : (uint16_t)(record[10] % 8u);
    uint16_t system = record[11] % 3u == 0u ? word : (uint16_t)(record[11] % 20u);
    if (record[0] % 4u == 0u) fold_ask_preset(current, request);
    else if (record[0] % 4u == 1u) {
        desk_waiting waiting = {.request = request};
        require(desk_bench_fold(DESK_WAITING, &waiting, sizeof waiting, true) == EVTEST_OK);
        if (request <= DESK_REQUEST_MAX && current->book.waiting < UINT32_MAX) current->book.waiting++;
    } else if (record[0] % 4u == 2u) fold_answer_preset(current, request, outcome);
    else fold_present_preset(current, system);
}

static size_t start_case(fuzz_case *current, const uint8_t *data, size_t size) {
    size_t count = data[1] % (PRESET_MAX + 1u);
    if (count > (size - HEADER_BYTES) / PRESET_BYTES) count = (size - HEADER_BYTES) / PRESET_BYTES;
    current->stored = (data[0] & 1u) != 0;
    memset(&current->book, 0, sizeof current->book);
    memset(&current->roster, 0, sizeof current->roster);
    require(desk_bench_open());
    for (size_t index = 0; index < count; index++) fold_preset(current, data + HEADER_BYTES + index * PRESET_BYTES);
    require(memcmp(desk_bench_book(), &current->book, sizeof current->book) == 0);
    require(memcmp(desk_bench_roster(), &current->roster, sizeof current->roster) == 0);
    return HEADER_BYTES + count * PRESET_BYTES;
}

static bool seen(const fuzz_case *current, uint32_t request) {
    return desk_bench_bit(current->book.seen, request);
}

static bool reply_is_open(const fuzz_case *current, uint64_t ticket) {
    return ticket <= DESK_REQUEST_MAX && seen(current, (uint32_t)ticket) &&
           !desk_bench_bit(current->book.answered, (uint32_t)ticket);
}

static bool zeroes(const uint8_t *bytes, size_t count) {
    for (size_t index = 0; index < count; index++)
        if (bytes[index] != 0) return false;
    return true;
}

static bool ask_layout(const unsigned char *payload, uint32_t length) {
    desk_ask ask;
    if (length < sizeof ask) return false;
    memcpy(&ask, payload, sizeof ask);
    return length - sizeof ask == ask.label_bytes && ask.label_bytes <= DESK_LABEL_MAX && zeroes(ask.reserved, sizeof ask.reserved);
}

static bool ask_ranges(const unsigned char *payload) {
    desk_ask ask;
    memcpy(&ask, payload, sizeof ask);
    return ask.request <= DESK_REQUEST_MAX;
}

static void check_answer(const ev_head *head, const unsigned char *payload, const desk_answer *expected) {
    desk_answer answer;
    require(head->kind == DESK_ANSWER && head->len == sizeof answer);
    memcpy(&answer, payload, sizeof answer);
    require(answer.total == expected->total && answer.counter == expected->counter);
    require(answer.request == expected->request && answer.outcome == expected->outcome);
    require(zeroes(answer.reserved, sizeof answer.reserved));
}

static void check_forward(const unsigned char *payload, uint32_t length) {
    ev_head head;
    const unsigned char *out = NULL;
    desk_ask ask;
    counts_add add;
    memcpy(&ask, payload, sizeof ask);
    require(evtest_output_count(desk_bench_get()) == 2);
    require(evtest_output(desk_bench_get(), 0, &head, &out) && head.kind == DESK_BENCH_FOREIGN_ADD && head.len == length + 8u);
    memcpy(&add, out, sizeof add);
    require(add.ticket == ask.request && add.counter == ask.counter && add.amount == ask.amount);
    require(add.label_bytes == ask.label_bytes && zeroes(add.reserved, sizeof add.reserved));
    require(memcmp(out + sizeof add, payload + sizeof ask, ask.label_bytes) == 0);
    require(evtest_output(desk_bench_get(), 1, &head, &out) && head.kind == DESK_WAITING && head.len == DESK_WAITING_BYTES);
    require(read_u32(out) == ask.request && read_u32(out + 4) == 0u);
}

static void check_ask_output(const fuzz_case *current, const unsigned char *payload, uint32_t length) {
    ev_head head;
    const unsigned char *out = NULL;
    desk_ask ask;
    desk_answer expected = {0};
    memcpy(&ask, payload, sizeof ask);
    expected.counter = ask.counter;
    expected.request = ask.request;
    if (ask.request > DESK_REQUEST_MAX) {
        require(evtest_output_count(desk_bench_get()) == 0);
        return;
    }
    if (seen(current, ask.request)) expected.outcome = DESK_OUTCOME_DUPLICATE;
    else if (ask.counter < 1u || ask.counter > DESK_COUNTER_MAX || ask.amount < -DESK_AMOUNT_LIMIT || ask.amount > DESK_AMOUNT_LIMIT)
        expected.outcome = DESK_OUTCOME_REJECTED;
    else {
        check_forward(payload, length);
        return;
    }
    require(evtest_output_count(desk_bench_get()) == 1 && evtest_output(desk_bench_get(), 0, &head, &out));
    check_answer(&head, out, &expected);
}

static void check_state_unchanged(const fuzz_case *current) {
    require(memcmp(desk_bench_book(), &current->book, sizeof current->book) == 0);
    require(memcmp(desk_bench_roster(), &current->roster, sizeof current->roster) == 0);
}

static void deliver_ask(const fuzz_case *current, const unsigned char *payload, uint32_t length) {
    evtest_rc result = desk_bench_deliver(DESK_ASK, payload, length, current->stored);
    require(result == EVTEST_OK || result == EVTEST_INVALID);
    check_state_unchanged(current);
    if (result == EVTEST_OK) require(ask_layout(payload, length));
    if (ask_layout(payload, length) && (current->stored || ask_ranges(payload))) require(result == EVTEST_OK);
    if (result == EVTEST_OK) check_ask_output(current, payload, length);
}

static void deliver_added(const fuzz_case *current, const unsigned char *payload, uint32_t length) {
    counts_added added;
    desk_answer expected = {.outcome = DESK_OUTCOME_ADDED};
    ev_head head;
    const unsigned char *out = NULL;
    evtest_rc result = desk_bench_deliver(DESK_BENCH_FOREIGN_ADDED, payload, length, current->stored);
    require(result == EVTEST_OK || result == EVTEST_INVALID);
    check_state_unchanged(current);
    if (result != EVTEST_OK) return;
    require(length == sizeof added);
    memcpy(&added, payload, sizeof added);
    expected.total = added.total;
    expected.counter = added.counter;
    expected.request = (uint32_t)added.ticket;
    if (!reply_is_open(current, added.ticket)) {
        require(evtest_output_count(desk_bench_get()) == 0);
        return;
    }
    require(evtest_output_count(desk_bench_get()) == 1 && evtest_output(desk_bench_get(), 0, &head, &out));
    check_answer(&head, out, &expected);
}

static void deliver_refused(const fuzz_case *current, const unsigned char *payload, uint32_t length) {
    counts_refused refused;
    desk_answer expected = {0};
    ev_head head;
    const unsigned char *out = NULL;
    evtest_rc result = desk_bench_deliver(DESK_BENCH_FOREIGN_REFUSED, payload, length, current->stored);
    require(result == EVTEST_OK || result == EVTEST_INVALID);
    check_state_unchanged(current);
    if (result != EVTEST_OK) return;
    require(length == sizeof refused);
    memcpy(&refused, payload, sizeof refused);
    expected.counter = refused.counter;
    expected.request = (uint32_t)refused.ticket;
    expected.outcome = DESK_OUTCOME_OTHER;
    if (refused.reason == COUNTS_REFUSED_FULL) expected.outcome = DESK_OUTCOME_FULL;
    if (refused.reason == COUNTS_REFUSED_UNKNOWN) expected.outcome = DESK_OUTCOME_UNKNOWN;
    if (!reply_is_open(current, refused.ticket)) {
        require(evtest_output_count(desk_bench_get()) == 0);
        return;
    }
    require(evtest_output_count(desk_bench_get()) == 1 && evtest_output(desk_bench_get(), 0, &head, &out));
    check_answer(&head, out, &expected);
}

static void model_fold_ask(desk_book *model, const unsigned char *payload) {
    desk_ask ask;
    memcpy(&ask, payload, sizeof ask);
    mark(model->seen, ask.request);
}

static void model_fold_waiting(desk_book *model, const unsigned char *payload) {
    if (read_u32(payload) <= DESK_REQUEST_MAX && model->waiting < UINT32_MAX) model->waiting++;
}

static void model_fold_answer(desk_book *model, const unsigned char *payload) {
    desk_answer answer;
    memcpy(&answer, payload, sizeof answer);
    model_answer(model, answer.request, answer.outcome);
}

static void model_fold_present(desk_roster *model, const unsigned char *payload) {
    roll_present present;
    memcpy(&present, payload, sizeof present);
    if (present.system >= 1u && present.system <= DESK_ROSTER_SYSTEMS) model->presents[present.system - 1u]++;
}

static void model_fold(fuzz_case *model, uint16_t kind, const unsigned char *payload) {
    if (kind == DESK_ASK) model_fold_ask(&model->book, payload);
    else if (kind == DESK_WAITING) model_fold_waiting(&model->book, payload);
    else if (kind == DESK_ANSWER) model_fold_answer(&model->book, payload);
    else model_fold_present(&model->roster, payload);
}

static bool fold_layout(uint16_t kind, const unsigned char *payload, uint32_t length) {
    desk_answer answer;
    roll_present present;
    if (kind == DESK_ASK) return ask_layout(payload, length);
    if (kind == DESK_WAITING) return length == sizeof(desk_waiting) && read_u32(payload + 4) == 0u;
    if (kind == DESK_ANSWER) return length == sizeof answer && zeroes(payload + 18, 6);
    if (length < sizeof present) return false;
    memcpy(&present, payload, sizeof present);
    return length - sizeof present == present.label_bytes && present.label_bytes <= DESK_LABEL_MAX && present.reserved == 0u;
}

static bool fold_ranges(uint16_t kind, const unsigned char *payload) {
    desk_answer answer;
    roll_present present;
    if (kind == DESK_ASK) return ask_ranges(payload);
    if (kind == DESK_WAITING) return read_u32(payload) <= DESK_REQUEST_MAX;
    if (kind == DESK_ANSWER) {
        memcpy(&answer, payload, sizeof answer);
        return answer.request <= DESK_REQUEST_MAX && answer.outcome >= 1u && answer.outcome <= DESK_OUTCOME_OTHER;
    }
    memcpy(&present, payload, sizeof present);
    return present.system >= 1u && present.system <= DESK_ROSTER_SYSTEMS;
}

static void fold_payload(const fuzz_case *current, uint16_t kind, const unsigned char *payload, uint32_t length) {
    static fuzz_case expected;
    evtest_rc result = desk_bench_fold(kind, payload, length, current->stored);
    bool layout = fold_layout(kind, payload, length);
    require(result == EVTEST_OK || result == EVTEST_INVALID);
    expected = *current;
    if (layout && (current->stored || fold_ranges(kind, payload))) {
        require(result == EVTEST_OK);
        model_fold(&expected, kind, payload);
    } else {
        require(result == EVTEST_INVALID);
    }
    check_state_unchanged(&expected);
}

static void run_case(const uint8_t *data, size_t size) {
    static fuzz_case current;
    unsigned char payload[PAYLOAD_CAP] = {0};
    size_t offset = start_case(&current, data, size);
    uint32_t length = (uint32_t)(size - offset < PAYLOAD_CAP ? size - offset : PAYLOAD_CAP);
    uint8_t choice = (uint8_t)((data[0] >> 1) % (2u * KIND_COUNT));
    memcpy(payload, data + offset, length);
    if ((data[0] & 128u) != 0 && length > DESK_ASK_BYTES) length = DESK_ASK_BYTES;
    if (choice == 0) deliver_ask(&current, payload, length);
    else if (choice == 1) deliver_added(&current, payload, length);
    else if (choice == 2) deliver_refused(&current, payload, length);
    else fold_payload(&current, (uint16_t)(DESK_ASK + (choice - 3u) % 4u), payload, length);
}

typedef struct {
    bool seen[SEQUENCE_REQUESTS];
    bool answered[SEQUENCE_REQUESTS];
    uint32_t open;
} sequence_model;

static void expect_answer(uint32_t request, uint32_t counter, uint16_t outcome, int64_t total) {
    desk_answer expected = {.total = total, .counter = counter, .request = request, .outcome = outcome};
    ev_head head;
    const unsigned char *out = NULL;
    require(evtest_output_count(desk_bench_get()) == 1 && evtest_output(desk_bench_get(), 0, &head, &out));
    check_answer(&head, out, &expected);
}

static void check_sequence_book(const sequence_model *model) {
    const desk_book *book = desk_bench_book();
    for (uint32_t request = 0; request <= DESK_REQUEST_MAX; request++) {
        bool modeled = request < SEQUENCE_REQUESTS;
        require(desk_bench_bit(book->seen, request) == (modeled && model->seen[request]));
        require(desk_bench_bit(book->answered, request) == (modeled && model->answered[request]));
    }
    require(book->waiting == model->open);
}

static void sequence_ask(sequence_model *model, uint32_t request, uint32_t counter) {
    bool valid = counter == 3u;
    require(desk_bench_ask(request, counter, 5, "") == EVTEST_OK);
    if (model->seen[request]) expect_answer(request, counter, DESK_OUTCOME_DUPLICATE, 0);
    else if (!valid) expect_answer(request, counter, DESK_OUTCOME_REJECTED, 0);
    else require(evtest_output_count(desk_bench_get()) == 2);
    require(desk_bench_fold_ask(request, false) == EVTEST_OK && evtest_kit_fold_outputs(desk_bench_kit()) == EVTEST_OK);
    if (model->seen[request]) return;
    model->seen[request] = true;
    model->answered[request] = !valid;
    if (valid) model->open++;
}

static uint16_t outcome_of(uint16_t reason) {
    if (reason == COUNTS_REFUSED_FULL) return DESK_OUTCOME_FULL;
    if (reason == COUNTS_REFUSED_UNKNOWN) return DESK_OUTCOME_UNKNOWN;
    return DESK_OUTCOME_OTHER;
}

static void sequence_reply(sequence_model *model, uint32_t request, uint8_t step) {
    uint16_t reason = (uint16_t)(step >> 5);
    bool stored = reason != COUNTS_REFUSED_FULL && reason != COUNTS_REFUSED_UNKNOWN;
    bool added = (step & 3u) == 2u;
    bool open = model->seen[request] && !model->answered[request];
    require((added ? desk_bench_added(request, step, 1, false) : desk_bench_refused(request, 1, reason, stored)) == EVTEST_OK);
    if (!open) require(evtest_output_count(desk_bench_get()) == 0);
    else expect_answer(request, 1, added ? DESK_OUTCOME_ADDED : outcome_of(reason), added ? step : 0);
    require(evtest_kit_fold_outputs(desk_bench_kit()) == EVTEST_OK);
    if (!open) return;
    model->answered[request] = true;
    model->open--;
}

static void run_sequence(const uint8_t *steps, size_t count) {
    sequence_model model;
    memset(&model, 0, sizeof model);
    require(desk_bench_open());
    if (count > SEQUENCE_MAX) count = SEQUENCE_MAX;
    for (size_t index = 0; index < count; index++) {
        uint32_t request = (steps[index] >> 2) & 7u;
        if ((steps[index] & 2u) == 0u) sequence_ask(&model, request, (steps[index] & 1u) != 0u ? 0u : 3u);
        else sequence_reply(&model, request, steps[index]);
        check_sequence_book(&model);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) return 0;
    run_case(data, size);
    run_sequence(data + HEADER_BYTES, size - HEADER_BYTES);
    return 0;
}

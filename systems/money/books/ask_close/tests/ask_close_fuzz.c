#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/money/books/ask_close/tests/ask_close_bench.h"
#include "systems/money/books/ask_close/tests/ask_close_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    HEADER_BYTES = 64,
    SELECTORS_AT = 2,
    SEED_AT = 40,
    SPOIL_AT = 48,
    RAW_CAP = 1200,
    STORED_ACCOUNTS = 4,
    STORED_DEVICES = 3,
    STORED_COUNTS = 4
};

static const char close_failure[] = "the month-end tools are not available.";

typedef struct delivered {
    uint32_t count;
    uint16_t kind;
    uint16_t reserved;
    const unsigned char *payload;
    uint32_t bytes;
    uint32_t spare;
} delivered;

typedef struct sending {
    ask_bench_scene scene;
    bool through_kit;
    uint8_t reserved[7];
} sending;

typedef struct kept_state {
    books_bankbook_account_set accounts[STORED_ACCOUNTS];
    books_fiscal_device_set devices[STORED_DEVICES];
    monthend_month_row first_month;
    uint32_t counts[STORED_COUNTS];
} kept_state;

static char json[MODEL_JSON_CAP];
static ask_bench_book captured;
static model_expect want;
static kept_state kept;
static bool seeded;

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t next_random(uint64_t *state) {
    uint64_t mixed = (*state += 0x9E3779B97F4A7C15u);
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9u;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBu;
    return mixed ^ (mixed >> 31);
}

static uint32_t extreme(uint64_t *state, uint32_t cap) {
    const uint32_t picks[] = {0, 1, 2, 3, cap - 1u, cap, cap + 1u, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu};
    uint64_t choice = next_random(state);
    if (choice % 7u == 0u) return (uint32_t)(choice >> 8);
    return picks[(choice >> 3) % (sizeof picks / sizeof picks[0])];
}

static uint32_t *count_of(const ask_bench_images *images, uint32_t which) {
    uint32_t *counts[STORED_COUNTS] = {&images->months->n_months, &images->book->n_accounts,
                                       &images->fiscal->n_devices, &images->invoices->n_records};
    return counts[which];
}

static void keep_state(void) {
    ask_bench_images images = ask_bench_world();
    memcpy(kept.accounts, images.book->accounts, sizeof kept.accounts);
    memcpy(kept.devices, images.fiscal->devices, sizeof kept.devices);
    kept.first_month = images.months->months[0];
    for (uint32_t which = 0; which < STORED_COUNTS; which++) kept.counts[which] = *count_of(&images, which);
}

static void restore_state(void) {
    ask_bench_images images = ask_bench_world();
    memcpy(images.book->accounts, kept.accounts, sizeof kept.accounts);
    memcpy(images.fiscal->devices, kept.devices, sizeof kept.devices);
    images.months->months[0] = kept.first_month;
    for (uint32_t which = 0; which < STORED_COUNTS; which++) *count_of(&images, which) = kept.counts[which];
}

static void spoil_device(books_fiscal_device_set *device, uint64_t *state) {
    device->label_len = (uint8_t)extreme(state, BOOKS_DEVICE_LABEL_MAX);
    device->serial_len = (uint8_t)extreme(state, BOOKS_SERIAL_MAX);
    device->memory_len = (uint8_t)extreme(state, BOOKS_MEMORY_MAX);
    device->mirror = (uint8_t)next_random(state);
    device->vendor = (uint8_t)next_random(state);
    device->register_kind = (uint8_t)next_random(state);
    device->from_day = (int32_t)extreme(state, BOOKS_DAY_MAX);
    device->to_day = (int32_t)extreme(state, BOOKS_DAY_MAX);
}

static void spoil_stored(const uint8_t *data) {
    static const uint32_t caps[STORED_COUNTS] = {MONTHEND_MONTHS_CAP, BOOKS_ACCOUNTS_MAX, BOOKS_DEVICES_MAX,
                                                 MONEY_INVOICES_CAP};
    uint64_t state = 0;
    ask_bench_images images = ask_bench_world();
    memcpy(&state, data + SEED_AT, sizeof state);
    for (uint32_t which = 0; which < STORED_COUNTS; which++) *count_of(&images, which) = extreme(&state, caps[which]);
    for (uint8_t place = 0; place < data[SPOIL_AT] % (STORED_ACCOUNTS + 1u); place++) {
        images.book->accounts[place].label_len = (uint8_t)extreme(&state, BOOKS_LABEL_MAX);
        images.book->accounts[place].account = (uint8_t)next_random(&state);
    }
    for (uint8_t place = 0; place < data[SPOIL_AT + 1] % (STORED_DEVICES + 1u); place++) {
        spoil_device(&images.fiscal->devices[place], &state);
    }
    images.months->months[0].month_day = (int32_t)extreme(&state, BOOKS_DAY_MAX);
    images.months->months[0].state = (uint8_t)next_random(&state);
}

static bool through_kit(const call_request *call, const sending *send, delivered *seen) {
    if (ask_close_ask_bench_send(call, send->scene.tail, send->scene.tail_bytes) != EVTEST_OK) return false;
    seen->count = ask_close_ask_bench_outputs();
    if (seen->count > 0u) require(ask_close_ask_bench_output(0, &seen->kind, &seen->payload, &seen->bytes));
    return true;
}

static bool deliver(const call_request *call, const sending *send, delivered *seen) {
    memset(seen, 0, sizeof *seen);
    if (send->through_kit) return through_kit(call, send, seen);
    ask_close_ask_bench_direct(&send->scene, call, &captured);
    require(captured.commits == captured.reserves);
    seen->count = captured.commits;
    seen->kind = captured.reserved_kind;
    seen->payload = captured.bytes;
    seen->bytes = captured.reserved_bytes;
    return true;
}

static void check_record(const delivered *seen, const call_request *call) {
    const ev_entry *entry = evcat_entry(&books_catalog, seen->kind);
    require(seen->count == 1u && entry != NULL);
    require(evcat_layout(entry, seen->payload, seen->bytes) == EVCAT_VALID);
    require(evcat_values(entry, seen->payload, seen->bytes) == EVCAT_VALID);
    require(memcmp(seen->payload, call, sizeof *call) == 0);
}

static void check_broken(const delivered *seen, uint16_t tool) {
    books_answered answered;
    size_t length = strlen(close_failure);
    require(seen->kind == ask_bench_answer_kind(tool) && seen->bytes == sizeof(books_answered) + length);
    memcpy(&answered, seen->payload, sizeof answered);
    require(answered.outcome == BOOKS_OUTCOME_BROKEN && answered.text_bytes == length);
    require(memcmp(seen->payload + sizeof(books_answered), close_failure, length) == 0);
}

static bool spoil_call(const uint8_t *data, call_request *call, sending *send) {
    uint8_t mode = (uint8_t)((data[0] >> 1) & 7u);
    if (mode == 1u) call->args_bytes = (data[SPOIL_AT] & 1u) != 0u ? call->args_bytes + 1u : call->args_bytes - 1u;
    if (mode == 2u) send->scene.reads = (uint8_t)(data[SPOIL_AT] % ASK_BENCH_READS);
    if (mode == 3u) send->scene.scratch_bytes = data[SPOIL_AT] % 2u == 0u ? 0u : sizeof(ask_close_scratch) - 1u;
    return mode >= 1u && mode <= 3u;
}

static void run_structured(const uint8_t *data, bool kit) {
    static model_call call;
    call_request prefix;
    delivered seen;
    bool broken = false;
    sending send = {.scene = {.tail = (const unsigned char *)json, .scratch_bytes = sizeof(ask_close_scratch),
                              .time_us = ASK_BENCH_TIME_US, .reads = ASK_BENCH_READS},
                    .through_kit = kit};
    ask_close_model_choose(&call, data[1], data + SELECTORS_AT);
    send.scene.tail_bytes = ask_close_model_json(&call, json, sizeof json);
    prefix = ask_close_ask_bench_call(call.tool, send.scene.tail_bytes);
    if (!kit) broken = spoil_call(data, &prefix, &send);
    if (!deliver(&prefix, &send, &seen)) return;
    check_record(&seen, &prefix);
    if (broken) {
        check_broken(&seen, call.tool);
        return;
    }
    ask_close_model_expect_of(&call, &prefix, &want);
    require(seen.kind == want.kind && seen.bytes == want.bytes && memcmp(seen.payload, want.payload, want.bytes) == 0);
}

static bool envelope_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    return call->address.system >= 1u && call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1u &&
           call->address.slot <= CALL_SLOT_MAX;
}

static call_request raw_call(const uint8_t *data, uint32_t tail_bytes) {
    call_request call = ask_close_ask_bench_call((uint16_t)(data[1] % (BOOKS_TOOLS + 2u)), tail_bytes);
    if ((data[0] & 4u) != 0u) memcpy(&call, data + 16, 16);
    if ((data[0] & 8u) != 0u) call.args_bytes = (uint32_t)(data[2] | (data[3] << 8));
    return call;
}

static void raw_tail(const uint8_t *data, size_t size, sending *send) {
    static model_call call;
    if ((data[0] & 2u) == 0u) {
        send->scene.tail = data + HEADER_BYTES;
        send->scene.tail_bytes = (uint32_t)(size - HEADER_BYTES < RAW_CAP ? size - HEADER_BYTES : RAW_CAP);
        return;
    }
    ask_close_model_choose(&call, data[1], data + SELECTORS_AT);
    send->scene.tail = (const unsigned char *)json;
    send->scene.tail_bytes = ask_close_model_json(&call, json, sizeof json);
}

static void run_raw(const uint8_t *data, size_t size, bool kit) {
    delivered seen;
    sending send = {.scene = {.scratch_bytes = sizeof(ask_close_scratch), .time_us = ASK_BENCH_TIME_US,
                              .reads = ASK_BENCH_READS},
                    .through_kit = kit};
    call_request call;
    raw_tail(data, size, &send);
    call = raw_call(data, send.scene.tail_bytes);
    if ((data[0] & 0x20u) != 0u) memcpy(&send.scene.time_us, data + SEED_AT, sizeof send.scene.time_us);
    if (!kit) spoil_stored(data);
    if (!deliver(&call, &send, &seen)) return;
    if (!envelope_holds(&call) || call.ticket.tool < ASK_CLOSE_FIRST_TOOL || call.ticket.tool > ASK_CLOSE_LAST_TOOL) {
        require(seen.count == 0u);
        return;
    }
    check_record(&seen, &call);
    if (call.args_bytes != send.scene.tail_bytes) check_broken(&seen, call.ticket.tool);
}

static uint8_t padded[HEADER_BYTES];

static void run_one(const uint8_t *data, size_t size) {
    bool kit = (data[0] & 0xF0u) == 0x50u && (data[SPOIL_AT + 4] & 7u) == 0u;
    if ((data[0] & 1u) != 0u) run_structured(data, kit);
    else run_raw(data, size, kit);
    restore_state();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!seeded) {
        require(ask_close_ask_bench_seeded());
        keep_state();
        seeded = true;
    }
    if (size >= HEADER_BYTES) {
        run_one(data, size);
        return 0;
    }
    memset(padded, 0, sizeof padded);
    if (size > 0u) memcpy(padded, data, size);
    run_one(padded, HEADER_BYTES);
    return 0;
}

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/tests/chain.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    OP_HEAD_BYTES = 3,
    PAYLOAD_CAP = 64,
    OPS_PER_RUN = 12,
    OP_OPEN = 0,
    OP_PRESET,
    OP_FOLD,
    OP_DELIVER,
    OP_STEP,
    OP_FOLD_OUTPUTS,
    OP_REFOLD,
    OP_START,
    OP_FOLD_DELIVERY,
    OP_COUNT,
    FUZZ_PARTS = CHAIN_ALL | CHAIN_WAKE,
    SMALL_JOURNAL_BYTES = CHAIN_STEP_BYTES + 96
};

typedef struct fuzz_op {
    uint8_t code;
    uint8_t flags;
    uint32_t len;
    const unsigned char *payload;
} fuzz_op;

static evtest_kit fuzz_kit;
static bool fuzz_open;
static bool fuzz_spoiled;
static chain_window fuzz_window;
static _Alignas(8) unsigned char fuzz_small_journal[SMALL_JOURNAL_BYTES];
static _Alignas(8) unsigned char fuzz_payload[PAYLOAD_CAP];
static _Alignas(8) unsigned char fuzz_delivered_payload[PAYLOAD_CAP];
static evtest_event fuzz_delivered;
static const unsigned char fuzz_blob[CHAIN_BLOB_BYTES] = {9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 1, 2, 3, 4, 5, 6};
static const uint16_t fuzz_kinds[] = {CHAIN_GO,  CHAIN_PING, CHAIN_HOP1,           CHAIN_HOP2,      CHAIN_HOP3,
                                      CHAIN_LOOK, CHAIN_SEEN, EV_KIND_STEP_REFUSED, EV_KIND_STARTED, EV_NO_KIND};
static const char *const fuzz_modules[] = {"chain.left", "chain.right", "chain.relay", "chain.eye", "chain.wake"};
static const char *const fuzz_selectors[] = {"chain.log", "chain.tally", "chain.missing"};
static const int64_t fuzz_times[] = {0, CHAIN_TIME, INT64_MIN, -1, INT64_MAX};
static const uint32_t fuzz_selector_bytes[] = {sizeof(chain_log), sizeof(chain_tally), 8};

static void require(bool holds) {
    if (!holds) abort();
}

static evtest_kit_config journal_choice(uint8_t flags) {
    evtest_kit_config extra = chain_extra();
    uint32_t choice = flags % 3u;
    if (choice == 1) {
        extra.journal = fuzz_small_journal;
        extra.journal_bytes = sizeof fuzz_small_journal;
    }
    if (choice == 2) {
        extra.journal = NULL;
        extra.journal_bytes = 0;
    }
    return extra;
}

static evtest_rc run_open(uint8_t flags) {
    evtest_config config = chain_config(fuzz_modules[(flags >> 2) % 5u], FUZZ_PARTS);
    evtest_kit_config extra = journal_choice(flags);
    evtest_rc result;
    fuzz_window = (chain_window){.blob = fuzz_blob, .blob_bytes = CHAIN_BLOB_BYTES - ((flags >> 5) & 1u)};
    extra.blobs = (flags & 0x40u) != 0 ? chain_blob : NULL;
    extra.blob_context = &fuzz_window;
    result = evtest_kit_open(&fuzz_kit, &config, &extra, NULL);
    require(result == EVTEST_OK && chain_twin_open(FUZZ_PARTS));
    fuzz_open = true;
    fuzz_spoiled = false;
    return result;
}

static evtest_event event_of(const fuzz_op *command) {
    evtest_event event = {.kind = fuzz_kinds[command->flags % (sizeof fuzz_kinds / sizeof fuzz_kinds[0])],
                          .len = command->len, .payload = command->len == 0 ? NULL : fuzz_payload,
                          .time_us = fuzz_times[(command->flags >> 4) % (sizeof fuzz_times / sizeof fuzz_times[0])],
                          .stored = (command->flags & 0x80u) != 0};
    return event;
}

static evtest_rc run_preset(const fuzz_op *command) {
    uint32_t choice = command->flags % 3u;
    uint32_t len = (command->flags & 0x08u) != 0 ? command->len : fuzz_selector_bytes[choice];
    static _Alignas(8) unsigned char bytes[sizeof(chain_log)];
    memset(bytes, 0, sizeof bytes);
    memcpy(bytes, fuzz_payload, command->len);
    return evtest_kit_preset(&fuzz_kit, fuzz_selectors[choice], bytes, len);
}

static evtest_rc run_deliver(const evtest_event *event) {
    evtest_rc result = evtest_kit_deliver(&fuzz_kit, event);
    if (result != EVTEST_OK) return result;
    fuzz_delivered = *event;
    memcpy(fuzz_delivered_payload, fuzz_payload, sizeof fuzz_delivered_payload);
    fuzz_delivered.payload = event->len == 0 ? NULL : fuzz_delivered_payload;
    return result;
}

static evtest_rc run_fold_delivery(const fuzz_op *command, const evtest_event *event) {
    evtest_rc result = evtest_kit_fold_delivery(&fuzz_kit, (command->flags & 0x08u) != 0 ? event : &fuzz_delivered);
    require(result == EVTEST_OK || result == EVTEST_ARG || result == EVTEST_MEMORY);
    return result;
}

static evtest_rc run_start(const fuzz_op *command, const evtest_event *event) {
    uint64_t starts = command->len == 0 ? 0 : (uint64_t)fuzz_payload[0] % 16u;
    evtest_rc result = evtest_kit_start(&fuzz_kit, starts, event->time_us);
    require(result == EVTEST_OK || result == EVTEST_ARG || result == EVTEST_MEMORY || result == EVTEST_REFUSED);
    if (starts == 0) require(result == EVTEST_ARG);
    return result;
}

static evtest_rc run_op(const fuzz_op *command) {
    evtest_event event = event_of(command);
    switch (command->code) {
    case OP_OPEN:
        return run_open(command->flags);
    case OP_PRESET:
        return run_preset(command);
    case OP_FOLD:
        return evtest_kit_fold(&fuzz_kit, &event);
    case OP_DELIVER:
        return run_deliver(&event);
    case OP_STEP:
        return evtest_kit_step(&fuzz_kit, &event);
    case OP_FOLD_OUTPUTS:
        return evtest_kit_fold_outputs(&fuzz_kit);
    case OP_START:
        return run_start(command, &event);
    case OP_FOLD_DELIVERY:
        return run_fold_delivery(command, &event);
    default:
        return evtest_kit_refold(&fuzz_kit);
    }
}

static void check_result(const fuzz_op *command, evtest_rc result) {
    require((uint32_t)result <= (uint32_t)EVTEST_OUTPUT && result != EVTEST_OUTPUT);
    require(command->code == OP_OPEN || result != EVTEST_WIRING);
    if (!fuzz_open) require(result == EVTEST_ARG);
    if (command->code != OP_OPEN && fuzz_spoiled) require(result == EVTEST_ARG && evtest_kit_spoiled(&fuzz_kit));
}

static void check_after(const fuzz_op *command, evtest_rc result) {
    check_result(command, result);
    if (evtest_kit_spoiled(&fuzz_kit)) fuzz_spoiled = true;
    if (!fuzz_open || fuzz_spoiled) return;
    require(fuzz_kit.extra.journal != NULL || fuzz_kit.journal_used == 0);
    require(chain_twin_fold_journal(fuzz_kit.extra.journal, fuzz_kit.journal_used));
    require(chain_twin_same(&fuzz_kit.bench));
}

static size_t read_op(const uint8_t *data, size_t size, fuzz_op *command) {
    size_t left;
    command->code = (uint8_t)(data[0] % OP_COUNT);
    command->flags = data[1];
    left = size - OP_HEAD_BYTES;
    command->len = data[2] % (PAYLOAD_CAP + 1u);
    if (command->len > left) command->len = (uint32_t)left;
    memset(fuzz_payload, 0, sizeof fuzz_payload);
    memcpy(fuzz_payload, data + OP_HEAD_BYTES, command->len);
    return OP_HEAD_BYTES + command->len;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t offset = 0;
    uint32_t ops = 0;
    fuzz_open = false;
    fuzz_spoiled = false;
    memset(&fuzz_kit, 0, sizeof fuzz_kit);
    memset(&fuzz_delivered, 0, sizeof fuzz_delivered);
    while (size - offset >= OP_HEAD_BYTES && ops < OPS_PER_RUN) {
        fuzz_op command;
        offset += read_op(data + offset, size - offset, &command);
        check_after(&command, run_op(&command));
        ops++;
    }
    return 0;
}

#include <stdio.h>
#include <string.h>

#include "systems/venue/feedback/feedback_ask/tests/feedback_ask_bench.h"

enum { SEED_BYTES = 512, RING = 32, CONTROL_BELOW = 0x20 };

static _Alignas(8) unsigned char seed_bytes[SEED_BYTES];
static char ring[RING][ASK_BENCH_JOIN_BYTES];
static unsigned ring_next;

evtest_rc feedback_ask_bench_fold(uint16_t kind, const void *bytes, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes,
                          .time_us = (int64_t)(ASK_BENCH_NOW - 3600) * 1000000, .stored = true};
    return evtest_kit_fold(feedback_ask_bench_kit(), &event);
}

uint32_t ask_bench_seed(uint32_t author, uint8_t kind, const char *title) {
    uint32_t request = requests_count(ask_bench_book_state()) + 1u;
    size_t length = strlen(title);
    feedback_opened opened = {.request = request, .author = author, .kind = kind, .title_bytes = (uint16_t)length};
    if (length > FEEDBACK_TITLE_MAX) return 0u;
    memcpy(seed_bytes, &opened, sizeof opened);
    memcpy(seed_bytes + sizeof opened, title, length);
    return feedback_ask_bench_fold(FEEDBACK_OPENED, seed_bytes, (uint32_t)(sizeof opened + length)) == EVTEST_OK ? request : 0u;
}

uint32_t ask_bench_seed_many(uint32_t count, uint32_t author, uint8_t kind) {
    uint32_t last = 0;
    for (uint32_t index = 0; index < count; index++) {
        last = ask_bench_seed(author, kind, "Seeded request");
        if (last == 0u) return 0u;
    }
    return last;
}

bool ask_bench_seed_comments(uint32_t request, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        feedback_commented commented = {.comment = ask_bench_book_state()->n_comments + 1u, .request = request,
                                        .author = ASK_BENCH_TEO, .text_bytes = 2};
        memcpy(seed_bytes, &commented, sizeof commented);
        memcpy(seed_bytes + sizeof commented, "ok", 2);
        if (feedback_ask_bench_fold(FEEDBACK_COMMENTED, seed_bytes, sizeof commented + 2u) != EVTEST_OK) return false;
    }
    return true;
}

bool ask_bench_seed_status(uint32_t request, uint8_t status, uint32_t duplicate_of) {
    const requests_entry *entry = requests_get(ask_bench_book_state(), request);
    feedback_status_set changed = {.request = request, .changer = ASK_BENCH_TEO, .duplicate_of = duplicate_of,
                                   .status = status, .from_status = entry == NULL ? 1u : entry->status};
    return feedback_ask_bench_fold(FEEDBACK_STATUS_SET, &changed, sizeof changed) == EVTEST_OK;
}

bool ask_bench_one_request(void) {
    return ask_bench_reset() && ask_bench_seed(ASK_BENCH_MIRA, FEEDBACK_KIND_FEATURE, "Export sales by weekday") == 1u;
}

static char *ring_slot(void) {
    char *slot = ring[ring_next % RING];
    ring_next++;
    slot[0] = '\0';
    return slot;
}

const char *ask_bench_repeat(const char *unit, size_t times) {
    char *slot = ring_slot();
    size_t length = strlen(unit);
    size_t used = 0;
    for (size_t index = 0; index < times && used + length < ASK_BENCH_JOIN_BYTES; index++) {
        memcpy(slot + used, unit, length);
        used += length;
    }
    slot[used] = '\0';
    return slot;
}

const char *ask_bench_join(const char *first, const char *second) {
    char *slot = ring_slot();
    (void)snprintf(slot, ASK_BENCH_JOIN_BYTES, "%s%s", first, second);
    return slot;
}

static size_t put_escaped(char *slot, size_t used, unsigned char byte) {
    if (byte < CONTROL_BELOW) return used + (size_t)snprintf(slot + used, 8, "\\u%04x", byte);
    if (byte == '"' || byte == '\\') slot[used++] = '\\';
    slot[used++] = (char)byte;
    return used;
}

const char *ask_bench_quoted(const char *raw) {
    char *slot = ring_slot();
    size_t used = 0;
    slot[used++] = '"';
    for (size_t index = 0; raw[index] != '\0' && used + 8u < ASK_BENCH_JOIN_BYTES; index++) {
        used = put_escaped(slot, used, (unsigned char)raw[index]);
    }
    slot[used++] = '"';
    slot[used] = '\0';
    return slot;
}

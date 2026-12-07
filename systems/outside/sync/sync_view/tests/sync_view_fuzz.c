#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/outside/sync/sync_view/tests/sync_view_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 128, ADAPTER_BASE = 8, VENUE_BASE = 40, KIT_BYTE = 0x5a, KIT_MASK = 0x0f, MONEY_BASE = 72 };

static const int64_t times[] = {0, 1, -1, INT64_MIN, INT64_MAX, 1796500800, 1783189800, 1774745999, 1774746000, 1792889999,
                                1792890000, 7258111199LL, 7258111200LL, 7258118399LL, 253402300799LL, 4102444800LL};
static const uint32_t skips[] = {0, 1, 65535, 65536, UINT32_MAX};

static void require(bool holds) {
    if (!holds) abort();
}

static void stage_adapter(outside_status_adapter *adapter, const uint8_t *chunk) {
    adapter->last_ok_s = times[chunk[0] % (sizeof times / sizeof times[0])];
    adapter->last_failure_s = times[chunk[1] % (sizeof times / sizeof times[0])];
    adapter->last_outcome = chunk[2];
    adapter->call = chunk[3] % 3u;
    adapter->skipped = skips[chunk[4] % (sizeof skips / sizeof skips[0])];
}

static void stage_entries(outside_venue_venue *venue, const uint8_t *data) {
    for (uint32_t index = 0; index < 8u; index++) {
        outside_venue_entry *entry = &venue->reservations.entries[index];
        const uint8_t *chunk = data + index * 4u;
        entry->state = chunk[0] % 5u;
        entry->request.resv[0] = chunk[1] % 3u;
        entry->request.change = chunk[2] % 6u;
        entry->request.fields = chunk[3] % 3u;
    }
}

static void stage_money(outside_money_money *money, const uint8_t *data) {
    for (uint32_t index = 0; index < 8u; index++) {
        money->pos.changes[index].change = data[index * 2u] % 3u;
        money->pos.changes[index].state = data[index * 2u + 1u] % 4u;
    }
    for (uint32_t index = 0; index < 4u; index++) {
        money->pos.groups[index].group = data[16u + index * 3u] % 3u;
        money->pos.categories[index].change = data[17u + index * 3u] % 3u;
        money->pos.categories[index].state = data[18u + index * 3u] % 4u;
    }
}

static void stage(const uint8_t *data) {
    for (uint32_t index = 0; index < SYNC_VIEW_ADAPTERS; index++) {
        stage_adapter(&view_bench_status()->adapters[index], data + ADAPTER_BASE + index * 8u);
    }
    stage_entries(view_bench_venue(), data + VENUE_BASE);
    stage_money(view_bench_money(), data + MONEY_BASE);
}

static void start_case(model_case *current, const uint8_t *data, size_t size) {
    size_t rest = size - HEADER_BYTES;
    memset(current, 0, sizeof *current);
    current->answered = view_bench_answered(data[0] % 4u, (data[3] & 8u) != 0u ? data[1] : data[1] % 4u,
                                            (data[3] & 16u) != 0u ? data[2] : data[2] % 20u);
    current->tail_bytes = (uint32_t)(rest < MODEL_TAIL_CAP ? rest : MODEL_TAIL_CAP);
    memcpy(current->tail, data + HEADER_BYTES, current->tail_bytes);
    current->agree = (data[3] & 1u) == 0u;
    current->answered.text_bytes = current->agree ? (uint16_t)current->tail_bytes : (uint16_t)(data[4] | (data[5] << 8));
    if (current->answered.text_bytes == current->tail_bytes) current->agree = true;
}

static bool reply_agrees(const model_case *current, const unsigned char *payload, uint32_t bytes) {
    static model expected;
    view_bench_reply reply = {0};
    sync_view_model_reply(&expected, current);
    reply.is_error = expected.is_error;
    return sync_view_bench_payload_sized(payload, bytes, &reply, (core_str_t){.ptr = expected.text, .len = expected.used});
}

static void check_direct(const model_case *current) {
    static view_bench_book book;
    sync_view_bench_direct(&current->answered, (const char *)current->tail, current->tail_bytes, &book);
    require(book.reserves == 1u && book.commits == 1u && book.reserved_kind == SYNC_CALL_REPLY);
    require(reply_agrees(current, book.bytes, book.reserved_bytes));
}

static void check_kit(const model_case *current) {
    ev_head head;
    const unsigned char *payload = NULL;
    require(view_bench_publish_status() == EVTEST_OK);
    require(view_bench_publish_venue() == EVTEST_OK);
    require(view_bench_publish_money() == EVTEST_OK);
    require(sync_view_bench_deliver_bytes(&current->answered, current->tail, current->tail_bytes) == EVTEST_OK);
    require(evtest_output_count(sync_view_bench_get()) == 1u);
    require(evtest_output(sync_view_bench_get(), 0, &head, &payload) && head.kind == SYNC_CALL_REPLY);
    require(reply_agrees(current, payload, head.len));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static model_case current;
    static uint8_t padded[HEADER_BYTES + MODEL_TAIL_CAP];
    size_t used = size < sizeof padded ? size : sizeof padded;
    memset(padded, 0, sizeof padded);
    memcpy(padded, data, used);
    start_case(&current, padded, used < HEADER_BYTES ? HEADER_BYTES : used);
    stage(padded);
    check_direct(&current);
    if (current.agree && current.tail_bytes <= SYNC_ANSWERED_TEXT_MAX && padded[6] == KIT_BYTE && (padded[7] & KIT_MASK) == 0u) {
        require(sync_view_bench_open());
        stage(padded);
        check_kit(&current);
    }
    return 0;
}

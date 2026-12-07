#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/venue/feedback/feedback_ask/tests/feedback_ask_bench.h"
#include "systems/venue/feedback/feedback_ask/tests/feedback_ask_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 48, RAW_CAP = 700, STORED_MAX = 12, RECORD_BYTES = 512, TEXT_MAX = 24 };

static const int64_t extremes[] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, 1795946400000000, INT64_MAX - 1, INT64_MAX};
static const uint32_t extreme_ids[] = {0, 1, 2, 3, 1024, 1025, 4096, 4097, UINT32_MAX - 1, UINT32_MAX};
static const char internal_failure[] = "the requests are not available";

typedef struct delivered {
    uint32_t count;
    uint16_t kind;
    uint16_t reserved;
    const unsigned char *payload;
    uint32_t bytes;
    uint32_t spare;
} delivered;

typedef struct sending {
    const unsigned char *tail;
    uint32_t bytes;
    uint32_t spare;
} sending;

typedef struct scene_state {
    uint64_t random;
    bool through_kit;
    uint8_t reserved[7];
} scene_state;

static char json[MODEL_JSON_CAP];
static ask_bench_book direct_book;
static requests_state local;
static model_expect want;
static _Alignas(8) unsigned char record[RECORD_BYTES];

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t next_random(uint64_t *state) {
    uint64_t mixed = (*state += 0x9E3779B97F4A7C15u);
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9u;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBu;
    return mixed ^ (mixed >> 31);
}

static uint64_t pick_of(uint64_t *state, uint64_t count) {
    return next_random(state) % count;
}

static uint32_t some_id(uint64_t *state, uint32_t next) {
    if (pick_of(state, 3) == 0u) return next;
    return extreme_ids[pick_of(state, sizeof extreme_ids / sizeof extreme_ids[0])];
}

static const ev_fold *fold_of(uint16_t kind) {
    const ev_selector *book = &requests_module.selectors[0];
    for (uint16_t index = 0; index < book->fold_count; index++) {
        if (book->folds[index].kind == kind) return &book->folds[index];
    }
    return NULL;
}

static void fold_both(scene_state *scene, uint16_t kind, uint32_t length) {
    int64_t time_us = extremes[pick_of(&scene->random, sizeof extremes / sizeof extremes[0])];
    ev_head head = {.len = length, .kind = kind, .seq = 7, .time_us = time_us};
    const ev_fold *fold = fold_of(kind);
    evtest_event event = {.kind = kind, .len = length, .payload = record, .time_us = time_us, .stored = true};
    require(fold != NULL);
    fold->fold(&local.book, &head, record);
    if (scene->through_kit) require(evtest_kit_fold(feedback_ask_bench_kit(), &event) == EVTEST_OK);
}

static uint32_t put_text(uint64_t *state, uint32_t offset, uint16_t *declared) {
    uint32_t length = (uint32_t)pick_of(state, TEXT_MAX);
    for (uint32_t index = 0; index < length; index++) record[offset + index] = (unsigned char)('a' + index % 26u);
    *declared = (uint16_t)length;
    return length;
}

static void fold_opened(scene_state *scene) {
    feedback_opened opened = {.author = some_id(&scene->random, 1), .kind = (uint8_t)next_random(&scene->random)};
    uint32_t length = 0;
    opened.request = some_id(&scene->random, local.book.n_requests + 1u);
    opened.missing = (uint8_t)pick_of(&scene->random, 4);
    length = put_text(&scene->random, sizeof opened, &opened.title_bytes);
    memcpy(record, &opened, sizeof opened);
    fold_both(scene, FEEDBACK_OPENED, (uint32_t)sizeof opened + length);
}

static void fold_commented(scene_state *scene) {
    feedback_commented commented = {.author = some_id(&scene->random, 2)};
    uint32_t length = 0;
    commented.comment = some_id(&scene->random, local.book.n_comments + 1u);
    commented.request = some_id(&scene->random, 1);
    length = put_text(&scene->random, sizeof commented, &commented.text_bytes);
    memcpy(record, &commented, sizeof commented);
    fold_both(scene, FEEDBACK_COMMENTED, (uint32_t)sizeof commented + length);
}

static void fold_status(scene_state *scene) {
    feedback_status_set changed = {.request = some_id(&scene->random, 1), .changer = some_id(&scene->random, 2)};
    changed.duplicate_of = some_id(&scene->random, 0);
    changed.status = (uint8_t)(pick_of(&scene->random, 2) == 0u ? next_random(&scene->random)
                                                                 : 1u + pick_of(&scene->random, 8));
    changed.from_status = (uint8_t)next_random(&scene->random);
    memcpy(record, &changed, sizeof changed);
    fold_both(scene, FEEDBACK_STATUS_SET, sizeof changed);
}

static void fold_edited(scene_state *scene) {
    feedback_edited edited = {.request = some_id(&scene->random, 1), .editor = some_id(&scene->random, 1)};
    uint32_t length = 0;
    edited.edits = (uint8_t)next_random(&scene->random);
    length = put_text(&scene->random, sizeof edited, &edited.body_bytes);
    memcpy(record, &edited, sizeof edited);
    fold_both(scene, FEEDBACK_EDITED, (uint32_t)sizeof edited + length);
}

static void fold_rejected(scene_state *scene) {
    feedback_rejected rejected = {.subject = some_id(&scene->random, 1)};
    rejected.command = (uint8_t)next_random(&scene->random);
    rejected.reason = (uint8_t)next_random(&scene->random);
    memcpy(record, &rejected, sizeof rejected);
    fold_both(scene, FEEDBACK_REJECTED, sizeof rejected);
}

static void preset_extremes(scene_state *scene) {
    local.book.n_requests = some_id(&scene->random, FEEDBACK_CAP);
    local.book.n_comments = some_id(&scene->random, FEEDBACK_COMMENTS_CAP);
    for (uint32_t index = 0; index < 32u; index++) {
        requests_entry *entry = &local.book.request[pick_of(&scene->random, FEEDBACK_CAP)];
        entry->status = (uint8_t)next_random(&scene->random);
        entry->kind = (uint8_t)pick_of(&scene->random, 4);
        entry->author = some_id(&scene->random, 1);
        local.book.comment[pick_of(&scene->random, FEEDBACK_COMMENTS_CAP)].request = some_id(&scene->random, 1);
    }
    if (scene->through_kit) {
        require(evtest_kit_preset(feedback_ask_bench_kit(), "feedback.book", &local.book, sizeof local.book) == EVTEST_OK);
    }
}

static bool kit_chosen(const uint8_t *data, size_t size) {
    uint32_t hash = 2166136261u;
    for (size_t index = 0; index < size; index++) hash = (hash ^ data[index]) * 16777619u;
    return (hash >> 28) == 0xFu;
}

static void prepare(const uint8_t *data, size_t size, scene_state *scene) {
    typedef void (*folder)(scene_state *scene);
    static const folder folders[] = {fold_opened, fold_opened, fold_commented, fold_status, fold_edited, fold_rejected};
    uint8_t stored = (uint8_t)(data[16] % (STORED_MAX + 1u));
    memcpy(&scene->random, data + 24, sizeof scene->random);
    scene->through_kit = kit_chosen(data, size);
    memset(&local, 0, sizeof local);
    if (scene->through_kit) require(ask_bench_reset());
    if ((data[17] & 7u) == 0u) preset_extremes(scene);
    for (uint8_t index = 0; index < stored; index++) folders[pick_of(&scene->random, 6)](scene);
    if (scene->through_kit) require(memcmp(ask_bench_book_state(), &local.book, sizeof local.book) == 0);
}

static bool through_kit(const call_request *call, const sending *send, delivered *seen) {
    if (feedback_ask_bench_send(call, send->tail, send->bytes, (call->ticket.conn & 1u) != 0u) != EVTEST_OK) return false;
    seen->count = feedback_ask_bench_outputs();
    seen->kind = feedback_ask_bench_output_kind(0);
    if (seen->count > 0u) require(feedback_ask_bench_output_payload(0, &seen->payload, &seen->bytes));
    return true;
}

static void directly(const call_request *call, const sending *send, delivered *seen) {
    ask_bench_scene scene = {.tail = send->tail, .tail_bytes = send->bytes, .scratch_bytes = sizeof(feedback_ask_scratch),
                             .book = &local.book};
    direct_book.without_state = false;
    feedback_ask_bench_direct(&scene, call, &direct_book);
    require(direct_book.commits == direct_book.reserves);
    seen->count = direct_book.commits;
    seen->kind = direct_book.reserved_kind;
    seen->payload = direct_book.bytes;
    seen->bytes = direct_book.reserved_bytes;
}

static bool deliver(const scene_state *scene, const call_request *call, const sending *send, delivered *seen) {
    memset(seen, 0, sizeof *seen);
    if (scene->through_kit) return through_kit(call, send, seen);
    directly(call, send, seen);
    return true;
}

static void run_structured(const uint8_t *data, const scene_state *scene) {
    model_call call;
    call_request prefix;
    delivered seen;
    uint32_t length = 0;
    feedback_ask_model_choose(&call, data[1], data + 2);
    length = feedback_ask_model_json(&call, json, sizeof json);
    ask_bench_as(call.person);
    prefix = feedback_ask_bench_call(call.tool, length);
    prefix.ticket.conn ^= data[18];
    require(deliver(scene, &prefix, &(sending){.tail = (const unsigned char *)json, .bytes = length}, &seen));
    feedback_ask_model_expect_of(&call, &prefix, &local.book, &want);
    require(seen.count == 1u && seen.kind == want.kind);
    require(seen.bytes == want.bytes && memcmp(seen.payload, want.payload, want.bytes) == 0);
}

static bool envelope_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    return call->address.system >= 1u && call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1u &&
           call->address.slot <= CALL_SLOT_MAX;
}

static void check_broken(const delivered *seen) {
    feedback_answered answered;
    require(seen->kind == FEEDBACK_ANSWERED && seen->bytes == sizeof answered + strlen(internal_failure));
    memcpy(&answered, seen->payload, sizeof answered);
    require(answered.outcome == FEEDBACK_OUTCOME_REFUSED && answered.reason == 0u);
    require(memcmp(seen->payload + sizeof answered, internal_failure, strlen(internal_failure)) == 0);
}

static void run_raw(const uint8_t *data, size_t size, const scene_state *scene) {
    delivered seen;
    sending send = {.tail = data + HEADER_BYTES,
                    .bytes = (uint32_t)(size - HEADER_BYTES < RAW_CAP ? size - HEADER_BYTES : RAW_CAP)};
    call_request call = feedback_ask_bench_call((uint16_t)(data[1] % 10u), send.bytes);
    if ((data[0] & 4u) != 0u) memcpy(&call, data + 32, 16);
    if ((data[0] & 8u) != 0u) call.args_bytes = (uint32_t)(data[2] | (data[3] << 8));
    if (!deliver(scene, &call, &send, &seen)) return;
    if (!envelope_holds(&call)) {
        require(seen.count == 0u);
        return;
    }
    require(seen.count == 1u && seen.bytes >= sizeof call && memcmp(seen.payload, &call, sizeof call) == 0);
    if (call.ticket.tool >= FEEDBACK_TOOLS || call.args_bytes != send.bytes) check_broken(&seen);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    scene_state scene;
    if (size < HEADER_BYTES) return 0;
    prepare(data, size, &scene);
    if ((data[0] & 1u) != 0u) run_structured(data, &scene);
    else run_raw(data, size, &scene);
    return 0;
}

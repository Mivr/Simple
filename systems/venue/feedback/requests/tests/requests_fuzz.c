#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/venue/feedback/requests/tests/requests_direct.h"
#include "systems/venue/feedback/requests/tests/requests_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STORED_MAX = 12, OPS_MAX = 3 };

static requests_book book;
static model_state model;
static model_output expected;
static direct_sink sink;
static unsigned char sent[FUZZ_SENT_BYTES];
static reader input;

static void require(bool holds) {
    if (!holds) abort();
}

static const ev_entry *entry_of(uint16_t kind) {
    switch (kind) {
    case FEEDBACK_OPENED: return &feedback_opened_entry;
    case FEEDBACK_EDITED: return &feedback_edited_entry;
    case FEEDBACK_STATUS_SET: return &feedback_status_set_entry;
    case FEEDBACK_COMMENTED: return &feedback_commented_entry;
    case FEEDBACK_REJECTED: return &feedback_rejected_entry;
    case FEEDBACK_ANSWERED: return &feedback_answered_entry;
    default: return NULL;
    }
}

static uint32_t fixed_of(uint16_t kind) {
    switch (kind) {
    case FEEDBACK_OPENED: return sizeof(feedback_opened);
    case FEEDBACK_EDITED: return sizeof(feedback_edited);
    case FEEDBACK_STATUS_SET: return sizeof(feedback_status_set);
    case FEEDBACK_COMMENTED: return sizeof(feedback_commented);
    case FEEDBACK_REJECTED: return sizeof(feedback_rejected);
    default: return 0;
    }
}

static void fold_both(uint16_t kind, const unsigned char *bytes, uint32_t length, int64_t time_us) {
    uint32_t fixed = fixed_of(kind);
    direct_call call = {.kind = kind, .payload = bytes, .payload_bytes = length, .time_us = time_us};
    model_input record = {.kind = kind, .fixed = bytes, .fixed_bytes = fixed, .tail = bytes + fixed,
                          .tail_bytes = length - fixed, .time_us = time_us};
    if (fixed == 0 || length < fixed) return;
    requests_direct_fold(&book, &call);
    requests_model_fold(&model, &record);
}

static void check_record(uint32_t index) {
    const ev_entry *entry = entry_of(sink.kinds[index]);
    require(entry != NULL);
    require(evcat_layout(entry, sink.bytes[index], sink.lengths[index]) == EVCAT_VALID);
    require(evcat_values(entry, sink.bytes[index], sink.lengths[index]) == EVCAT_VALID);
}

static void compare_and_fold(int64_t time_us) {
    require(sink.commits == expected.count && sink.reserves == expected.count);
    for (uint32_t index = 0; index < expected.count; index++) {
        require(sink.kinds[index] == expected.record[index].kind && sink.lengths[index] == expected.record[index].length);
        require(memcmp(sink.bytes[index], expected.record[index].bytes, sink.lengths[index]) == 0);
        check_record(index);
    }
    for (uint32_t index = 0; index < expected.count; index++) {
        fold_both(expected.record[index].kind, expected.record[index].bytes, expected.record[index].length, time_us);
    }
}

static void run_operation(const fuzz_message *message) {
    direct_call call = {.kind = message->kind, .payload = message->fixed, .payload_bytes = message->fixed_bytes,
                        .tail = message->tail, .tail_bytes = message->tail_bytes, .book = &book,
                        .time_us = message->time_us};
    model_input want = {.kind = message->kind, .fixed = message->fixed, .fixed_bytes = message->fixed_bytes,
                        .tail = message->tail, .tail_bytes = message->tail_bytes, .time_us = message->time_us};
    requests_direct_run(&call, &sink);
    requests_model_run(&model, &want, &expected);
    compare_and_fold(message->time_us);
}

static void stored_record(void) {
    fuzz_message message;
    fuzz_stored(&input, &model, sent, &message);
    fold_both(message.kind, sent, message.fixed_bytes + message.tail_bytes, message.time_us);
}

static void operation(void) {
    fuzz_message message;
    fuzz_request(&input, &model, sent, &message);
    run_operation(&message);
}

static void prelude(void) {
    uint32_t counts[3];
    uint64_t pools[2];
    fuzz_prelude(&input, counts, pools);
    memset(&book, 0, sizeof book);
    book.n_requests = counts[0];
    book.n_comments = counts[1];
    book.n_changes = counts[2];
    book.body_used = (uint32_t)pools[0];
    book.comment_used = (uint32_t)pools[1];
    requests_model_reset(&model, counts, pools);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t stored;
    uint32_t operations;
    input = (reader){data, size, 0, (uint32_t)size * 2654435761u};
    for (size_t place = 0; place < size && place < 32u; place++) input.mix = input.mix * 31u + data[place];
    prelude();
    stored = fuzz_byte(&input) % (STORED_MAX + 1u);
    operations = fuzz_byte(&input) % (OPS_MAX + 1u);
    for (uint32_t index = 0; index < stored; index++) stored_record();
    for (uint32_t index = 0; index < operations; index++) operation();
    require(requests_model_matches(&model, &book));
    return 0;
}

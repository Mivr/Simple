#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/caller/tests/caller_bench.h"
#include "lib/mod/caller/tests/caller_model.h"
#include "lib/view/caller/caller.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    EMAIL_BUFFER = 262,
    KNOWN_ROW = 0,
    GONE_ROW = 1,
    HEAD_BYTES = CALLER_KNOWN_BYTES,
    REOPEN_AT = CALLER_BENCH_JOURNAL_BYTES / 32,
    REFOLD_LIMIT = 262144
};

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t position;
} reader;

static caller_model model;
static caller_emails copy;
static bool opened;
static bool epoch_pure;
static uint64_t starts = 1;
static uint32_t unique_counter;

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t take_byte(reader *input) {
    if (input->position >= input->size) return 0;
    return input->data[input->position++];
}

static uint32_t take_value(reader *input, unsigned bytes) {
    uint32_t value = 0;
    for (unsigned index = 0; index < bytes; index++) value |= (uint32_t)take_byte(input) << (8u * index);
    return value;
}

static uint32_t pick_person(reader *input) {
    static const uint32_t edges[] = {0, 1, 2, 255, 256, 257, INT32_MAX, (uint32_t)INT32_MAX + 1u, UINT32_MAX - 1u,
                                     UINT32_MAX};
    uint8_t pick = take_byte(input);
    if (pick % 4u == 0u) return edges[(pick / 4u) % (sizeof edges / sizeof edges[0])];
    if (pick % 4u == 1u) return take_value(input, 4);
    if (pick % 4u == 2u) return 1u + take_byte(input) % 24u;
    return 1u + take_value(input, 2) % 320u;
}

static uint32_t pool_email(reader *input, unsigned char *email) {
    static const char *const names[] = {"ada@club.example", "ben@club.example", "cal@club.example", "dee@club.example",
                                        "Eve@Club.Example", "fay@club.example", "g@x", "h"};
    const char *name = names[take_byte(input) % (sizeof names / sizeof names[0])];
    uint32_t bytes = (uint32_t)strlen(name);
    uint8_t flips = take_byte(input);
    memcpy(email, name, bytes);
    for (uint32_t place = 0; place < bytes; place++) {
        if (((flips >> (place % 8u)) & 1u) != 0u && ((email[place] | 32u) >= 'a' && (email[place] | 32u) <= 'z')) {
            email[place] ^= 32u;
        }
    }
    return bytes;
}

static uint32_t edge_email(reader *input, unsigned char *email) {
    static const uint32_t lengths[] = {0, 1, 2, 63, 64, 65, 66, 253, 254, 255, 256, 262};
    static const unsigned char odd[] = {0x00, 0x40, 0x5B, 0x60, 0x7B, 0x80, 0xC1, 0xE1, 0xFF, 0x41, 0x61};
    uint32_t bytes = lengths[take_byte(input) % (sizeof lengths / sizeof lengths[0])];
    uint8_t seed = take_byte(input);
    for (uint32_t place = 0; place < bytes; place++) email[place] = (unsigned char)(seed + place * 7u);
    if (bytes > 0u && take_byte(input) % 2u == 0u) email[take_byte(input) % bytes] = odd[take_byte(input) % sizeof odd];
    return bytes;
}

static uint32_t any_email(reader *input, unsigned char *email) {
    uint32_t bytes = take_byte(input) % 70u;
    for (uint32_t place = 0; place < bytes; place++) email[place] = take_byte(input);
    return bytes;
}

static uint32_t unique_email(unsigned char *email) {
    char text[32];
    int written = snprintf(text, sizeof text, "u%u@club.example", (unsigned)unique_counter++);
    memcpy(email, text, (size_t)written);
    return (uint32_t)written;
}

static uint32_t build_email(reader *input, unsigned char *email) {
    uint8_t mode = take_byte(input) % 8u;
    if (mode < 3u) return pool_email(input, email);
    if (mode < 5u) return edge_email(input, email);
    if (mode == 5u) return any_email(input, email);
    return unique_email(email);
}

static void do_known(reader *input) {
    static caller_bench_record record;
    unsigned char email[EMAIL_BUFFER];
    uint32_t person = pick_person(input);
    uint32_t bytes = build_email(input, email);
    bool stored = (take_byte(input) & 1u) != 0u;
    bool reserved = take_byte(input) % 16u == 0u;
    evtest_rc expected = bytes <= CALLER_EMAIL_MAX && !reserved ? EVTEST_OK : EVTEST_INVALID;
    caller_bench_known_record(&record, person, email, bytes);
    if (reserved) record.bytes[14] = 1;
    require(caller_bench_fold(CALLER_BENCH_KNOWN, &record, stored) == expected);
    if (expected == EVTEST_OK) caller_model_known_plain(&model, person, email, bytes);
}

static void do_direct(reader *input) {
    static caller_bench_record record;
    unsigned char email[EMAIL_BUFFER];
    uint32_t person = pick_person(input);
    uint32_t available = build_email(input, email);
    uint16_t declared = take_byte(input) % 3u == 0u ? (uint16_t)take_value(input, 2) : (uint16_t)available;
    caller_bench_known_record(&record, person, email, available);
    memcpy(record.bytes + offsetof(caller_known, email_bytes), &declared, sizeof declared);
    caller_bench_fold_directly(KNOWN_ROW, &record, HEAD_BYTES + available);
    caller_model_known(&model, &(caller_model_fact){person, declared, available, email});
    epoch_pure = false;
}

static void do_gone(reader *input) {
    uint32_t person = pick_person(input);
    require(caller_bench_gone(person) == EVTEST_OK);
    caller_model_gone(&model, person);
}

static void do_start(void) {
    starts++;
    evtest_rc result = starts % 4u == 0u ? caller_bench_start(starts) : caller_bench_fold_started(starts);
    require(result == EVTEST_OK);
    caller_model_start(&model);
}

static void do_burst(reader *input) {
    unsigned char email[EMAIL_BUFFER];
    uint8_t size_pick = take_byte(input);
    uint32_t count = 1u + (size_pick % 8u == 0u ? take_byte(input) : size_pick % 16u);
    uint32_t first = take_value(input, 2) % 64u + 1u;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t bytes = unique_email(email);
        require(caller_bench_known_bytes(first + index, email, bytes) == EVTEST_OK);
        caller_model_known_plain(&model, first + index, email, bytes);
    }
}

static void one_operation(reader *input) {
    uint8_t pick = take_byte(input);
    if (pick < 90u) do_known(input);
    else if (pick < 140u) do_direct(input);
    else if (pick < 200u) do_gone(input);
    else if (pick < 212u) do_burst(input);
    else if (pick < 254u) do_known(input);
    else do_start();
}

static void check_entries(const caller_emails *state) {
    require(state->count <= CALLER_EMAILS_CAP);
    for (uint32_t first = 0; first < state->count; first++) {
        const caller_entry *entry = &state->entries[first];
        core_str_t email = {entry->email, entry->email_bytes};
        require(entry->person != 0u && entry->email_bytes >= 1u && entry->email_bytes <= CALLER_ENTRY_EMAIL_MAX);
        for (uint32_t second = first + 1u; second < state->count; second++) {
            core_str_t other = {state->entries[second].email, state->entries[second].email_bytes};
            require(state->entries[second].person != entry->person && !caller_email_equal(email, other));
        }
    }
    for (uint32_t place = state->count; place < CALLER_EMAILS_CAP; place++) {
        require(state->entries[place].person == 0u && state->entries[place].email_bytes == 0u);
    }
}

static void check_after_operation(void) {
    require(caller_model_matches(&model, caller_bench_emails()));
    require(caller_bench_guards_hold() && !evtest_kit_spoiled(caller_bench_kit()));
}

static void ensure_open(void) {
    if (opened && caller_bench_kit()->journal_used < REOPEN_AT) return;
    require(caller_bench_open());
    caller_model_start(&model);
    opened = true;
    epoch_pure = true;
}

static void check_refold(void) {
    if (!epoch_pure || caller_bench_kit()->journal_used > REFOLD_LIMIT) return;
    copy = *caller_bench_emails();
    require(evtest_kit_refold(caller_bench_kit()) == EVTEST_OK);
    require(memcmp(&copy, caller_bench_emails(), sizeof copy) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader input = {.data = data, .size = size, .position = 0};
    unsigned count;
    uint8_t flags;
    if (size < 4) return 0;
    ensure_open();
    do_start();
    flags = take_byte(&input);
    count = 1u + take_byte(&input) % 12u;
    for (unsigned index = 0; index < count; index++) {
        one_operation(&input);
        check_after_operation();
    }
    if (flags % 8u == 0u) check_entries(caller_bench_emails());
    if (flags % 16u == 1u) check_refold();
    return 0;
}

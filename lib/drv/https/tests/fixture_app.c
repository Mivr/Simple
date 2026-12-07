#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/https/tests/fixture.h"

fx_book fx_books[FX_SUBSYSTEMS];
fx_answer_seen fx_on_answer;

static const ev_entry *const book_entries[] = {&outcall_request_entry, &outcall_answered_entry, &io_blob_stored_entry};
static const ev_catalog *const book_libraries[] = {&outcall_library, &io_library};
static const ev_catalog first_catalog = {.name = "desk.first", .scope = 1, .entries = book_entries, .entry_count = 3,
                                         .libraries = book_libraries, .library_count = 2};
static const ev_catalog second_catalog = {.name = "desk.second", .scope = 2, .entries = book_entries, .entry_count = 3,
                                          .libraries = book_libraries, .library_count = 2};

static void fold_answered(void *state, const ev_head *head, const unsigned char *payload) {
    fx_book *book = state;
    book->answered++;
    book->last.len = head->len <= FX_PAYLOAD_BYTES ? head->len : FX_PAYLOAD_BYTES;
    memcpy(book->last.bytes, payload, book->last.len);
    if (fx_on_answer != NULL) fx_on_answer((uint8_t)(book - fx_books), payload, head->len);
}

static void fold_stored(void *state, const ev_head *head, const unsigned char *payload) {
    fx_book *book = state;
    (void)head;
    book->stored++;
    memcpy(&book->last_stored, payload, sizeof book->last_stored);
}

static const ev_fold first_folds[] = {
    {.kind = FIRST_ANSWERED, .least = OUTCALL_ANSWERED_BYTES, .entry = &outcall_answered_entry, .fold = fold_answered},
    {.kind = FIRST_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry, .fold = fold_stored},
};

static const ev_fold second_folds[] = {
    {.kind = SECOND_ANSWERED, .least = OUTCALL_ANSWERED_BYTES, .entry = &outcall_answered_entry, .fold = fold_answered},
    {.kind = SECOND_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry, .fold = fold_stored},
};

static const ev_selector first_selectors[] = {
    {.name = "first.book", .offset = 0, .bytes = sizeof(fx_book), .folds = first_folds, .fold_count = 2},
};

static const ev_selector second_selectors[] = {
    {.name = "second.book", .offset = 0, .bytes = sizeof(fx_book), .folds = second_folds, .fold_count = 2},
};

static const ev_module first_module = {.name = "first.keeper", .selectors = first_selectors, .selector_count = 1,
                                       .state_bytes = sizeof(fx_book)};
static const ev_module second_module = {.name = "second.keeper", .selectors = second_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(fx_book)};

static const ev_instance first_instances[] = {
    {.module = &first_module, .state = &fx_books[FIRST], .state_bytes = sizeof(fx_book)}};
static const ev_instance second_instances[] = {
    {.module = &second_module, .state = &fx_books[SECOND], .state_bytes = sizeof(fx_book)}};

static const ev_subsystem desk_subsystems[] = {
    {.name = "first", .catalog = &first_catalog, .instances = first_instances, .instance_count = 1},
    {.name = "second", .catalog = &second_catalog, .instances = second_instances, .instance_count = 1}};

static const ev_kind_ref desk_inputs[] = {
    {.kind = FIRST_ANSWERED, .entry = &outcall_answered_entry}, {.kind = FIRST_STORED, .entry = &io_blob_stored_entry},
    {.kind = SECOND_ANSWERED, .entry = &outcall_answered_entry}, {.kind = SECOND_STORED, .entry = &io_blob_stored_entry}};

static const ev_system desk_system = {.name = "desk", .subsystems = desk_subsystems, .subsystem_count = 2,
                                      .inputs = desk_inputs, .input_count = 4, .step_bytes = FX_STEP_BYTES,
                                      .inbox_bytes = FX_INBOX_BYTES, .inbox_inputs = FX_INBOX_INPUTS};

static const ev_system *const fx_systems[] = {&desk_system};

const ev_application https_fx_application = {.name = "https", .systems = fx_systems, .system_count = 1};

void fx_books_reset(void) {
    memset(fx_books, 0, sizeof fx_books);
}

const outcall_answered *https_fx_answer(uint8_t subsystem) {
    static outcall_answered fixed;
    memcpy(&fixed, fx_books[subsystem].last.bytes, sizeof fixed);
    return &fixed;
}

core_str_t fx_answer_tail(uint8_t subsystem) {
    const fx_payload *last = &fx_books[subsystem].last;
    if (last->len <= OUTCALL_ANSWERED_BYTES) return (core_str_t){NULL, 0};
    return (core_str_t){.ptr = (const char *)last->bytes + OUTCALL_ANSWERED_BYTES, .len = last->len - OUTCALL_ANSWERED_BYTES};
}

bool fx_answer_is(uint8_t subsystem, uint8_t outcome, uint8_t exchanged) {
    const outcall_answered *fixed = https_fx_answer(subsystem);
    return fx_books[subsystem].answered > 0 && fixed->outcome == outcome && fixed->exchanged == exchanged;
}

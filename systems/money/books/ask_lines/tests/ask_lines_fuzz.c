#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/money/books/ask_lines/tests/ask_lines_bench.h"
#include "systems/money/books/ask_lines/tests/ask_lines_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    HEADER_BYTES = 64,
    SELECTORS_AT = 2,
    SEED_AT = 51,
    COUNTS_AT = 59,
    RAW_CAP = 1200,
    STORED_ACCOUNTS = 4,
    STORED_STATEMENTS = 4,
    BROKEN_BYTES = sizeof(books_answered) + 33u
};

static const char internal_failure[] = "the bank books are not available.";

typedef struct delivered {
    uint32_t count;
    uint16_t kind;
    uint16_t reserved;
    const unsigned char *payload;
    uint32_t bytes;
    uint32_t spare;
} delivered;

typedef struct sending {
    bench_scene scene;
    bool through_kit;
    uint8_t reserved[7];
} sending;

typedef struct kept_state {
    books_bankbook_account_set accounts[STORED_ACCOUNTS];
    books_bankbook_statement_set statements[STORED_STATEMENTS];
    uint32_t n_accounts;
    uint32_t n_statements;
    uint32_t n_records;
    uint32_t reserved;
} kept_state;

static char json[MODEL_JSON_CAP];
static bench_capture capture;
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

static bool seed_world(void) {
    bench_account_seed pay = {"pay-old", "LT123500010001234567", BOOKS_ACCOUNT_PAYMENT_INSTITUTION, 0, 978,
                              ask_lines_bench_day("2025-03-01")};
    bench_account_seed wallet = {"wallet-eur", NULL, BOOKS_ACCOUNT_ACQUIRER_WALLET, 0, 978, ask_lines_bench_day("2025-06-01")};
    uint8_t fee = 0;
    if (!ask_lines_bench_start() || ask_lines_bench_account(&pay) != 1 || ask_lines_bench_account(&wallet) != 2) return false;
    ask_lines_bench_files(5);
    if (!bankbook_kind_from_name(core_str_from_cstr("fee"), &fee) || fee != 2u) return false;
    return ask_lines_bench_statement(1, "2026-11-01", "2026-11-30") == 1;
}

static void keep_state(void) {
    const bankbook_book *book = bench_book_aside();
    memcpy(kept.accounts, book->accounts, sizeof kept.accounts);
    memcpy(kept.statements, book->statements, sizeof kept.statements);
    kept.n_accounts = book->n_accounts;
    kept.n_statements = book->n_statements;
    kept.n_records = bench_invoices_aside()->n_records;
}

static void restore_state(void) {
    bankbook_book *book = bench_book_aside();
    memcpy(book->accounts, kept.accounts, sizeof kept.accounts);
    memcpy(book->statements, kept.statements, sizeof kept.statements);
    book->n_accounts = kept.n_accounts;
    book->n_statements = kept.n_statements;
    bench_invoices_aside()->n_records = kept.n_records;
}

static void spoil_account(books_bankbook_account_set *held, uint64_t *state) {
    uint64_t choice = next_random(state);
    held->label_len = (uint8_t)extreme(state, BOOKS_LABEL_MAX);
    memset(held->label, 'q', sizeof held->label);
    held->iban_len = (uint8_t)extreme(state, BOOKS_IBAN_MAX);
    held->kind = (uint8_t)choice;
    held->currency = (uint16_t)(choice >> 8);
    held->opened_day = (int32_t)extreme(state, BOOKS_DAY_MAX);
    held->closed_day = (int32_t)extreme(state, BOOKS_DAY_MAX);
}

static void spoil_stored(const uint8_t *data) {
    uint64_t state = 0;
    bankbook_book *book = bench_book_aside();
    memcpy(&state, data + SEED_AT, sizeof state);
    book->n_accounts = extreme(&state, BOOKS_ACCOUNTS_MAX);
    book->n_statements = extreme(&state, BOOKS_STATEMENTS_MAX);
    bench_invoices_aside()->n_records = extreme(&state, BOOKS_FILES_MAX);
    for (uint8_t place = 0; place < data[COUNTS_AT] % (STORED_ACCOUNTS + 1u); place++) {
        spoil_account(&book->accounts[place], &state);
    }
    for (uint8_t place = 0; place < data[COUNTS_AT + 1] % (STORED_STATEMENTS + 1u); place++) {
        book->statements[place].account = (uint8_t)next_random(&state);
    }
}

static bool through_kit(const call_request *call, const sending *send, delivered *seen) {
    if (ask_lines_bench_send(call, send->scene.tail, send->scene.tail_bytes, BENCH_TIME_US) != EVTEST_OK) return false;
    seen->count = ask_lines_bench_outputs();
    if (seen->count > 0u) require(ask_lines_bench_output(0, &seen->kind, &seen->payload, &seen->bytes));
    return true;
}

static bool deliver(const call_request *call, const sending *send, delivered *seen) {
    memset(seen, 0, sizeof *seen);
    if (send->through_kit) return through_kit(call, send, seen);
    ask_lines_bench_direct(&send->scene, call, BENCH_TIME_US, &capture);
    require(capture.commits == capture.reserves);
    seen->count = capture.commits;
    seen->kind = capture.reserved_kind;
    seen->payload = capture.bytes;
    seen->bytes = capture.reserved_bytes;
    return true;
}

static void check_record(const delivered *seen, const call_request *call) {
    const ev_entry *entry = evcat_entry(&books_catalog, seen->kind);
    require(seen->count == 1u && entry != NULL);
    require(evcat_layout(entry, seen->payload, seen->bytes) == EVCAT_VALID);
    require(evcat_values(entry, seen->payload, seen->bytes) == EVCAT_VALID);
    require(memcmp(seen->payload, call, sizeof *call) == 0);
}

static void check_broken(const delivered *seen) {
    books_answered answered;
    require(seen->kind == BOOKS_ANSWERED_LINES && seen->bytes == BROKEN_BYTES);
    memcpy(&answered, seen->payload, sizeof answered);
    require(answered.outcome == BOOKS_OUTCOME_BROKEN);
    require(memcmp(seen->payload + sizeof(books_answered), internal_failure, sizeof internal_failure - 1u) == 0);
}

static void spoil_call(const uint8_t *data, call_request *call, sending *send) {
    uint8_t mode = (uint8_t)((data[0] >> 1) & 7u);
    if (mode == 1u) call->args_bytes = (data[COUNTS_AT + 2] & 1u) != 0u ? call->args_bytes + 1u : call->args_bytes - 1u;
    if (mode == 2u) call->ticket.tool = (uint16_t)(BOOKS_TOOLS + data[COUNTS_AT + 3] % (CALL_TOOL_MAX - BOOKS_TOOLS + 1u));
    if (mode == 3u) send->scene.reads = (uint8_t)(data[COUNTS_AT + 2] % BENCH_READS);
    if (mode == 4u) send->scene.scratch_bytes = data[COUNTS_AT + 2] % 2u == 0u ? 0u : sizeof(ask_lines_scratch) - 1u;
}

static void run_structured(const uint8_t *data, bool kit) {
    static model_call call;
    call_request prefix;
    delivered seen;
    sending send = {.scene = {.tail = (const unsigned char *)json, .scratch_bytes = sizeof(ask_lines_scratch),
                              .reads = BENCH_READS},
                    .through_kit = kit};
    ask_lines_model_choose(&call, data[1], data + SELECTORS_AT);
    send.scene.tail_bytes = ask_lines_model_json(&call, json, sizeof json);
    prefix = ask_lines_bench_call(call.tool, send.scene.tail_bytes);
    if (!kit) spoil_call(data, &prefix, &send);
    if (!deliver(&prefix, &send, &seen)) return;
    check_record(&seen, &prefix);
    if (!kit && ((data[0] >> 1) & 7u) >= 1u && ((data[0] >> 1) & 7u) <= 4u) {
        check_broken(&seen);
        return;
    }
    ask_lines_model_expect_of(&call, &prefix, &want);
    require(seen.kind == want.kind && seen.bytes == want.bytes && memcmp(seen.payload, want.payload, want.bytes) == 0);
}

static bool envelope_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    return call->address.system >= 1u && call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1u &&
           call->address.slot <= CALL_SLOT_MAX;
}

static call_request raw_call(const uint8_t *data, uint32_t tail_bytes) {
    call_request call = ask_lines_bench_call((uint16_t)(data[1] % (BOOKS_TOOLS + 2u)), tail_bytes);
    if ((data[0] & 4u) != 0u) memcpy(&call, data + 16, 16);
    if ((data[0] & 8u) != 0u) call.args_bytes = (uint32_t)(data[2] | (data[3] << 8));
    return call;
}

static void run_raw(const uint8_t *data, size_t size, bool kit) {
    delivered seen;
    sending send = {.scene = {.tail = data + HEADER_BYTES, .scratch_bytes = sizeof(ask_lines_scratch),
                              .reads = BENCH_READS},
                    .through_kit = kit};
    call_request call;
    send.scene.tail_bytes = (uint32_t)(size - HEADER_BYTES < RAW_CAP ? size - HEADER_BYTES : RAW_CAP);
    call = raw_call(data, send.scene.tail_bytes);
    if (!kit) spoil_stored(data);
    if (!deliver(&call, &send, &seen)) return;
    if (!envelope_holds(&call) || (call.ticket.tool >= ASK_LINES_TOOLS && call.ticket.tool < BOOKS_TOOLS)) {
        require(seen.count == 0u);
        return;
    }
    check_record(&seen, &call);
    if (call.ticket.tool >= BOOKS_TOOLS || call.args_bytes != send.scene.tail_bytes) check_broken(&seen);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    bool kit = false;
    if (size < HEADER_BYTES) return 0;
    if (!seeded) {
        require(seed_world());
        keep_state();
        seeded = true;
    }
    kit = (data[0] & 0xF0u) == 0x50u && (data[COUNTS_AT + 4] & 7u) == 0u;
    if ((data[0] & 1u) != 0u) run_structured(data, kit);
    else run_raw(data, size, kit);
    restore_state();
    return 0;
}

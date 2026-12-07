#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/money/bank/bank_ask/tests/bank_ask_bench.h"
#include "systems/money/bank/bank_ask/tests/bank_ask_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 48, RAW_CAP = 700, STORED_MAX = 12, SELECTORS_AT = 16, SEED_AT = 40, WAY_AT = 12, REQUESTED = 1, PAID = 2 };

static const uint32_t counts[] = {0, 1, 2, 3, 15, 2047, 2048, 2049, 6144, 6145, 8192, 8193, UINT32_MAX};
static const int32_t days[] = {INT32_MIN, -1, 0, 10956, 10957, 20787, 47481, 47482, INT32_MAX};
static const uint8_t lengths[] = {0, 14, 15, 22, 34, 35, UINT8_MAX};
static const char internal_failure[] = "the bank tools are not available.";
static const char bad_iban[] = "BG95EXMP12341012345679";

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
    uint32_t tail_bytes;
    uint8_t flags;
    uint8_t reserved[3];
} sending;

static char json[MODEL_JSON_CAP];
static bench_book direct_book;
static model_expect want;
static model_call chosen;
static int64_t time_us;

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

static uint32_t count_of(uint64_t *state) {
    return counts[pick_of(state, sizeof counts / sizeof counts[0])];
}

static uint8_t payee_flags(uint64_t *state) {
    return (uint8_t)(pick_of(state, 4) == 0 ? pick_of(state, 4) : 0u);
}

static void fixture_invoices(void) {
    bench_unread(1);
    bench_invoice_of(2, bench_ice_iban, INVOICES_KIND_CREDIT_NOTE, 0);
    bank_ask_bench_invoice(3, bench_ice_iban);
    bank_ask_bench_invoice(4, NULL);
    bank_ask_bench_invoice(5, bench_other_iban);
    bench_invoice_of(6, bench_ice_iban, INVOICES_KIND_INVOICE, INVOICES_FLAG_PRINTED_PAID);
    bank_ask_bench_invoice(7, bench_ice_iban);
    bank_ask_bench_link(7, INVOICES_PAID_ELSEWHERE, 0);
    for (uint32_t invoice = 8; invoice <= 12; invoice++) bank_ask_bench_invoice(invoice, bench_ice_iban);
    bank_ask_bench_link(8, INVOICES_PAID_BY_LEDGER, 1);
    bank_ask_bench_link(9, INVOICES_PAID_BY_LEDGER, 2);
    bank_ask_bench_link(10, INVOICES_PAID_BY_REQUEST, 1);
    bank_ask_bench_link(11, INVOICES_PAID_BY_REQUEST, 2);
    bank_ask_bench_link(12, INVOICES_PAID_BY_REQUEST, 3);
    bank_ask_bench_invoice(13, bench_ice_iban);
    bank_ask_bench_invoice(14, bench_sound_iban);
    bank_ask_bench_invoice(15, bad_iban);
}

static void fixture(uint64_t *state) {
    require(bank_ask_bench_payee(bench_ice_id, bench_ice_iban, payee_flags(state)));
    require(bank_ask_bench_payee(bench_sound_id, bench_sound_iban, payee_flags(state)));
    memset(bench_wallet()->payees + 2, 0xFF, sizeof(wallet_payee) * (WALLET_PAYEES_CAP - 2u));
    fixture_invoices();
    bank_ask_bench_entry(1, false);
    bank_ask_bench_entry(2, true);
    bank_ask_bench_request(1, MONEY_BANK_REQUESTED, 0);
    bank_ask_bench_request(2, MONEY_BANK_PAID, 20786);
    bank_ask_bench_request(3, MONEY_BANK_CANCELLED, 0);
    bank_ask_bench_request(4, 9, 0);
}

static void stored_request(uint64_t *state) {
    money_bank_request *record = &bank_ask_bench_bank()->request[pick_of(state, 2) == 0 ? pick_of(state, 5) : 2047u];
    uint64_t choice = pick_of(state, 3);
    if (choice == 0u) bank_ask_bench_bank()->n_requests = count_of(state);
    else if (choice == 1u) record->status = (uint8_t)(pick_of(state, 2) == 0 ? next_random(state) : pick_of(state, 4));
    else record->paid_day = days[pick_of(state, sizeof days / sizeof days[0])];
}

static void stored_invoice(uint64_t *state) {
    money_invoices_record *record =
        &bank_ask_bench_invoices()->records[pick_of(state, 4) == 0 ? MONEY_INVOICES_CAP - 1u : pick_of(state, 16)];
    uint64_t choice = pick_of(state, 6);
    if (choice == 0u) record->paid_by = (uint8_t)pick_of(state, 5);
    else if (choice == 1u) record->paid_ref = count_of(state);
    else if (choice == 2u) record->iban = (uint16_t)(pick_of(state, 2) == 0 ? count_of(state) : pick_of(state, 20));
    else if (choice == 3u) record->kind = (uint8_t)next_random(state);
    else if (choice == 4u) record->flags = (uint8_t)next_random(state);
    else record->verdict = (uint8_t)pick_of(state, 4);
}

static void stored_slice(uint64_t *state) {
    uint64_t choice = pick_of(state, 4);
    if (choice == 0u) bank_ask_bench_invoices()->n_records = count_of(state);
    else if (choice == 1u) bank_ask_bench_invoices()->n_ibans = count_of(state);
    else if (choice == 2u) bank_ask_bench_invoices()->ibans[pick_of(state, 16)].length = lengths[pick_of(state, sizeof lengths)];
    else bank_ask_bench_invoices()->records[pick_of(state, 16)].reader_state = (uint8_t)next_random(state);
}

static void stored_ledger(uint64_t *state) {
    if (pick_of(state, 2) == 0) bank_ask_bench_ledger()->n_entries = count_of(state);
    else bank_ask_bench_ledger()->entries[pick_of(state, 3)].flags = (uint8_t)next_random(state);
}

static void stored_wallet(uint64_t *state) {
    wallet_payee *payee = &bench_wallet()->payees[pick_of(state, 2)];
    uint64_t choice = pick_of(state, 3);
    if (choice == 0u) bench_wallet()->n_payees = count_of(state);
    else if (choice == 1u) payee->flags = (uint8_t)next_random(state);
    else payee->iban_len = lengths[pick_of(state, sizeof lengths)];
}

static bool by_kit(uint8_t way) {
    return way == 0xA5u;
}

static uint8_t variant(uint8_t way) {
    return by_kit(way) ? 0u : (uint8_t)((way >> 4) % 16u);
}

static void scrub(void) {
    memset(bank_ask_bench_bank()->request, 0, sizeof bank_ask_bench_bank()->request[0] * 5u);
    memset(&bank_ask_bench_bank()->request[BANK_REQUESTS_MAX - 1u], 0, sizeof bank_ask_bench_bank()->request[0]);
    memset(bank_ask_bench_invoices()->records, 0, sizeof bank_ask_bench_invoices()->records[0] * 16u);
    memset(&bank_ask_bench_invoices()->records[MONEY_INVOICES_CAP - 1u], 0, sizeof bank_ask_bench_invoices()->records[0]);
    memset(bank_ask_bench_invoices()->ibans, 0, sizeof bank_ask_bench_invoices()->ibans[0] * 20u);
    memset(bank_ask_bench_ledger()->entries, 0, sizeof bank_ask_bench_ledger()->entries[0] * 3u);
    memset(bench_wallet()->payees, 0, sizeof bench_wallet()->payees);
    bank_ask_bench_bank()->n_requests = 0;
    bank_ask_bench_invoices()->n_records = 0;
    bank_ask_bench_invoices()->n_ibans = 0;
    bank_ask_bench_ledger()->n_entries = 0;
    bench_wallet()->n_payees = 0;
}

static void prepare(const uint8_t *data) {
    static bool opened;
    uint64_t state = 0;
    uint8_t stored = (uint8_t)(data[15] % (STORED_MAX + 1u));
    memcpy(&state, data + SEED_AT, sizeof state);
    if (!opened || by_kit(data[WAY_AT])) require(bank_ask_bench_reset());
    else scrub();
    opened = true;
    fixture(&state);
    for (uint8_t record = 0; record < stored; record++) {
        uint64_t choice = pick_of(&state, 5);
        if (choice == 0u) stored_request(&state);
        else if (choice == 1u) stored_invoice(&state);
        else if (choice == 2u) stored_slice(&state);
        else if (choice == 3u) stored_ledger(&state);
        else stored_wallet(&state);
    }
    time_us = bank_ask_model_times[data[13] % MODEL_TIMES].time_us;
    bench_set_now(time_us);
}

static bool through_kit(const call_request *call, const sending *send, delivered *seen) {
    ev_head head;
    if (!bank_ask_bench_preset()) return false;
    if (bank_ask_bench_send(call, send->tail, send->tail_bytes) != EVTEST_OK) return false;
    seen->count = bank_ask_bench_outputs();
    if (seen->count == 0u) return true;
    require(evtest_output(&bank_ask_bench_kit()->bench, 0, &head, &seen->payload) && seen->payload != NULL);
    seen->kind = head.kind;
    seen->bytes = head.len;
    return true;
}

static bool small_scratch(uint8_t way) {
    return variant(way) == 1u;
}

static bool without_books(uint8_t way) {
    return variant(way) == 2u;
}

static void directly(const call_request *call, const sending *send, delivered *seen) {
    bench_scene scene = {.tail = send->tail, .tail_bytes = send->tail_bytes, .scratch_bytes = sizeof(bank_ask_scratch),
                         .time_us = time_us};
    if (small_scratch(send->flags)) scene.scratch_bytes = (send->flags & 2u) != 0u ? 0u : sizeof(bank_ask_scratch) - 1u;
    direct_book.without_state = without_books(send->flags);
    bank_ask_bench_direct(&scene, call, &direct_book);
    require(direct_book.commits == direct_book.reserves);
    seen->count = direct_book.commits;
    seen->kind = direct_book.reserved_kind;
    seen->payload = direct_book.bytes;
    seen->bytes = direct_book.reserved_bytes;
}

static bool deliver(const call_request *call, const sending *send, delivered *seen) {
    memset(seen, 0, sizeof *seen);
    if (by_kit(send->flags)) return through_kit(call, send, seen);
    directly(call, send, seen);
    return true;
}

static bool broken_send(const sending *send) {
    return small_scratch(send->flags) || without_books(send->flags);
}

static void check_valid(const delivered *seen) {
    const ev_entry *entry = evcat_entry(&bank_catalog, seen->kind);
    require(seen->count == 1u && entry != NULL);
    require(evcat_layout(entry, seen->payload, seen->bytes) == EVCAT_VALID);
    require(evcat_values(entry, seen->payload, seen->bytes) == EVCAT_VALID);
}

static void check_closing(const delivered *seen, size_t fixed, size_t text_at, size_t outcome_at) {
    uint16_t text_bytes = 0;
    uint8_t outcome = 0;
    require(seen->bytes >= fixed);
    memcpy(&text_bytes, seen->payload + text_at, sizeof text_bytes);
    outcome = seen->payload[outcome_at];
    require(text_bytes == seen->bytes - fixed);
    if (outcome == BANK_OUTCOME_BROKEN) {
        require(text_bytes == strlen(internal_failure));
        require(memcmp(seen->payload + fixed, internal_failure, text_bytes) == 0);
    }
    if (outcome == BANK_OUTCOME_BAD_ARGUMENTS) require(text_bytes > 0u);
}

static bool answers_card(uint16_t tool) {
    return tool < MODEL_REQUEST || tool >= MODEL_TOOLS;
}

static uint8_t outcome_of(const delivered *seen) {
    if (seen->kind == BANK_ANSWERED_CARD) return seen->payload[offsetof(bank_answered_card, outcome)];
    if (seen->kind == BANK_ANSWERED_REQUESTS) return seen->payload[offsetof(bank_answered_requests, outcome)];
    return 0;
}

static void check_kind(const call_request *call, const delivered *seen) {
    uint16_t tool = call->ticket.tool;
    check_valid(seen);
    require(memcmp(seen->payload, call, sizeof *call) == 0);
    if (answers_card(tool)) {
        require(seen->kind == BANK_ANSWERED_CARD);
        check_closing(seen, sizeof(bank_answered_card), offsetof(bank_answered_card, text_bytes),
                      offsetof(bank_answered_card, outcome));
        return;
    }
    if (seen->kind == BANK_ANSWERED_REQUESTS) {
        check_closing(seen, sizeof(bank_answered_requests), offsetof(bank_answered_requests, text_bytes),
                      offsetof(bank_answered_requests, outcome));
        return;
    }
    require((tool == MODEL_REQUEST && seen->kind == BANK_PAYREQ_REQUEST) ||
            (tool == MODEL_MARK && seen->kind == BANK_PAYREQ_MARK_PAID) ||
            (tool == MODEL_CANCEL && seen->kind == BANK_PAYREQ_CANCEL));
}

static void run_structured(const uint8_t *data) {
    model_world world = {bank_ask_bench_bank(), bank_ask_bench_invoices(), bank_ask_bench_ledger(), bench_wallet(),
                         bank_ask_model_times[data[13] % MODEL_TIMES].today, bank_ask_model_times[data[13] % MODEL_TIMES].tonight};
    call_request prefix;
    delivered seen;
    sending send = {.tail = (const unsigned char *)json, .flags = data[WAY_AT]};
    bool shortened = variant(data[WAY_AT]) == 3u;
    bank_ask_model_choose(&chosen, &world, (uint16_t)(data[1] % MODEL_TOOLS), data + SELECTORS_AT);
    send.tail_bytes = bank_ask_model_json(&chosen, json, sizeof json);
    prefix = bank_ask_bench_call(chosen.tool, shortened ? send.tail_bytes - 1u : send.tail_bytes);
    require(deliver(&prefix, &send, &seen));
    check_kind(&prefix, &seen);
    if (shortened || broken_send(&send)) {
        require(outcome_of(&seen) == BANK_OUTCOME_BROKEN);
        return;
    }
    bank_ask_model_expect_of(&chosen, &prefix, &world, &want);
    require(seen.kind == want.kind && seen.bytes == want.bytes && memcmp(seen.payload, want.payload, want.bytes) == 0);
}

static bool envelope_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    return call->address.system >= 1u && call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1u &&
           call->address.slot <= CALL_SLOT_MAX;
}

static void check_raw(const call_request *call, const sending *send, const delivered *seen) {
    if (!envelope_holds(call)) {
        require(seen->count == 0u);
        return;
    }
    check_kind(call, seen);
    if (call->ticket.tool >= MODEL_TOOLS || call->args_bytes != send->tail_bytes || broken_send(send)) {
        require(outcome_of(seen) == BANK_OUTCOME_BROKEN);
    }
}

static const uint16_t edge_tools[] = {0, 1, 2, 3, 4, 5, 6, 7, CALL_TOOL_MAX - 1u, CALL_TOOL_MAX, CALL_TOOL_MAX + 1u,
                                     UINT16_MAX};
static const uint8_t edge_callers[] = {0, CALL_CALLER_PERSON, 2, CALL_CALLER_LOGGED, CALL_CALLER_LOGGED + 1u, UINT8_MAX};
static const uint16_t edge_systems[] = {0, 1, BENCH_SYSTEM, CALL_SYSTEM_MAX, CALL_SYSTEM_MAX + 1u, UINT16_MAX};
static const uint16_t edge_slots[] = {0, 1, BENCH_SLOT, CALL_SLOT_MAX, CALL_SLOT_MAX + 1u, UINT16_MAX};

static void scramble(call_request *call, const uint8_t *bytes) {
    call->ticket.tool = edge_tools[bytes[0] % (sizeof edge_tools / sizeof edge_tools[0])];
    if (bytes[0] >= 0xF0u) call->ticket.tool = (uint16_t)(bytes[1] | (bytes[2] << 8));
    call->ticket.caller = edge_callers[bytes[3] % sizeof edge_callers];
    call->ticket.reserved = (uint8_t)(bytes[4] % 4u == 0u ? bytes[5] : 0u);
    call->address.system = edge_systems[bytes[6] % (sizeof edge_systems / sizeof edge_systems[0])];
    call->address.slot = edge_slots[bytes[7] % (sizeof edge_slots / sizeof edge_slots[0])];
}

static uint32_t args_bytes_of(const uint8_t *bytes, uint32_t tail_bytes) {
    static const uint32_t limits[] = {0, 1, CALL_ARGS_MAX, CALL_ARGS_MAX + 1u, UINT32_MAX};
    uint8_t choice = bytes[0] % 8u;
    if (choice == 0u) return tail_bytes + 1u;
    if (choice == 1u && tail_bytes > 0u) return tail_bytes - 1u;
    if (choice == 2u) return (uint32_t)(bytes[1] | (bytes[2] << 8));
    return limits[bytes[3] % (sizeof limits / sizeof limits[0])];
}

static void run_raw(const uint8_t *data, const uint8_t *tail, size_t tail_bytes) {
    delivered seen;
    sending send = {.tail = tail, .flags = data[WAY_AT]};
    call_request call;
    send.tail_bytes = (uint32_t)(tail_bytes < RAW_CAP ? tail_bytes : RAW_CAP);
    call = bank_ask_bench_call((uint16_t)(data[1] % 8u), send.tail_bytes);
    if ((data[0] & 4u) != 0u) scramble(&call, data + SELECTORS_AT);
    if ((data[0] & 8u) != 0u) call.args_bytes = args_bytes_of(data + 2, send.tail_bytes);
    if (!deliver(&call, &send, &seen)) return;
    check_raw(&call, &send, &seen);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static uint8_t header[HEADER_BYTES];
    size_t kept = size < HEADER_BYTES ? size : HEADER_BYTES;
    memset(header, 0, sizeof header);
    if (kept > 0u) memcpy(header, data, kept);
    prepare(header);
    if ((header[0] & 1u) != 0u) run_structured(header);
    else run_raw(header, data + kept, size - kept);
    return 0;
}

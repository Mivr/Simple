#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/money/invoices/invoices_ask/tests/invoices_ask_bench.h"
#include "systems/money/invoices/invoices_ask/tests/invoices_ask_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 48, RAW_CAP = 900, STORED_MAX = 6, PAYLOAD_CAP = 512, SEED_AT = 26, COUNTS_AT = 34 };

static const char internal_failure[] = "the invoice list is not available.";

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
    uint8_t reads;
    bool through_kit;
    uint8_t reserved[2];
} sending;

typedef struct counters {
    uint32_t n_records;
    uint32_t n_ibans;
    uint32_t n_rejected;
    uint32_t n_refused;
    uint32_t text_used;
} counters;

static char json[MODEL_JSON_CAP];
static ask_bench_book direct_book;
static model_expect want;
static counters saved;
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
    const uint32_t picks[] = {0, 1, 2, 3, 4, 43, 44, 256, 299, 300, cap - 1u, cap, cap + 1u, 0x7FFFFFFFu, 0x80000000u,
                              0xFFFFFFFEu, 0xFFFFFFFFu};
    uint64_t choice = next_random(state);
    if (choice % 7u == 0u) return (uint32_t)(choice >> 8);
    return picks[(choice >> 3) % (sizeof picks / sizeof picks[0])];
}

static void fill_record(unsigned char *payload, uint32_t bytes, uint64_t *state) {
    memset(payload, 0, bytes);
    for (uint32_t offset = 0; offset + 4u <= bytes && offset < 48u; offset += 4u) {
        if (next_random(state) % 3u != 0u) {
            uint32_t value = extreme(state, MONEY_INVOICES_CAP);
            memcpy(payload + offset, &value, sizeof value);
        }
    }
    for (uint32_t offset = 0; offset < bytes; offset++) {
        if (next_random(state) % 16u == 0u) payload[offset] = (uint8_t)next_random(state);
    }
}

static void fold_stored(money_invoices_slice *slice, uint64_t *state) {
    static _Alignas(8) unsigned char payload[PAYLOAD_CAP];
    const ev_selector *selector = &money_invoices_module.selectors[0];
    const ev_fold *fold = &selector->folds[next_random(state) % selector->fold_count];
    uint32_t bytes = fold->entry->fixed_bytes;
    ev_head head = {.kind = fold->kind, .seq = 1, .time_us = 1, .len = bytes};
    require(bytes <= sizeof payload);
    fill_record(payload, bytes, state);
    if (evcat_layout(fold->entry, payload, bytes) != EVCAT_VALID) return;
    fold->fold(slice, &head, payload);
}

static void restore(money_invoices_slice *slice) {
    for (uint32_t next = saved.n_records + 1u; next > saved.n_records && next <= MONEY_INVOICES_CAP; next++) {
        if (next > saved.n_records + STORED_MAX) break;
        ask_bench_checksum_of(next, slice->records[next - 1u].checksum);
    }
    slice->n_records = saved.n_records;
    slice->n_ibans = saved.n_ibans;
    slice->n_rejected = saved.n_rejected;
    slice->n_refused = saved.n_refused;
    slice->text_used = saved.text_used;
}

static void prepare(const uint8_t *data) {
    uint64_t state = 0;
    money_invoices_slice *slice = ask_bench_invoices();
    if (!seeded) {
        require(ask_bench_start());
        ask_bench_invoices_held(MONEY_INVOICES_CAP);
        slice = ask_bench_invoices();
        seeded = true;
    }
    memcpy(&state, data + SEED_AT, sizeof state);
    slice->n_records = data[COUNTS_AT] % 3u == 0u ? data[COUNTS_AT] % 5u : extreme(&state, MONEY_INVOICES_CAP);
    ask_bench_ledger()->n_entries = extreme(&state, LEDGER_SHARED_ENTRIES_CAP);
    saved = (counters){slice->n_records, slice->n_ibans, slice->n_rejected, slice->n_refused, slice->text_used};
    for (uint8_t record = 0; record < data[COUNTS_AT + 1] % (STORED_MAX + 1u); record++) fold_stored(slice, &state);
}

static bool through_kit(const call_request *call, const sending *send, delivered *seen) {
    if (invoices_ask_bench_send(call, send->tail, send->tail_bytes, false) != EVTEST_OK) return false;
    seen->count = invoices_ask_bench_outputs();
    if (seen->count > 0u) require(ask_bench_output(0, &seen->kind, &seen->payload, &seen->bytes));
    return true;
}

static void directly(const call_request *call, const sending *send, delivered *seen) {
    ask_bench_scene scene = {.tail = send->tail, .tail_bytes = send->tail_bytes,
                             .scratch_bytes = sizeof(invoices_ask_scratch), .reads = send->reads};
    invoices_ask_bench_direct(&scene, call, &direct_book);
    require(direct_book.commits == direct_book.reserves);
    seen->count = direct_book.commits;
    seen->kind = direct_book.reserved_kind;
    seen->payload = direct_book.bytes;
    seen->bytes = direct_book.reserved_bytes;
}

static bool deliver(const call_request *call, const sending *send, delivered *seen) {
    memset(seen, 0, sizeof *seen);
    if (send->through_kit) return through_kit(call, send, seen);
    directly(call, send, seen);
    return true;
}

static void check_record(const delivered *seen) {
    const ev_entry *entry = evcat_entry(&invoices_catalog, seen->kind);
    require(seen->count == 1u && entry != NULL);
    require(evcat_layout(entry, seen->payload, seen->bytes) == EVCAT_VALID);
    require(evcat_values(entry, seen->payload, seen->bytes) == EVCAT_VALID);
}

static void check_broken(const delivered *seen, uint16_t tool) {
    uint32_t fixed = tool >= INVOICES_ASK_FIRST_LIST ? sizeof(invoices_answered_list) : sizeof(invoices_answered_files);
    require(seen->kind == (tool >= INVOICES_ASK_FIRST_LIST ? INVOICES_ANSWERED_LIST : INVOICES_ANSWERED_FILES));
    require(seen->bytes == fixed + sizeof internal_failure - 1u);
    require(memcmp(seen->payload + fixed, internal_failure, sizeof internal_failure - 1u) == 0);
}

static void run_mismatched(const call_request *prefix, const sending *send, bool longer) {
    call_request call = *prefix;
    delivered seen;
    call.args_bytes = longer ? send->tail_bytes + 1u : send->tail_bytes - 1u;
    require(deliver(&call, send, &seen));
    check_record(&seen);
    require(memcmp(seen.payload, &call, sizeof call) == 0);
    check_broken(&seen, call.ticket.tool);
}

static void run_past_table(const call_request *prefix, const sending *send, uint8_t past) {
    call_request call = *prefix;
    delivered seen;
    call.ticket.tool = (uint16_t)(INVOICES_TOOLS + past % (CALL_TOOL_MAX - INVOICES_TOOLS + 1u));
    require(deliver(&call, send, &seen));
    check_record(&seen);
    require(memcmp(seen.payload, &call, sizeof call) == 0);
    check_broken(&seen, call.ticket.tool);
}

static void run_structured(const uint8_t *data, bool kit) {
    model_call call;
    call_request prefix;
    delivered seen;
    model_state state = {.invoices = ask_bench_invoices(), .ledger = ask_bench_ledger()};
    sending send = {.tail = (const unsigned char *)json, .through_kit = kit, .reads = ASK_BENCH_READS};
    invoices_ask_model_choose(&call, data[1], data + 2);
    send.tail_bytes = invoices_ask_model_json(&call, json, sizeof json);
    prefix = invoices_ask_bench_call(call.tool, send.tail_bytes);
    if (!kit && (data[0] & 6u) == 6u) {
        run_mismatched(&prefix, &send, (data[COUNTS_AT + 2] & 2u) != 0u);
        return;
    }
    if (!kit && (data[0] & 6u) == 4u && (data[COUNTS_AT + 2] & 4u) != 0u) {
        run_past_table(&prefix, &send, data[COUNTS_AT + 3]);
        return;
    }
    if (!kit && (data[0] & 6u) == 2u) send.reads = (uint8_t)(data[COUNTS_AT + 2] & 1u);
    call.bound = send.reads == ASK_BENCH_READS;
    require(deliver(&prefix, &send, &seen));
    check_record(&seen);
    invoices_ask_model_expect_of(&call, &prefix, &state, &want);
    require(seen.kind == want.kind && seen.bytes == want.bytes && memcmp(seen.payload, want.payload, want.bytes) == 0);
}

static bool envelope_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    return call->address.system >= 1u && call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1u &&
           call->address.slot <= CALL_SLOT_MAX;
}

static void run_raw(const uint8_t *data, size_t size, bool kit) {
    delivered seen;
    sending send = {.tail = data + HEADER_BYTES, .through_kit = kit, .reads = ASK_BENCH_READS};
    call_request call;
    send.tail_bytes = (uint32_t)(size - HEADER_BYTES < RAW_CAP ? size - HEADER_BYTES : RAW_CAP);
    call = invoices_ask_bench_call((uint16_t)(data[1] % (INVOICES_TOOLS + 1u)), send.tail_bytes);
    if ((data[0] & 4u) != 0u) memcpy(&call, data + 16, 16);
    if ((data[0] & 8u) != 0u) call.args_bytes = (uint32_t)(data[2] | (data[3] << 8));
    if ((data[0] & 0x48u) == 0x48u) call.args_bytes = CALL_ARGS_MAX - 1u + data[2] % 3u;
    if (!deliver(&call, &send, &seen)) return;
    if (!envelope_holds(&call)) {
        require(seen.count == 0u);
        return;
    }
    check_record(&seen);
    require(memcmp(seen.payload, &call, sizeof call) == 0);
    if (call.ticket.tool >= INVOICES_TOOLS || call.args_bytes != send.tail_bytes) check_broken(&seen, call.ticket.tool);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    bool kit = false;
    if (size < HEADER_BYTES) return 0;
    kit = (data[0] & 0xF0u) == 0x50u;
    prepare(data);
    if ((data[0] & 1u) != 0u) run_structured(data, kit);
    else run_raw(data, size, kit);
    restore(ask_bench_invoices());
    return 0;
}

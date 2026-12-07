#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/ask_cash/tests/ask_cash_bench.h"
#include "systems/money/money/ask_cash/tests/ask_cash_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 48, RAW_CAP = 900, STORED_MAX = 6, SEEDS_MAX = 12, FACT_BYTES = 1024, TIMES = 6, KIT_EVERY = 4 };

static const int64_t wide[] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, 2000000, 2000001, INT64_MAX - 1, INT64_MAX};
static const int64_t cash_edges[] = {INT64_MIN, -1, 0, 1, 2000000, 2000001, INT64_MAX};
static const int32_t narrow[] = {INT32_MIN, -1, 0, 1, 10956, 10957, 20790, 20793, 20794, 47481, 47482, INT32_MAX};
static const char internal_failure[] = "the cash ledger is not available.";

typedef struct delivered {
    uint32_t count;
    uint16_t kind;
    uint16_t reserved;
    const unsigned char *payload;
    uint32_t bytes;
    uint32_t spare;
} delivered;

static _Alignas(8) unsigned char fact[FACT_BYTES];
static char json[MODEL_JSON_CAP];
static cash_bench_book direct_book;
static model_expect want;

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

static void fold(const ev_module *module, void *target, uint16_t kind, uint32_t length) {
    const ev_selector *selector = &module->selectors[0];
    ev_head head = {.len = length, .kind = kind, .seq = 1, .time_us = 1000};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(target, &head, fact);
    }
}

static void fold_extreme_entry(uint64_t *state) {
    money_ledger_shared_ledger *ledger = cash_bench_ledger();
    money_ledger_entry_added fixed = {
        .entry = ledger->n_entries + 1u, .night = narrow[pick_of(state, sizeof narrow / sizeof narrow[0])],
        .amount_cents = narrow[pick_of(state, sizeof narrow / sizeof narrow[0])], .recorded_by = 7,
        .direction = (uint8_t)pick_of(state, 4), .kind = (uint8_t)pick_of(state, 9), .category = (uint8_t)pick_of(state, 12),
        .till = (uint8_t)pick_of(state, 5), .counterparty_bytes = (uint16_t)pick_of(state, 40),
        .note_bytes = (uint16_t)pick_of(state, 900), .text_missing = (uint8_t)pick_of(state, 2)};
    uint32_t tail = (uint32_t)pick_of(state, 300);
    memset(fact, 'e', sizeof fact);
    memcpy(fact, &fixed, sizeof fixed);
    fold(&money_ledger_shared_module, ledger, MONEY_LEDGER_ENTRY_ADDED, (uint32_t)sizeof fixed + tail);
}

static void fold_extreme_sales(uint64_t *state) {
    money_sales_receipt receipt = {.receipt = (uint32_t)next_random(state), .night = 20790,
                                   .complete_utc = wide[pick_of(state, sizeof wide / sizeof wide[0])],
                                   .cash_cents = (int32_t)next_random(state), .reg = (uint8_t)pick_of(state, 4),
                                   .status = (uint8_t)pick_of(state, 4), .kind = (uint8_t)pick_of(state, 3)};
    money_sales_mark mark = {.up_to_utc = wide[pick_of(state, sizeof wide / sizeof wide[0])]};
    memset(fact, 0, sizeof fact);
    if (pick_of(state, 2) == 0u) {
        memcpy(fact, &mark, sizeof mark);
        fold(&money_sales_shared_module, cash_bench_sales(), MONEY_SALES_TAKEN_UP_TO, sizeof mark);
        return;
    }
    memcpy(fact, &receipt, sizeof receipt);
    fold(&money_sales_shared_module, cash_bench_sales(), MONEY_SALES_RECEIPT_SET, sizeof receipt);
}

static const char *const dates[] = {"2026-12-01", "2026-12-03", "2026-12-04", "2026-12-05", "2026-12-06",
                                    "2025-12-05", "2000-01-01", "2099-12-31"};
static const char *const texts[] = {NULL, "", "Shop", "Door till", "tape", "\xD0\x96\xD0\x96", "POS cash"};

static void seed_entry(uint64_t *state) {
    static const uint8_t kinds[][2] = {{1, 1}, {2, 1}, {2, 2}, {3, 2}, {4, 1}, {4, 2}, {5, 1}, {6, 1}};
    static const uint8_t categories[] = {1, 1, 2, 3, 6, 8, 7, 9, 10};
    size_t choice = pick_of(state, sizeof kinds / sizeof kinds[0]);
    cash_bench_entry entry = {.date = dates[pick_of(state, 6)], .direction = kinds[choice][1],
                              .kind = kinds[choice][0], .category = categories[pick_of(state, 9)],
                              .till = kinds[choice][0] == 1u ? (uint8_t)pick_of(state, 4) : 0u,
                              .text_missing = (uint8_t)(pick_of(state, 6) == 0u),
                              .amount_cents = (int32_t)(1 + pick_of(state, 3000000)),
                              .counterparty = texts[pick_of(state, 7)], .note = texts[pick_of(state, 7)]};
    if (entry.kind == 5u) entry.category = 10;
    if (entry.kind == 4u) entry.category = (uint8_t)(7u + pick_of(state, 3));
    (void)cash_bench_add(&entry);
}

static void seed_sales(uint64_t *state) {
    static const cash_bench_receipt receipts[] = {{MONEY_REG_BAR, MONEY_RECEIPT_SALE, 1000, 0},
                                                  {MONEY_REG_DOOR, MONEY_RECEIPT_SALE, 0, 1200},
                                                  {MONEY_REG_BAR, MONEY_RECEIPT_REFUND, 1370, 0},
                                                  {MONEY_REG_BAR, MONEY_RECEIPT_SALE, 2000001, 0},
                                                  {MONEY_REG_BAR, MONEY_RECEIPT_SALE, 2000000, 0},
                                                  {MONEY_REG_DOOR, MONEY_RECEIPT_SALE, 1000000, 0}};
    uint64_t choice = pick_of(state, 6);
    if (choice < 3u) {
        (void)cash_bench_receipts((uint32_t)(1 + pick_of(state, 9000)), (uint32_t)(1 + pick_of(state, 3)),
                                  dates[pick_of(state, 6)], &receipts[pick_of(state, 6)]);
    } else if (choice == 3u) {
        (void)cash_bench_totals(dates[pick_of(state, 6)], 70000, 28000);
    } else {
        (void)cash_bench_taken(cash_bench_local(dates[pick_of(state, 6)], (int32_t)pick_of(state, 24), 0));
    }
}

static void seed(uint64_t *state) {
    uint64_t choice = pick_of(state, 8);
    money_ledger_shared_ledger *ledger = cash_bench_ledger();
    if (choice < 3u) seed_entry(state);
    else if (choice < 6u) seed_sales(state);
    else if (choice == 6u && ledger->n_entries > 0u) (void)cash_bench_void((uint32_t)(1 + pick_of(state, ledger->n_entries)), "x");
    else (void)cash_bench_count(dates[pick_of(state, 6)], (int32_t)pick_of(state, 100000));
}

static void stage_record(uint64_t *state, money_ledger_shared_record *record) {
    static const uint8_t kinds[] = {0, 6, 7, 8, UINT8_MAX};
    if (pick_of(state, 2) == 0u) record->kind = kinds[pick_of(state, sizeof kinds)];
    if (pick_of(state, 3) == 0u) record->night = narrow[pick_of(state, sizeof narrow / sizeof narrow[0])];
    if (pick_of(state, 3) == 0u) record->amount_cents = narrow[pick_of(state, sizeof narrow / sizeof narrow[0])];
    if (pick_of(state, 4) == 0u) record->direction = (uint8_t)next_random(state);
    if (pick_of(state, 4) == 0u) record->category = (uint8_t)next_random(state);
    if (pick_of(state, 4) == 0u) record->till = (uint8_t)next_random(state);
}

static void stage_text(uint64_t *state, money_ledger_shared_text *text) {
    static const uint32_t offsets[] = {0, 100, LEDGER_SHARED_TEXT_POOL - 40u, UINT32_MAX};
    static const uint8_t counterparties[] = {0, 32, 33, 33, UINT8_MAX, UINT8_MAX};
    static const uint16_t notes[] = {0, 768, 769, UINT16_MAX};
    if (pick_of(state, 4) == 0u) text->offset = offsets[pick_of(state, 4)];
    if (pick_of(state, 2) == 0u) text->counterparty_len = counterparties[pick_of(state, sizeof counterparties)];
    if (pick_of(state, 3) == 0u) text->note_len = notes[pick_of(state, 4)];
    if (pick_of(state, 4) == 0u) text->state = (uint8_t)pick_of(state, 5);
}

static void stage_ledger(uint64_t *state) {
    money_ledger_shared_ledger *ledger = cash_bench_ledger();
    for (uint32_t slot = 0; slot < 8u; slot++) {
        stage_record(state, &ledger->entries[slot]);
        stage_text(state, &ledger->entry_text[slot]);
    }
    if (pick_of(state, 3) == 0u) ledger->n_entries = (uint32_t)next_random(state);
}

static void stage_sales(uint64_t *state) {
    money_sales_shared_sales *sales = cash_bench_sales();
    uint32_t used = sales->n_nights < MONEY_SALES_SHARED_NIGHTS_CAP ? sales->n_nights : MONEY_SALES_SHARED_NIGHTS_CAP;
    for (uint32_t slot = 0; slot < used; slot++) {
        money_sales_shared_night *night = &sales->nights[slot];
        if (pick_of(state, 2) == 0u) night->cash_cents = cash_edges[pick_of(state, sizeof cash_edges / sizeof cash_edges[0])];
        if (pick_of(state, 3) == 0u) night->card_cents = wide[pick_of(state, sizeof wide / sizeof wide[0])];
        if (pick_of(state, 3) == 0u) night->receipts = (uint32_t)next_random(state);
        if (pick_of(state, 3) == 0u) night->refunds = (uint32_t)next_random(state);
        if (pick_of(state, 4) == 0u) night->source = (uint8_t)next_random(state);
    }
    if (pick_of(state, 3) == 0u) sales->taken_up_to_utc = wide[pick_of(state, sizeof wide / sizeof wide[0])];
}

static int64_t now_of(uint8_t choice) {
    static const char *const days[TIMES] = {"2026-12-06", "2026-12-06", "2026-12-06", "2000-01-01", "2100-01-05",
                                            "2026-12-06"};
    static const int32_t hours[TIMES] = {18, 5, 1, 12, 18, 18};
    if (choice % TIMES == TIMES - 1u) return INT64_MIN;
    return cash_bench_local(days[choice % TIMES], hours[choice % TIMES], 15) * 1000000;
}

static void prepare(const uint8_t *data) {
    uint64_t state = 0;
    uint8_t stored = (uint8_t)(data[3] % (STORED_MAX + 1u));
    uint8_t seeds = (uint8_t)(data[4] % (SEEDS_MAX + 1u));
    memcpy(&state, data + 40, sizeof state);
    require(cash_bench_restart());
    for (uint8_t record = 0; record < stored; record++) {
        if (pick_of(&state, 2) == 0u) fold_extreme_entry(&state);
        else fold_extreme_sales(&state);
    }
    for (uint8_t record = 0; record < seeds; record++) seed(&state);
    if ((data[5] & 3u) == 0u) stage_ledger(&state);
    if ((data[5] & 0x18u) == 0u) stage_sales(&state);
}

static int64_t time_of(const uint8_t *data) {
    int64_t now = now_of(data[2]);
    if (now != INT64_MIN) cash_bench_now(now / 1000000);
    return now;
}

static bool through_kit(const call_request *call, const unsigned char *tail, uint32_t tail_bytes, delivered *seen) {
    if (cash_bench_send(call, tail, tail_bytes, false) != EVTEST_OK) return false;
    seen->count = cash_bench_outputs();
    if (seen->count > 0u) require(cash_bench_output(0, &seen->kind, &seen->payload, &seen->bytes));
    return true;
}

static void directly(const cash_bench_scene *scene, const call_request *call, delivered *seen) {
    cash_bench_direct(scene, call, &direct_book);
    require(direct_book.commits == direct_book.reserves);
    seen->count = direct_book.commits;
    seen->kind = direct_book.reserved_kind;
    seen->payload = direct_book.bytes;
    seen->bytes = direct_book.reserved_bytes;
}

static bool kit_turn(bool asked) {
    static uint32_t calls;
    bool turn = asked && calls % KIT_EVERY == 0u;
    calls++;
    return turn;
}

static bool deliver(const call_request *call, const cash_bench_scene *scene, bool kit, delivered *seen) {
    memset(seen, 0, sizeof *seen);
    if (kit_turn(kit) && scene->time_us != INT64_MIN) return through_kit(call, scene->tail, scene->tail_bytes, seen);
    directly(scene, call, seen);
    return true;
}

static uint32_t fixed_of(uint16_t kind) {
    if (kind == MONEY_LEDGER_ADD) return MONEY_LEDGER_ADD_BYTES;
    if (kind == MONEY_LEDGER_VOID) return MONEY_LEDGER_VOID_BYTES;
    if (kind == MONEY_LEDGER_COUNT) return MONEY_LEDGER_COUNT_BYTES;
    return MONEY_ANSWERED_BOOKS_BYTES;
}

static void check_answer(const delivered *seen) {
    money_answered_cash_books books;
    money_answered_cash_write write;
    const unsigned char *text = seen->payload + MONEY_ANSWERED_BOOKS_BYTES;
    uint32_t text_bytes = seen->bytes - MONEY_ANSWERED_BOOKS_BYTES;
    memcpy(&books, seen->payload, sizeof books);
    memcpy(&write, seen->payload, sizeof write);
    require(memchr(text, '\n', text_bytes) == NULL);
    if (seen->kind == MONEY_ANSWERED_CASH_BOOKS) {
        require(books.text_bytes == text_bytes && books.outcome >= MONEY_BOOKS_READ && books.outcome <= MONEY_BOOKS_BROKEN);
        require((books.outcome == MONEY_BOOKS_READ) == (text_bytes == 0u));
        if (books.outcome == MONEY_BOOKS_BROKEN) require(memcmp(text, internal_failure, text_bytes) == 0);
        return;
    }
    require(write.text_bytes == text_bytes && write.outcome >= MONEY_WRITE_NOT_BOOKED);
    require(write.outcome <= MONEY_WRITE_BROKEN && text_bytes > 0u);
    if (write.outcome == MONEY_WRITE_BROKEN) require(memcmp(text, internal_failure, text_bytes) == 0);
}

static void check_output(const call_request *call, const delivered *seen) {
    bool writes = call->ticket.tool >= MONEY_TOOL_ADD_CASH_ENTRY;
    require(seen->count == 1u && seen->bytes >= fixed_of(seen->kind) && seen->bytes <= CASH_BENCH_BOOK_BYTES);
    require(memcmp(seen->payload, call, sizeof *call) == 0);
    if (seen->kind == MONEY_ANSWERED_CASH_BOOKS || seen->kind == MONEY_ANSWERED_CASH_WRITE) {
        require((seen->kind == MONEY_ANSWERED_CASH_WRITE) == writes);
        check_answer(seen);
        return;
    }
    require(writes && seen->kind >= MONEY_LEDGER_ADD && seen->kind <= MONEY_LEDGER_COUNT);
}

static void run_longer(const uint8_t *data, const model_call *call, const cash_bench_scene *scene) {
    call_request prefix = cash_bench_call(call->tool, scene->tail_bytes + 1u + data[7] % 8u);
    delivered seen;
    require(deliver(&prefix, scene, false, &seen));
    check_output(&prefix, &seen);
    require(seen.bytes == MONEY_ANSWERED_BOOKS_BYTES + strlen(internal_failure));
    require(memcmp(seen.payload + MONEY_ANSWERED_BOOKS_BYTES, internal_failure, strlen(internal_failure)) == 0);
}

static void run_structured(const uint8_t *data) {
    model_call call;
    call_request prefix;
    delivered seen;
    cash_bench_scene scene = {.tail = (const unsigned char *)json, .scratch_bytes = sizeof(ask_cash_scratch),
                              .reads = CASH_BENCH_READS, .time_us = time_of(data)};
    model_world world = {.ledger = cash_bench_ledger(), .sales = cash_bench_sales(), .time_us = scene.time_us};
    ask_cash_model_choose(&call, data[1], data + 8);
    scene.tail_bytes = ask_cash_model_json(&call, json, sizeof json);
    if ((data[6] & 0xC0u) == 0xC0u) {
        run_longer(data, &call, &scene);
        return;
    }
    prefix = cash_bench_call(call.tool, scene.tail_bytes);
    require(deliver(&prefix, &scene, (data[0] & 0x70u) == 0u, &seen));
    check_output(&prefix, &seen);
    ask_cash_model_expect_of(&call, &prefix, &world, &want);
    require(seen.kind == want.kind && seen.bytes == want.bytes && memcmp(seen.payload, want.payload, want.bytes) == 0);
}

static bool envelope_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    return call->address.system >= 1u && call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1u &&
           call->address.slot <= CALL_SLOT_MAX;
}

static bool answered_by_this_module(const call_request *call) {
    if (!envelope_holds(call)) return false;
    return call->ticket.tool >= MONEY_TOOL_LIST_CASH_LEDGER && call->ticket.tool < MONEY_TOOLS;
}

static void check_broken(const call_request *call, const cash_bench_scene *scene, const delivered *seen) {
    if (call->args_bytes == scene->tail_bytes && scene->reads == CASH_BENCH_READS) return;
    require(memcmp(seen->payload + MONEY_ANSWERED_BOOKS_BYTES, internal_failure, strlen(internal_failure)) == 0);
}

static void run_raw(const uint8_t *data, size_t size) {
    delivered seen;
    cash_bench_scene scene = {.tail = data + HEADER_BYTES, .scratch_bytes = sizeof(ask_cash_scratch),
                              .reads = (uint8_t)(data[6] % 16u == 0u ? data[6] % 3u : CASH_BENCH_READS),
                              .time_us = time_of(data)};
    call_request call;
    scene.tail_bytes = (uint32_t)(size - HEADER_BYTES < RAW_CAP ? size - HEADER_BYTES : RAW_CAP);
    call = cash_bench_call((uint16_t)(data[1] % 13u), scene.tail_bytes);
    if ((data[0] & 4u) != 0u) memcpy(&call, data + 16, 16);
    if ((data[0] & 8u) != 0u) call.args_bytes = (uint32_t)(data[6] | (data[7] << 8));
    if (!deliver(&call, &scene, (data[0] & 0x70u) == 0u && scene.reads == CASH_BENCH_READS, &seen)) return;
    if (!answered_by_this_module(&call)) {
        require(seen.count == 0u);
        return;
    }
    check_output(&call, &seen);
    check_broken(&call, &scene, &seen);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) return 0;
    prepare(data);
    if ((data[0] & 1u) != 0u) run_structured(data);
    else run_raw(data, size);
    return 0;
}

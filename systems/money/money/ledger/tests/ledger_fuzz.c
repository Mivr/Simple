#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/money/ledger/tests/ledger_bench.h"
#include "systems/money/money/ledger/tests/ledger_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STORED_MAX = 12, REQUESTS_MAX = 3, TEXT_BYTES = 800, KIT_ONE_IN = 16 };

static const uint32_t fnv_basis = 2166136261u;
static const uint32_t fnv_prime = 16777619u;

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} reader;

typedef struct text_pair {
    char counterparty[TEXT_BYTES + 1];
    char note[TEXT_BYTES + 1];
} text_pair;

static model_output predicted;
static bench_record record;
static bench_record seen;
static money_ledger_shared_ledger preset;
static money_ledger_shared_ledger kept;
static text_pair texts;
static bool kit_mode;

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t next_byte(reader *input) {
    return input->place < input->size ? input->data[input->place++] : 0u;
}

static uint32_t next_u32(reader *input) {
    uint32_t value = 0;
    for (uint32_t index = 0; index < 4u; index++) value |= (uint32_t)next_byte(input) << (8u * index);
    return value;
}

static uint32_t pick_u32(reader *input, uint32_t near, uint32_t cap) {
    static const uint32_t fixed[] = {0, 1, 2, UINT32_MAX, UINT32_MAX - 1u, 0x80000000u};
    uint8_t variant = next_byte(input) % 10u;
    if (variant < 6u) return fixed[variant];
    if (variant == 6u) return cap;
    if (variant == 7u) return cap + 1u;
    if (variant == 8u) return near;
    return next_u32(input);
}

static int32_t pick_cents(reader *input) {
    static const int32_t fixed[] = {0, 1, -1, 100, 4000, INT32_MAX, INT32_MIN, LEDGER_SHARED_ENTRY_MAX_CENTS,
                                    LEDGER_SHARED_ENTRY_MAX_CENTS + 1, LEDGER_SHARED_COUNT_MAX_CENTS,
                                    LEDGER_SHARED_COUNT_MAX_CENTS + 1, -LEDGER_SHARED_ENTRY_MAX_CENTS};
    uint8_t variant = next_byte(input) % 14u;
    if (variant < 12u) return fixed[variant];
    if (variant == 12u) return (int32_t)(next_u32(input) % 5000000u);
    return (int32_t)next_u32(input);
}

static int32_t pick_night(reader *input) {
    static const int32_t fixed[] = {BENCH_NIGHT, BENCH_NIGHT - 1, BENCH_NIGHT + 1, BENCH_NIGHT + 30,
                                    LEDGER_SHARED_NIGHT_MIN - 1, LEDGER_SHARED_NIGHT_MIN, LEDGER_SHARED_NIGHT_MAX,
                                    LEDGER_SHARED_NIGHT_MAX + 1, INT32_MIN, INT32_MAX, 0};
    uint8_t variant = next_byte(input) % 16u;
    if (variant < 11u) return fixed[variant];
    if (variant < 15u) return BENCH_NIGHT - 3 + (int32_t)(next_byte(input) % 8u);
    return (int32_t)next_u32(input);
}

static int64_t pick_time(reader *input) {
    uint8_t variant = next_byte(input) % 16u;
    if (variant == 0u) return INT64_MIN;
    if (variant == 1u) return 0;
    if (variant == 2u) return -(int64_t)BENCH_MICROS;
    if (variant == 3u) return bench_time_of(BENCH_NIGHT);
    if (variant == 4u) return bench_time_of(LEDGER_SHARED_NIGHT_MAX + 2);
    if (variant == 5u) return INT64_MAX;
    return bench_time_of(BENCH_NIGHT + BENCH_LATER_NIGHTS);
}

static void fill_text(reader *input, char *text, uint32_t most) {
    uint8_t variant = next_byte(input) % 6u;
    uint32_t length = variant == 0u ? 0u : next_byte(input) % (most + 2u);
    if (variant == 5u) length = most + (next_byte(input) % 3u) - 1u;
    if (length > TEXT_BYTES) length = TEXT_BYTES;
    for (uint32_t place = 0; place < length; place++) {
        uint8_t byte = variant == 1u ? next_byte(input) : (uint8_t)('a' + place % 26u);
        if (variant == 2u) byte = place % 2u == 0u ? 0xD0u : 0x96u;
        text[place] = (char)(byte == 0u ? 'z' : byte);
    }
    text[length] = 0;
}

static void mutate_call(reader *input, call_request *call) {
    uint8_t variant = next_byte(input) % 24u;
    if (variant == 1u) call->ticket.tool = CALL_TOOL_MAX + 1u;
    if (variant == 2u) call->ticket.caller = 0;
    if (variant == 3u) call->address.slot = CALL_SLOT_MAX + 1u;
    if (variant == 4u) call->address.system = 0;
    if (variant == 5u) call->ticket.person = 0;
    if (variant == 6u) call->ticket.person = UINT32_MAX;
    if (variant == 7u) call->args_bytes = CALL_ARGS_MAX;
}

static void shape_entry(reader *input, money_ledger_add *add) {
    static const uint8_t shapes[][4] = {
        {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_INCOME, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_BOTH},
        {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_EXPENSE, LEDGER_SHARED_CATEGORY_SUPPLIES, LEDGER_SHARED_TILL_NONE},
        {LEDGER_SHARED_IN, LEDGER_SHARED_KIND_OPENING, LEDGER_SHARED_CATEGORY_OPERATIONS, LEDGER_SHARED_TILL_NONE},
        {LEDGER_SHARED_OUT, LEDGER_SHARED_KIND_CORRECTION, LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION, 0},
    };
    uint8_t variant = next_byte(input) % 6u;
    if (variant < 4u) {
        add->direction = shapes[variant][0];
        add->kind = shapes[variant][1];
        add->category = shapes[variant][2];
        add->till = shapes[variant][3];
        return;
    }
    add->direction = next_byte(input);
    add->kind = next_byte(input);
    add->category = next_byte(input);
    add->till = next_byte(input);
}

static uint8_t pick_flags(reader *input, uint8_t usual) {
    uint8_t variant = next_byte(input) % 4u;
    if (variant == 0u) return 0;
    if (variant == 1u) return usual;
    return variant == 2u ? next_byte(input) : (uint8_t)(usual | LEDGER_SHARED_FLAG_PROVISIONAL);
}

static bench_entry pick_entry(reader *input) {
    const money_ledger_shared_ledger *ledger = bench_ledger();
    bench_entry entry = bench_cash(LEDGER_SHARED_IN, pick_cents(input), pick_night(input));
    shape_entry(input, &entry.add);
    entry.add.replaces = next_byte(input) % 2u == 0u ? 0u : pick_u32(input, ledger->n_entries, LEDGER_SHARED_ENTRIES_CAP);
    entry.add.flags = pick_flags(input, LEDGER_SHARED_FLAG_BEFORE_COUNT);
    fill_text(input, texts.counterparty, LEDGER_SHARED_COUNTERPARTY_MAX);
    fill_text(input, texts.note, LEDGER_SHARED_NOTE_MAX);
    entry.counterparty = texts.counterparty;
    entry.note = texts.note;
    mutate_call(input, &entry.add.call);
    return entry;
}

static bench_count pick_count(reader *input) {
    bench_count count = bench_counting(pick_night(input), pick_cents(input), next_byte(input) % 2u == 0u);
    uint8_t variant = next_byte(input) % 5u;
    count.count.flags = (uint8_t)(count.count.flags | pick_flags(input, LEDGER_SHARED_COUNT_HAS_PIECES));
    if (variant == 1u) count.count.coins_cents = count.count.counted_cents;
    if (variant == 2u) count.count.pieces[next_byte(input) % LEDGER_SHARED_DENOMINATIONS] = (uint16_t)next_u32(input);
    if (variant == 3u) count.count.coins_cents = pick_cents(input);
    if (variant == 4u) count.count.counted_cents = (int32_t)(money_ledger_shared_balance(bench_ledger()) + pick_cents(input) % 3);
    fill_text(input, texts.note, LEDGER_SHARED_NOTE_MAX);
    count.note = texts.note;
    mutate_call(input, &count.count.call);
    return count;
}

static void pick_void(reader *input) {
    uint32_t entries = bench_ledger()->n_entries;
    bench_void voiding = bench_voiding(pick_u32(input, entries == 0u ? 1u : entries, LEDGER_SHARED_ENTRIES_CAP), NULL);
    voiding.voiding.flags = pick_flags(input, LEDGER_SHARED_FLAG_BEFORE_COUNT);
    fill_text(input, texts.counterparty, LEDGER_SHARED_REASON_MAX);
    voiding.reason = texts.counterparty;
    mutate_call(input, &voiding.voiding.call);
    bench_void_record(&voiding, &record);
}

static void spoil_record(reader *input) {
    uint8_t variant = next_byte(input) % 16u;
    if (variant == 1u && record.length < BENCH_RECORD_BYTES) record.length++;
    if (variant == 2u && record.length > 0u) record.length--;
    if (variant == 3u) record.bytes[record.length - 1u - next_byte(input) % 8u] = next_byte(input);
}

static void pick_request(reader *input) {
    uint8_t kind = next_byte(input) % 3u;
    bench_entry entry;
    bench_count count;
    if (kind == 0u) {
        entry = pick_entry(input);
        bench_entry_record(&entry, &record);
    } else if (kind == 1u) {
        pick_void(input);
    } else {
        count = pick_count(input);
        bench_count_record(&count, &record);
    }
    if (!kit_mode) spoil_record(input);
}

static void compare_outputs(void) {
    require(ledger_bench_outputs() == predicted.count);
    for (uint32_t index = 0; index < predicted.count; index++) {
        const bench_record *expected = &predicted.record[index];
        require(bench_output_at(index, &seen));
        require(seen.kind == expected->kind && seen.length == expected->length);
        require(memcmp(seen.bytes, expected->bytes, seen.length) == 0);
    }
}

static void run_request(reader *input) {
    int64_t time_us = pick_time(input);
    evtest_rc sent;
    pick_request(input);
    model_handle(bench_ledger(), &record, time_us, &predicted);
    ledger_bench_at(time_us);
    sent = ledger_bench_send(&record);
    if (kit_mode && sent != EVTEST_OK) return;
    require(sent == EVTEST_OK);
    compare_outputs();
}

static void stored_entry(reader *input, bench_record *fact_record) {
    bench_entry entry = pick_entry(input);
    bench_fact fact = {.entry = pick_u32(input, bench_ledger()->n_entries + 1u, LEDGER_SHARED_ENTRIES_CAP),
                       .flags = next_byte(input), .text_missing = next_byte(input) % 3u,
                       .import_key = next_u32(input)};
    entry.add.night = pick_night(input);
    bench_entry_fact(&entry, &fact, fact_record);
}

static void stored_count(reader *input, bench_record *fact_record) {
    bench_count count = pick_count(input);
    bench_fact fact = {.entry = pick_u32(input, bench_ledger()->n_counts + 1u, LEDGER_SHARED_COUNTS_CAP),
                       .flags = next_byte(input), .text_missing = next_byte(input) % 3u,
                       .correction_entry = pick_u32(input, bench_ledger()->n_entries + 1u, LEDGER_SHARED_ENTRIES_CAP)};
    fact.book_cents = next_byte(input) % 2u == 0u ? INT64_MAX : (int64_t)pick_cents(input) * 4096;
    bench_count_fact(&count, &fact, fact_record);
}

static void stored_fact(reader *input) {
    static bench_record fact_record;
    uint8_t kind = next_byte(input) % 4u;
    bool stored = next_byte(input) % 2u == 0u;
    if (kind <= 1u) stored_entry(input, &fact_record);
    if (kind == 2u) stored_count(input, &fact_record);
    if (kind == 3u) {
        fill_text(input, texts.counterparty, LEDGER_SHARED_REASON_MAX);
        bench_void_fact(pick_u32(input, bench_ledger()->n_entries, LEDGER_SHARED_ENTRIES_CAP),
                        pick_u32(input, bench_ledger()->n_voids + 1u, LEDGER_SHARED_VOIDS_CAP), texts.counterparty,
                        &fact_record);
    }
    ledger_bench_at(pick_time(input));
    (void)money_ledger_bench_fold(&fact_record, stored);
}

static uint32_t pick_pool(reader *input) {
    uint8_t variant = next_byte(input) % 4u;
    if (variant == 0u) return pick_u32(input, LEDGER_SHARED_TEXT_POOL - 1u, LEDGER_SHARED_TEXT_POOL);
    return LEDGER_SHARED_TEXT_POOL - next_byte(input) % 64u;
}

static void preset_counters(reader *input) {
    uint8_t choice = next_byte(input);
    preset = *bench_ledger();
    if ((choice & 1u) != 0u) bench_fill(&preset, LEDGER_SHARED_ENTRIES_CAP - next_byte(input) % 2u, pick_cents(input));
    if ((choice & 2u) != 0u) preset.pool_used = pick_pool(input);
    if ((choice & 4u) != 0u) preset.n_entries = pick_u32(input, preset.n_entries, LEDGER_SHARED_ENTRIES_CAP);
    if ((choice & 8u) != 0u) preset.n_counts = pick_u32(input, LEDGER_SHARED_COUNTS_CAP - 1u, LEDGER_SHARED_COUNTS_CAP);
    if ((choice & 16u) != 0u) preset.n_voids = pick_u32(input, LEDGER_SHARED_VOIDS_CAP - 1u, LEDGER_SHARED_VOIDS_CAP);
    if ((choice & 32u) != 0u) preset.order[next_u32(input) % LEDGER_SHARED_LINES_CAP] = (uint16_t)next_u32(input);
    require(ledger_bench_preset(&preset) || kit_mode);
}

static void refold_case(void) {
    kept = *bench_ledger();
    require(evtest_kit_refold(money_ledger_bench_kit()) == EVTEST_OK);
    require(memcmp(bench_ledger(), &kept, sizeof kept) == 0);
}

static uint32_t input_hash(const uint8_t *data, size_t size) {
    uint32_t hash = fnv_basis;
    for (size_t place = 0; place < size; place++) hash = (hash ^ data[place]) * fnv_prime;
    return hash;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader input = {data, size, 0};
    uint8_t header = next_byte(&input);
    uint32_t stored = next_byte(&input) % (STORED_MAX + 1u);
    kit_mode = input_hash(data, size) % KIT_ONE_IN == 0u;
    require(kit_mode ? bench_open() : ledger_bench_open_direct());
    for (uint32_t index = 0; index < stored; index++) stored_fact(&input);
    if ((header & 0x10u) != 0u) preset_counters(&input);
    for (uint32_t index = 0; index <= (uint32_t)(header >> 6) % REQUESTS_MAX; index++) run_request(&input);
    if (kit_mode) refold_case();
    return 0;
}

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/money/sales/tests/sales_fuzz_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    STORED_MAX = 12,
    PUTS_MAX = 4,
    KIT_ONE_IN = 128,
    KIT_PICK = 7,
    KIT_STORED_MAX = 2,
    KIT_PUTS_MAX = 2,
    KEPT_MAX = 6,
    HOUR_S = 3600,
    FEW_NIGHTS = 8,
    NOISE_BYTES = 4096
};

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t place;
    bool kit;
    bool building;
} reader;

static money_sales_shared_sales image;
static uint8_t noise[NOISE_BYTES];
static money_sales_shared_sales actual;
static money_sales_shared_sales after;
static direct_sink predicted;
static direct_sink sink;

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

static const money_sales_shared_sales *current(const reader *input) {
    if (input->building) return &image;
    return input->kit ? bench_part() : &actual;
}

static int32_t pick_night(reader *input) {
    static const int32_t edges[] = {MONEY_NIGHT_MIN - 1, MONEY_NIGHT_MIN, MONEY_NIGHT_MAX, MONEY_NIGHT_MAX + 1,
                                    INT32_MIN, INT32_MAX, 0, -1};
    const money_sales_shared_sales *part = current(input);
    uint32_t used = part->n_nights < MONEY_SALES_SHARED_NIGHTS_CAP ? part->n_nights : MONEY_SALES_SHARED_NIGHTS_CAP;
    uint8_t variant = next_byte(input) % 8u;
    uint32_t raw = next_u32(input);
    if (variant <= 1u && used > 0u) return part->nights[raw % used].night;
    if (variant == 2u) return edges[raw % 8u];
    if (variant == 3u) return (int32_t)raw;
    if (variant == 4u) return BENCH_NIGHT - 600 + (int32_t)(raw % 1200u);
    return BENCH_NIGHT - 2 + (int32_t)(raw % 5u);
}

static int32_t pick_cents(reader *input) {
    static const int32_t cents[] = {0, 1200, 3400, 150, 10000000, 10000001, -1, INT32_MIN, INT32_MAX, 4450};
    return cents[next_byte(input) % 10u];
}

static int64_t pick_time(reader *input, int32_t night) {
    static const int64_t after_start[] = {0, 1, 3599, 3600, 36000, 82799, 86399, 86400, 90000, -1};
    static const int64_t special[] = {0, -1, INT64_MIN, INT64_MAX, 1};
    uint8_t variant = next_byte(input);
    if (variant % 16u >= 12u) return special[variant % 5u];
    return bench_start(night) + after_start[variant % 10u] + (int64_t)(variant / 16u) * HOUR_S;
}

static money_sales_receipt pick_receipt(reader *input) {
    static const uint32_t identifiers[] = {1, 2, 3, 4, 5, 6, 0, UINT32_MAX};
    static const uint8_t registers[] = {1, 2, 3, 1, 2, 0, 9};
    static const uint8_t statuses[] = {2, 2, 1, 3, 2, 0, 4};
    static const uint8_t kinds[] = {1, 1, 2, 0, 3};
    money_sales_receipt receipt;
    memset(&receipt, 0, sizeof receipt);
    receipt.receipt = identifiers[next_byte(input) % 8u];
    receipt.night = pick_night(input);
    receipt.reg = registers[next_byte(input) % 7u];
    receipt.status = statuses[next_byte(input) % 7u];
    receipt.kind = kinds[next_byte(input) % 5u];
    receipt.cash_cents = pick_cents(input);
    receipt.card_cents = pick_cents(input);
    receipt.other_cents = next_byte(input) % 4u == 0u ? pick_cents(input) : 0;
    receipt.tip_cents = pick_cents(input);
    receipt.complete_utc = pick_time(input, receipt.night);
    if (!input->kit && next_byte(input) % 11u == 0u) receipt.reserved[next_byte(input) % 5u] = 1;
    return receipt;
}

static int64_t pick_mark(reader *input) {
    static const int64_t extremes[] = {INT64_MIN, -1, 0, 1, INT64_MAX, 4102480799LL, 4102480800LL};
    static const int64_t offsets[] = {-1, 0, 1, 599, 600, 601};
    int64_t stored = current(input)->taken_up_to_utc;
    uint8_t variant = next_byte(input);
    uint8_t detail = next_byte(input);
    if (variant % 8u == 0u) return extremes[detail % 7u];
    if (variant % 8u == 1u && stored > 0 && stored < INT64_MAX - 601) return stored + offsets[detail % 6u];
    return bench_start(BENCH_NIGHT - 2 + (int32_t)(variant % 70u)) + offsets[detail % 6u];
}

static void preset_hours(reader *input, money_sales_shared_night *night) {
    static const int32_t cents[] = {0, 4450, -1, INT32_MIN, INT32_MAX, 1};
    static const uint16_t counts[] = {0, 1, 2, UINT16_MAX};
    uint8_t variant = next_byte(input);
    money_sales_hour *hour = &night->hours[variant % 2u][next_byte(input) % 24u];
    hour->receipts = counts[variant / 2u % 4u];
    hour->cents = cents[variant / 8u % 6u];
    hour->reserved = variant >= 240u ? 7u : 0u;
}

static void preset_night(reader *input, money_sales_shared_night *night, int32_t number) {
    static const uint8_t sources[] = {1, 1, 2, 0, 9, 1};
    static const int64_t totals[] = {0, 5, 100000000, 100000001, -1, INT64_MIN, INT64_MAX, 70000};
    uint8_t variant = next_byte(input);
    night->night = number;
    night->source = sources[variant % 6u];
    night->bar_cents = totals[variant / 6u % 8u];
    night->door_cents = totals[next_byte(input) % 8u];
    if (variant % 3u == 0u) preset_hours(input, night);
}

static reader noise_from(reader *input) {
    uint32_t state = next_u32(input) | 1u;
    reader stream = {.data = noise, .size = sizeof noise, .place = 0, .kit = input->kit, .building = true};
    for (uint32_t index = 0; index < NOISE_BYTES; index++) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        noise[index] = (uint8_t)(state >> 24);
    }
    return stream;
}

static void preset_nights(reader *input) {
    static const uint32_t counts[] = {0, 0, 3, 8, 70, 1023, 1024, 1024};
    uint8_t choice = next_byte(input) % 8u;
    uint32_t count = counts[choice];
    int32_t first = BENCH_NIGHT - (int32_t)(count / 2u);
    reader stream = noise_from(input);
    reader *source = count > FEW_NIGHTS ? &stream : input;
    for (uint32_t index = 0; index < count; index++) preset_night(source, &image.nights[index], first + (int32_t)index);
    image.n_nights = choice == 7u ? UINT32_MAX : count;
    if (count > 1u && next_byte(input) % 4u == 0u) {
        uint32_t twin = next_u32(input) % (count - 1u);
        image.nights[twin + 1u].night = image.nights[twin].night;
    }
}

static void preset_kept(reader *input) {
    uint32_t count = next_byte(input) % (KEPT_MAX + 1u);
    for (uint32_t index = 0; index < count; index++) {
        money_sales_receipt receipt = pick_receipt(input);
        uint32_t slot = next_byte(input) % 3u == 0u ? next_u32(input) % MONEY_SALES_SHARED_KEPT_CAP : index;
        receipt.receipt = 1u + index % 6u;
        receipt.reserved[0] = 0;
        memcpy(&image.kept[slot], &receipt, sizeof receipt);
    }
    image.n_kept = next_byte(input) % 2u == 0u ? count : UINT32_MAX;
    image.kept_next = next_u32(input);
}

static void preset_marks(reader *input) {
    static const int64_t marks[] = {0, INT64_MIN, INT64_MAX, -1, 1798000000, 1797000000};
    static const int32_t frozen[] = {0, INT32_MIN, INT32_MAX, BENCH_NIGHT, MONEY_NIGHT_MIN, MONEY_NIGHT_MAX};
    uint8_t variant = next_byte(input);
    image.taken_up_to_utc = marks[variant % 6u];
    if (variant % 6u >= 4u) image.taken_up_to_utc = bench_start(BENCH_NIGHT - 3 + (int32_t)(variant / 6u % 6u));
    image.frozen_up_to_night = frozen[next_byte(input) % 6u];
    image.n_rejected = next_byte(input) % 2u == 0u ? 0u : UINT32_MAX;
}

static void build_image(reader *input) {
    memset(&image, 0, sizeof image);
    preset_nights(input);
    preset_marks(input);
    preset_kept(input);
}

static void fold_stored(reader *input, uint16_t kind, const void *bytes, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = INT64_MIN, .stored = true};
    if (input->kit) {
        require(evtest_kit_fold(sales_bench_kit(), &event) == EVTEST_OK);
    } else {
        direct_fold(&actual, kind, bytes, length);
    }
}

static void stored_fact(reader *input) {
    static const int64_t totals[] = {0, 5, 100000000, 100000001, -1, INT64_MIN, INT64_MAX};
    uint8_t kind = next_byte(input) % 5u;
    money_sales_receipt receipt = pick_receipt(input);
    money_sales_night_totals night_totals = sales_bench_totals_of(receipt.night, totals[next_byte(input) % 7u], totals[next_byte(input) % 7u]);
    money_sales_mark mark = {.up_to_utc = pick_mark(input)};
    money_sales_rejected rejected = {.receipt = receipt.receipt, .night = receipt.night, .command = 1, .reason = next_byte(input)};
    receipt.reserved[0] = 0;
    receipt.reserved[1] = 0;
    receipt.reserved[2] = 0;
    receipt.reserved[3] = 0;
    receipt.reserved[4] = 0;
    if (kind == 0u) fold_stored(input, MONEY_SALES_RECEIPT_SET, &receipt, sizeof receipt);
    if (kind == 1u) fold_stored(input, MONEY_SALES_NIGHT_TOTALS_SET, &night_totals, sizeof night_totals);
    if (kind == 2u) fold_stored(input, MONEY_SALES_NIGHT_TOTALS_DROPPED, &night_totals, sizeof night_totals);
    if (kind == 3u) fold_stored(input, MONEY_SALES_TAKEN_UP_TO, &mark, sizeof mark);
    if (kind == 4u) fold_stored(input, MONEY_SALES_REJECTED, &rejected, sizeof rejected);
}

static void compare_kit_outputs(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    require(evtest_output_count(&sales_bench_kit()->bench) == predicted.commits);
    for (uint32_t index = 0; index < predicted.commits; index++) {
        require(evtest_output(&sales_bench_kit()->bench, index, &head, &payload));
        require(head.kind == predicted.kinds[index] && head.len == predicted.lengths[index]);
        require(memcmp(payload, predicted.bytes[index], head.len) == 0);
    }
}

static void run_kit(const money_sales_receipt *receipt, bool mark_step, int64_t up_to_utc) {
    if (mark_step) {
        fmodel_mark(bench_part(), up_to_utc, &predicted, &after);
        require(sales_bench_mark(up_to_utc) == EVTEST_OK);
    } else {
        sales_fmodel_put(bench_part(), receipt, &predicted, &after);
        require(sales_bench_put(receipt) == EVTEST_OK);
    }
    compare_kit_outputs();
    require(memcmp(bench_part(), &after, sizeof after) == 0);
}

static void run_direct(const money_sales_receipt *receipt, bool mark_step, int64_t up_to_utc) {
    if (mark_step) {
        fmodel_mark(&actual, up_to_utc, &predicted, &after);
        direct_mark(&actual, up_to_utc, &sink);
    } else {
        sales_fmodel_put(&actual, receipt, &predicted, &after);
        direct_put(&actual, receipt, &sink);
    }
    require(fmodel_same_outputs(&predicted, &sink));
    require(direct_outputs_valid(&sink));
    direct_fold_outputs(&actual, &sink);
    require(memcmp(&actual, &after, sizeof after) == 0);
}

static void run_one(reader *input) {
    bool mark_step = next_byte(input) % 3u == 0u;
    money_sales_receipt receipt = pick_receipt(input);
    int64_t up_to_utc = pick_mark(input);
    if (input->kit) {
        run_kit(&receipt, mark_step, up_to_utc);
    } else {
        run_direct(&receipt, mark_step, up_to_utc);
    }
}

static void start(reader *input) {
    input->building = true;
    build_image(input);
    input->building = false;
    if (input->kit) {
        require(sales_bench_open());
        require(sales_bench_preset(&image));
    } else {
        memcpy(&actual, &image, sizeof actual);
    }
}

static bool kit_input(const uint8_t *data, size_t size) {
    uint32_t hash = 2166136261u;
    for (size_t index = 0; index < size; index++) hash = (hash ^ data[index]) * 16777619u;
    return hash % KIT_ONE_IN == KIT_PICK;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader input = {.data = data, .size = size, .place = 0, .kit = false, .building = false};
    uint32_t stored = next_byte(&input) % (STORED_MAX + 1u);
    uint32_t puts = 1u + next_byte(&input) % PUTS_MAX;
    input.kit = kit_input(data, size);
    if (input.kit) {
        stored %= KIT_STORED_MAX + 1u;
        puts = 1u + (puts - 1u) % KIT_PUTS_MAX;
    }
    start(&input);
    for (uint32_t index = 0; index < stored; index++) stored_fact(&input);
    for (uint32_t index = 0; index < puts; index++) run_one(&input);
    if (input.kit) {
        memcpy(&after, bench_part(), sizeof after);
        require(evtest_kit_refold(sales_bench_kit()) == EVTEST_OK);
        require(memcmp(bench_part(), &after, sizeof after) == 0);
    }
    return 0;
}

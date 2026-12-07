#include "lib/view/words/tests/kit.h"

#include <string.h>

enum {
    KIT_CELL_BYTES = 4096,
    KIT_TEXT_BYTES = 4096,
    KIT_RANDOM_INPUTS = 65536,
    KIT_STRIDE_S = 36037,
    KIT_SECONDS_DAY = 86400
};

const int64_t kit_last_noon_utc = 7258107599;
const int64_t kit_last_day_utc = (int64_t)WORDS_LAST_DAY * KIT_SECONDS_DAY;
const int64_t kit_last_local_utc = ((int64_t)WORDS_LAST_DAY + 1) * KIT_SECONDS_DAY - 1 - KIT_BASE_OFFSET_S;
const int64_t kit_last_utc = ((int64_t)WORDS_LAST_DAY + 1) * KIT_SECONDS_DAY - 1;

static unsigned char kit_tail[KIT_CELL_BYTES];
static char kit_storage[KIT_TEXT_BYTES];
static char kit_first[KIT_TEXT_BYTES];
static rows kit_builder;
static int64_t kit_numbers[KIT_INPUTS_MAX];

rows *kit_begin(void) {
    memset(kit_tail, 0, sizeof kit_tail);
    kit_builder = (rows){.bytes = kit_tail, .capacity = sizeof kit_tail};
    rows_begin(&kit_builder, 1);
    return &kit_builder;
}

const char *kit_end(void) {
    core_buf_t text;
    if (!core_buf_init(&text, kit_storage, sizeof kit_storage)) return "(no buffer)";
    if (kit_builder.overflow) return "(overflow)";
    if (rows_render(kit_tail, kit_builder.used, &text) != ROWS_RENDERED) return "(not rendered)";
    return core_buf_cstr(&text);
}

size_t kit_cells_bytes(void) {
    return kit_builder.used;
}

const unsigned char *kit_cells(void) {
    return kit_tail;
}

bool words_kit_same(kit_writer model, kit_writer library, const kit_input *input) {
    model(kit_begin(), input);
    strncpy(kit_first, kit_end(), sizeof kit_first - 1);
    library(kit_begin(), input);
    return strcmp(kit_first, kit_end()) == 0;
}

uint64_t kit_next(uint64_t *state) {
    uint64_t value = *state;
    value ^= value << 13;
    value ^= value >> 7;
    value ^= value << 17;
    *state = value;
    return value;
}

static size_t kit_put_edges(const int64_t *edges, size_t edge_count, size_t used) {
    for (size_t index = 0; index < edge_count && used < KIT_INPUTS_MAX; index++) {
        for (int64_t step = -2; step <= 2 && used < KIT_INPUTS_MAX; step++) {
            int64_t edge = edges[index];
            if ((step < 0 && edge < INT64_MIN - step) || (step > 0 && edge > INT64_MAX - step)) continue;
            kit_numbers[used++] = edge + step;
        }
    }
    return used;
}

static size_t kit_put_random(uint64_t seed, int64_t first, uint64_t span, size_t used) {
    uint64_t state = seed;
    for (size_t index = 0; index < KIT_RANDOM_INPUTS && used < KIT_INPUTS_MAX; index++) {
        uint64_t value = kit_next(&state);
        kit_numbers[used++] = span == 0 ? (int64_t)value : first + (int64_t)(value % span);
    }
    return used;
}

const int64_t *kit_days(size_t *count) {
    static const int64_t edges[] = {INT64_MIN, INT32_MIN, -1, 0, 10957, 19723, 47481, WORDS_LAST_DAY, INT32_MAX, INT64_MAX};
    size_t used = kit_put_edges(edges, sizeof edges / sizeof edges[0], 0);
    for (int64_t day = -100; day <= (int64_t)WORDS_LAST_DAY + 100 && used < KIT_INPUTS_MAX; day += 3) kit_numbers[used++] = day;
    used = kit_put_random(0x9E3779B97F4A7C15u, INT32_MIN, (uint64_t)UINT32_MAX + 1u, used);
    *count = used;
    return kit_numbers;
}

const int64_t *kit_instants(size_t *count) {
    const int64_t edges[] = {INT64_MIN, -1, 0, 1711846800, 1729990800, kit_last_day_utc, kit_last_noon_utc,
                             kit_last_local_utc, kit_last_utc, INT64_MAX};
    size_t used = kit_put_edges(edges, sizeof edges / sizeof edges[0], 0);
    for (int64_t utc = -KIT_SECONDS_DAY; utc <= kit_last_utc + KIT_SECONDS_DAY && used < KIT_INPUTS_MAX; utc += KIT_STRIDE_S) {
        kit_numbers[used++] = utc;
    }
    used = kit_put_random(0xD1B54A32D192ED03u, -KIT_SECONDS_DAY, (uint64_t)kit_last_utc + 2u * KIT_SECONDS_DAY, used);
    *count = used;
    return kit_numbers;
}

const int64_t *kit_amounts(size_t *count) {
    static const int64_t edges[] = {INT64_MIN, -195583, -100, -1, 0, 1, 99, 100, 195583, INT64_MAX};
    size_t used = kit_put_edges(edges, sizeof edges / sizeof edges[0], 0);
    used = kit_put_random(0x94D049BB133111EBu, -1000000, 2000001u, used);
    used = kit_put_random(0xBF58476D1CE4E5B9u, 0, 0, used);
    *count = used;
    return kit_numbers;
}

size_t kit_differ(kit_writer model, kit_writer library, const int64_t *numbers, size_t count) {
    size_t differing = 0;
    kit_input input = {0};
    for (size_t index = 0; index < count; index++) {
        input.number = numbers[index];
        differing += words_kit_same(model, library, &input) ? 0u : 1u;
    }
    return differing;
}

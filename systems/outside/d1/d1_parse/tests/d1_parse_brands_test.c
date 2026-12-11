#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

static _Alignas(8) unsigned char record[sizeof(d1_brands_set) + 9 * sizeof(d1_brand_row)];

static d1_brand_row row_of(uint8_t number) {
    d1_brand_row row;
    memset(&row, 0, sizeof row);
    memset(row.outside, number, sizeof row.outside);
    row.brand = number;
    row.name_bytes = 1;
    row.url_bytes = 2;
    row.name[0] = (char)('A' + number);
    row.url[0] = 'u';
    row.url[1] = (char)('0' + number);
    return row;
}

static uint32_t put_record(uint8_t count, uint8_t records) {
    d1_brands_set fixed = {.count = count};
    memset(record, 0, sizeof record);
    memcpy(record, &fixed, sizeof fixed);
    for (uint8_t index = 0; index < records; index++) {
        d1_brand_row row = row_of((uint8_t)(index + 1u));
        memcpy(record + sizeof fixed + sizeof row * index, &row, sizeof row);
    }
    return (uint32_t)(sizeof fixed + sizeof(d1_brand_row) * records);
}

static const d1_parse_brands *brands_now(void) {
    return evtest_state(&d1_parse_bench_kit()->bench, "d1.brands", NULL);
}

static void t_a_brands_set_becomes_the_brands_selector(ctest_t *test) {
    d1_brand_row third = row_of(3);
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_I64(test, d1_parse_bench_fold(D1_BRANDS_SET, record, put_record(3, 3), true), EVTEST_OK);
    CHECK(test, brands_now() != NULL);
    if (brands_now() == NULL) return;
    CHECK_EQ_U64(test, brands_now()->count, 3);
    CHECK(test, memcmp(&brands_now()->brand[2], &third, sizeof third) == 0);
    CHECK_EQ_U64(test, brands_now()->brand[3].brand, 0);
}

static void t_a_later_brands_set_replaces_every_brand(ctest_t *test) {
    static d1_parse_brands zero;
    memset(&zero, 0, sizeof zero);
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_I64(test, d1_parse_bench_fold(D1_BRANDS_SET, record, put_record(8, 8), true), EVTEST_OK);
    CHECK_EQ_I64(test, d1_parse_bench_fold(D1_BRANDS_SET, record, put_record(0, 0), true), EVTEST_OK);
    CHECK(test, brands_now() != NULL && memcmp(brands_now(), &zero, sizeof zero) == 0);
}

static void t_a_refold_of_the_log_gives_the_same_brands(ctest_t *test) {
    static d1_parse_brands folded;
    static d1_parse_brands expected;
    d1_brands_set fixed;
    uint32_t length = put_record(8, 8);
    CHECK(test, d1_parse_bench_open());
    CHECK_EQ_I64(test, d1_parse_bench_fold(D1_BRANDS_SET, record, length, true), EVTEST_OK);
    CHECK(test, brands_now() != NULL);
    if (brands_now() == NULL) return;
    folded = *brands_now();
    CHECK_EQ_I64(test, evtest_kit_refold(d1_parse_bench_kit()), EVTEST_OK);
    CHECK(test, memcmp(brands_now(), &folded, sizeof folded) == 0);
    memcpy(&fixed, record, sizeof fixed);
    d1_parse_brands_from(&fixed, (ev_bytes){.bytes = record + sizeof fixed, .len = length - (uint32_t)sizeof fixed}, &expected);
    CHECK(test, memcmp(&expected, &folded, sizeof folded) == 0);
}

static void t_the_count_is_cut_to_the_records_held_and_to_eight(ctest_t *test) {
    static d1_parse_brands brands;
    d1_brands_set fixed = {.count = 255};
    put_record(0, 9);
    d1_parse_brands_from(&fixed, (ev_bytes){.bytes = record + 8, .len = 2 * sizeof(d1_brand_row)}, &brands);
    CHECK_EQ_U64(test, brands.count, 2);
    CHECK_EQ_U64(test, brands.brand[1].brand, 2);
    CHECK_EQ_U64(test, brands.brand[2].brand, 0);
    d1_parse_brands_from(&fixed, (ev_bytes){.bytes = record + 8, .len = 9 * sizeof(d1_brand_row)}, &brands);
    CHECK_EQ_U64(test, brands.count, 8);
    CHECK_EQ_U64(test, brands.brand[7].brand, 8);
    d1_parse_brands_from(&fixed, (ev_bytes){.bytes = NULL, .len = 96}, &brands);
    CHECK_EQ_U64(test, brands.count, 0);
    fixed.count = 2;
    d1_parse_brands_from(&fixed, (ev_bytes){.bytes = record + 8, .len = 2 * sizeof(d1_brand_row) - 1u}, &brands);
    CHECK_EQ_U64(test, brands.count, 1);
    CHECK_EQ_U64(test, brands.brand[1].brand, 0);
}

CTEST_SUITE("d1_parse_brands",
            {"a_brands_set_becomes_the_brands_selector", t_a_brands_set_becomes_the_brands_selector},
            {"a_later_brands_set_replaces_every_brand", t_a_later_brands_set_replaces_every_brand},
            {"a_refold_of_the_log_gives_the_same_brands", t_a_refold_of_the_log_gives_the_same_brands},
            {"the_count_is_cut_to_the_records_held_and_to_eight", t_the_count_is_cut_to_the_records_held_and_to_eight})

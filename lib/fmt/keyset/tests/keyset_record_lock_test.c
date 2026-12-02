#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/keyset/keyset.h"

enum {
    KID_LEN_AT = 0,
    RESERVED_AT = 1,
    KID_AT = 8,
    N_LEN_AT = 136,
    KEY_RESERVED_AT = 138,
    EXPONENT_AT = 140,
    MODULUS_AT = 144,
    RECORD_END = 656,
    STORE_BYTES = 2640,
    STORE_KEYS_AT = 16,
    MODULUS_LEN = 0x0203,
    EXPONENT = 0x04050607,
    STARTED_UTC = 1764964800
};

static keyset_key_t g_record;
static keyset_key_t g_second;
static keyset_key_t g_back;
static uint8_t g_image[KEYSET_KEY_RECORD_BYTES + 1];
static keyset_store_t g_store;
static uint8_t g_store_image[sizeof(keyset_store_t)];

static void fill_record(keyset_key_t *record) {
    memset(record, 0xEE, sizeof *record);
    record->kid_len = 0x81;
    memset(record->reserved, 0, sizeof record->reserved);
    for (size_t index = 0; index < KEYSET_KID_BYTES; index++) {
        record->kid[index] = (char)(0x21 + index % 0x5E);
    }
    record->key.n_len = MODULUS_LEN;
    record->key.reserved[0] = 0x11;
    record->key.reserved[1] = 0x12;
    record->key.e = EXPONENT;
    for (size_t index = 0; index < RS256_MODULUS_MAX_BYTES; index++) {
        record->key.n[index] = (uint8_t)(index * 7 + 1);
    }
}

static void t_the_key_record_is_656_bytes_aligned_to_4(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(keyset_key_t), RECORD_END);
    CHECK_EQ_U64(test, KEYSET_KEY_RECORD_BYTES, RECORD_END);
    CHECK_EQ_U64(test, _Alignof(keyset_key_t), 4);
    CHECK_EQ_U64(test, sizeof(rs256_key_t), RECORD_END - N_LEN_AT);
}

static void t_every_field_of_the_key_record_has_its_fixed_offset(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(keyset_key_t, kid_len), KID_LEN_AT);
    CHECK_EQ_U64(test, offsetof(keyset_key_t, reserved), RESERVED_AT);
    CHECK_EQ_U64(test, offsetof(keyset_key_t, kid), KID_AT);
    CHECK_EQ_U64(test, offsetof(keyset_key_t, key), N_LEN_AT);
    CHECK_EQ_U64(test, offsetof(keyset_key_t, key.n_len), N_LEN_AT);
    CHECK_EQ_U64(test, offsetof(keyset_key_t, key.reserved), KEY_RESERVED_AT);
    CHECK_EQ_U64(test, offsetof(keyset_key_t, key.e), EXPONENT_AT);
    CHECK_EQ_U64(test, offsetof(keyset_key_t, key.n), MODULUS_AT);
}

static void t_the_bytes_of_a_filled_record_are_its_fields_in_order(ctest_t *test) {
    uint8_t *image = g_image;
    fill_record(&g_record);
    memcpy(image, &g_record, sizeof g_record);
    CHECK_EQ_U64(test, image[KID_LEN_AT], 0x81);
    for (size_t index = RESERVED_AT; index < KID_AT; index++) {
        CHECK_EQ_U64(test, image[index], 0);
    }
    for (size_t index = 0; index < KEYSET_KID_BYTES; index++) {
        CHECK_EQ_U64(test, image[KID_AT + index], 0x21 + index % 0x5E);
    }
    CHECK_EQ_U64(test, image[N_LEN_AT], 0x03);
    CHECK_EQ_U64(test, image[N_LEN_AT + 1], 0x02);
    CHECK_EQ_U64(test, image[KEY_RESERVED_AT], 0x11);
    CHECK_EQ_U64(test, image[KEY_RESERVED_AT + 1], 0x12);
    CHECK_EQ_U64(test, image[EXPONENT_AT], 0x07);
    CHECK_EQ_U64(test, image[EXPONENT_AT + 1], 0x06);
    CHECK_EQ_U64(test, image[EXPONENT_AT + 2], 0x05);
    CHECK_EQ_U64(test, image[EXPONENT_AT + 3], 0x04);
    for (size_t index = 0; index < RS256_MODULUS_MAX_BYTES; index++) {
        CHECK_EQ_U64(test, image[MODULUS_AT + index], (uint8_t)(index * 7 + 1));
    }
}

static void t_no_byte_of_the_record_is_left_to_padding(ctest_t *test) {
    keyset_key_t *first = &g_record;
    keyset_key_t *second = &g_second;
    fill_record(first);
    memset(second, 0x33, sizeof *second);
    second->kid_len = first->kid_len;
    memcpy(second->reserved, first->reserved, sizeof second->reserved);
    memcpy(second->kid, first->kid, sizeof second->kid);
    second->key.n_len = first->key.n_len;
    memcpy(second->key.reserved, first->key.reserved, sizeof second->key.reserved);
    second->key.e = first->key.e;
    memcpy(second->key.n, first->key.n, sizeof second->key.n);
    CHECK_EQ_MEM(test, first, sizeof *first, second, sizeof *second);
}

static void t_a_record_read_back_with_memcpy_is_the_same_record(ctest_t *test) {
    fill_record(&g_record);
    memcpy(g_image + 1, &g_record, sizeof g_record);
    memcpy(&g_back, g_image + 1, sizeof g_back);
    CHECK_EQ_U64(test, g_back.kid_len, g_record.kid_len);
    CHECK_EQ_MEM(test, g_back.kid, sizeof g_back.kid, g_record.kid, sizeof g_record.kid);
    CHECK_EQ_U64(test, g_back.key.n_len, MODULUS_LEN);
    CHECK_EQ_U64(test, g_back.key.e, EXPONENT);
    CHECK_EQ_MEM(test, g_back.key.n, sizeof g_back.key.n, g_record.key.n, sizeof g_record.key.n);
    CHECK_EQ_MEM(test, &g_back, sizeof g_back, &g_record, sizeof g_record);
}

static void t_the_store_holds_four_records_after_16_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(keyset_store_t), STORE_BYTES);
    CHECK_EQ_U64(test, offsetof(keyset_store_t, n_keys), 0);
    CHECK_EQ_U64(test, offsetof(keyset_store_t, reserved), 4);
    CHECK_EQ_U64(test, offsetof(keyset_store_t, fetched_utc), 8);
    CHECK_EQ_U64(test, offsetof(keyset_store_t, key), STORE_KEYS_AT);
    CHECK_EQ_U64(test, STORE_KEYS_AT + KEYSET_KEYS_CAP * KEYSET_KEY_RECORD_BYTES, STORE_BYTES);
    CHECK_EQ_U64(test, sizeof(keyset_session_t), STORE_BYTES);
}

static void t_the_store_bytes_are_its_fields_in_order(ctest_t *test) {
    uint8_t *image = g_store_image;
    memset(&g_store, 0, sizeof g_store);
    g_store.n_keys = 3;
    g_store.fetched_utc = STARTED_UTC;
    fill_record(&g_store.key[2]);
    memcpy(image, &g_store, sizeof g_store);
    CHECK_EQ_U64(test, image[0], 3);
    CHECK_EQ_U64(test, image[8], STARTED_UTC & 0xFF);
    CHECK_EQ_U64(test, image[STORE_KEYS_AT + 2 * KEYSET_KEY_RECORD_BYTES], 0x81);
    CHECK_EQ_U64(test, image[STORE_KEYS_AT + 2 * KEYSET_KEY_RECORD_BYTES + EXPONENT_AT], 0x07);
}

static void t_the_argument_records_keep_their_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(keyset_doc_stats_t), 4);
    CHECK_EQ_U64(test, sizeof(keyset_fetch_arg_t), KEYSET_ARG_BYTES);
    CHECK_EQ_U64(test, sizeof(keyset_done_t), KEYSET_DONE_ARG_BYTES);
    CHECK_EQ_U64(test, offsetof(keyset_done_t, doc_rc), 3);
    CHECK_EQ_U64(test, sizeof(keyset_wanted_t), 64);
    CHECK_EQ_U64(test, offsetof(keyset_wanted_t, arg), 8);
}

CTEST_SUITE("keyset_record_lock",
            {"the_key_record_is_656_bytes_aligned_to_4", t_the_key_record_is_656_bytes_aligned_to_4},
            {"every_field_of_the_key_record_has_its_fixed_offset", t_every_field_of_the_key_record_has_its_fixed_offset},
            {"the_bytes_of_a_filled_record_are_its_fields_in_order",
             t_the_bytes_of_a_filled_record_are_its_fields_in_order},
            {"no_byte_of_the_record_is_left_to_padding", t_no_byte_of_the_record_is_left_to_padding},
            {"a_record_read_back_with_memcpy_is_the_same_record", t_a_record_read_back_with_memcpy_is_the_same_record},
            {"the_store_holds_four_records_after_16_bytes", t_the_store_holds_four_records_after_16_bytes},
            {"the_store_bytes_are_its_fields_in_order", t_the_store_bytes_are_its_fields_in_order},
            {"the_argument_records_keep_their_sizes", t_the_argument_records_keep_their_sizes})

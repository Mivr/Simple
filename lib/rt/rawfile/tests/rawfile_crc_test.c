#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"

static void t_crc32c_of_check_string_is_e3069283(ctest_t *test) {
    const char *check = "123456789";
    CHECK_EQ_U64(test, rawfile_crc32c(check, strlen(check)), 0xE3069283u);
}

static void t_crc32c_of_nothing_is_zero(ctest_t *test) {
    CHECK_EQ_U64(test, rawfile_crc32c("", 0), 0);
    CHECK_EQ_U64(test, rawfile_crc32c(NULL, 0), 0);
    CHECK_EQ_U64(test, rawfile_crc32c(NULL, 9), 0);
}

static void t_crc32c_of_32_zero_bytes_is_the_published_vector(ctest_t *test) {
    unsigned char zeros[32];
    memset(zeros, 0, sizeof zeros);
    CHECK_EQ_U64(test, rawfile_crc32c(zeros, sizeof zeros), 0x8A9136AAu);
}

static void t_crc32c_of_32_ff_bytes_is_the_published_vector(ctest_t *test) {
    unsigned char ones[32];
    memset(ones, 0xFF, sizeof ones);
    CHECK_EQ_U64(test, rawfile_crc32c(ones, sizeof ones), 0x62A8AB43u);
}

static void t_crc32c_of_ascending_bytes_is_the_published_vector(ctest_t *test) {
    unsigned char ascending[32];
    unsigned index;
    for (index = 0; index < sizeof ascending; index++) ascending[index] = (unsigned char)index;
    CHECK_EQ_U64(test, rawfile_crc32c(ascending, sizeof ascending), 0x46DD794Eu);
}

static void t_crc32c_of_descending_bytes_is_the_published_vector(ctest_t *test) {
    unsigned char descending[32];
    unsigned index;
    for (index = 0; index < sizeof descending; index++) descending[index] = (unsigned char)(sizeof descending - 1 - index);
    CHECK_EQ_U64(test, rawfile_crc32c(descending, sizeof descending), 0x113FDB5Cu);
}

static void t_crc32c_changes_with_one_flipped_bit(ctest_t *test) {
    unsigned char bytes[16];
    uint32_t before;
    memset(bytes, 0x5A, sizeof bytes);
    before = rawfile_crc32c(bytes, sizeof bytes);
    bytes[7] ^= 0x10u;
    CHECK(test, rawfile_crc32c(bytes, sizeof bytes) != before);
}

CTEST_SUITE("rawfile_crc",
            {"crc32c_of_check_string_is_e3069283", t_crc32c_of_check_string_is_e3069283},
            {"crc32c_of_nothing_is_zero", t_crc32c_of_nothing_is_zero},
            {"crc32c_of_32_zero_bytes_is_the_published_vector", t_crc32c_of_32_zero_bytes_is_the_published_vector},
            {"crc32c_of_32_ff_bytes_is_the_published_vector", t_crc32c_of_32_ff_bytes_is_the_published_vector},
            {"crc32c_of_ascending_bytes_is_the_published_vector", t_crc32c_of_ascending_bytes_is_the_published_vector},
            {"crc32c_of_descending_bytes_is_the_published_vector", t_crc32c_of_descending_bytes_is_the_published_vector},
            {"crc32c_changes_with_one_flipped_bit", t_crc32c_changes_with_one_flipped_bit})

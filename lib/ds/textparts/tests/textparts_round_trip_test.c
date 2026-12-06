#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/textparts/textparts.h"

void tpfx_reset(void);
void tpfx_add(const char *ch, size_t times);
void tpfx_add_bytes(const char *bytes, size_t n);
core_str_t tpfx_text(void);
bool tpfx_round_trip(core_str_t text);

typedef struct sample_char_t {
    const char *bytes;
    size_t len;
} sample_char_t;

static const sample_char_t SAMPLES[] = {
    {"a", 1},
    {"\0", 1},
    {"\x7F", 1},
    {"\xC2\x80", 2},
    {"\xC3\xA9", 2},
    {"\xDF\xBF", 2},
    {"\xE0\xA0\x80", 3},
    {"\xE2\x82\xAC", 3},
    {"\xED\x9F\xBF", 3},
    {"\xEE\x80\x80", 3},
    {"\xEF\xBF\xBF", 3},
    {"\xF0\x90\x80\x80", 4},
    {"\xF0\x9F\x98\x80", 4},
    {"\xF4\x8F\xBF\xBF", 4},
};

enum { N_SAMPLES = sizeof SAMPLES / sizeof SAMPLES[0] };

static uint64_t next_random(uint64_t *seed) {
    *seed = *seed * 6364136223846793005ULL + 1442695040888963407ULL;
    return *seed >> 33;
}

static void add_random_chars(uint64_t *seed, size_t n) {
    size_t k;
    for (k = 0; k < n; k++) {
        const sample_char_t *c = &SAMPLES[next_random(seed) % N_SAMPLES];
        tpfx_add_bytes(c->bytes, c->len);
    }
}

static void t_short_ascii_text_round_trips(ctest_t *t) {
    CHECK(t, tpfx_round_trip((core_str_t){"Doors open at nine.", 19}));
}

static void t_every_length_up_to_four_parts_round_trips(ctest_t *t) {
    size_t n;
    for (n = 1; n <= 4 * 52; n++) {
        tpfx_reset();
        tpfx_add("m", n);
        CHECK(t, tpfx_round_trip(tpfx_text()));
    }
}

static void t_largest_ascii_text_round_trips(ctest_t *t) {
    tpfx_reset();
    tpfx_add("z", 255 * 52);
    CHECK(t, tpfx_round_trip(tpfx_text()));
}

static void t_largest_three_byte_text_round_trips(ctest_t *t) {
    tpfx_reset();
    tpfx_add("\xE2\x82\xAC", 255 * 17);
    CHECK(t, tpfx_round_trip(tpfx_text()));
}

static void t_text_with_nul_characters_round_trips(ctest_t *t) {
    CHECK(t, tpfx_round_trip((core_str_t){"a\0b\0\0c", 6}));
}

static void t_random_mixed_texts_round_trip(ctest_t *t) {
    uint64_t seed = 0x5EED;
    size_t round;
    for (round = 0; round < 300; round++) {
        tpfx_reset();
        add_random_chars(&seed, 1 + next_random(&seed) % 700);
        CHECK(t, tpfx_round_trip(tpfx_text()));
    }
}

static void t_random_text_near_the_part_limit_round_trips_or_has_no_parts(ctest_t *t) {
    uint64_t seed = 0xBEEF;
    size_t round;
    for (round = 0; round < 12; round++) {
        tpfx_reset();
        add_random_chars(&seed, 4500 + next_random(&seed) % 2000);
        if (textparts_count(tpfx_text()) == 0) {
            CHECK(t, !tpfx_round_trip(tpfx_text()));
        } else {
            CHECK(t, tpfx_round_trip(tpfx_text()));
        }
    }
}

CTEST_SUITE("textparts_round_trip",
    {"short_ascii_text_round_trips", t_short_ascii_text_round_trips},
    {"every_length_up_to_four_parts_round_trips", t_every_length_up_to_four_parts_round_trips},
    {"largest_ascii_text_round_trips", t_largest_ascii_text_round_trips},
    {"largest_three_byte_text_round_trips", t_largest_three_byte_text_round_trips},
    {"text_with_nul_characters_round_trips", t_text_with_nul_characters_round_trips},
    {"random_mixed_texts_round_trip", t_random_mixed_texts_round_trip},
    {"random_text_near_the_part_limit_round_trips_or_has_no_parts",
        t_random_text_near_the_part_limit_round_trips_or_has_no_parts})

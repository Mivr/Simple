#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credidx.h"

enum { AGREE_WRONG = 0, AGREE_SKIPPED, AGREE_SHARED, AGREE_APART, AGREE_OUTCOMES };

enum { TEXT_ROOM = 512, PAD_BYTES = 4, PLACES = 3, AGREE_CASES = 4000, VALUE_ROOM = 80, SLICE_MOST = 24 };

static const char g_mixed[] = "FakeTok3n-not-real-0000-xyz";
static const char g_hex[] = "a0b1c2d3e4f5a6b7c8d9e0f1";
static const char g_digits[] = "31415926535897932384";
static const char *const g_alphabets[] = {"0123456789", "0123456789abcdef", "abcdef0123456789-xyz",
                                          " !#$%&'()*+,-./0123456789:;<=>?@GHIJKLMNOPQRSTUVWXYZ[]^_`abcdefghijklmnopqrstuvwxyz{|}~"};

static cred_index g_index;
static char g_text[TEXT_ROOM];

static bool slice_found(const char *secret, size_t from, size_t length, int place) {
    size_t used = 0;
    if (place > 0) {
        memset(g_text, '#', PAD_BYTES);
        used = PAD_BYTES;
    }
    memcpy(g_text + used, secret + from, length);
    used += length;
    if (place < 2) {
        memset(g_text + used, '#', PAD_BYTES);
        used += PAD_BYTES;
    }
    return cred_index_finds(&g_index, (core_str_t){g_text, used});
}

static size_t slices_found(const char *secret, size_t length) {
    size_t found = 0;
    credidx_build_one(&g_index, secret);
    for (size_t from = 0; from + length <= strlen(secret); from++) {
        for (int place = 0; place < PLACES; place++) {
            found += slice_found(secret, from, length, place) ? 1 : 0;
        }
    }
    return found;
}

static size_t slices_of(const char *secret, size_t length) {
    return (strlen(secret) - length + 1) * PLACES;
}

static void t_index_finds_a_run_at_each_class_minimum(ctest_t *test) {
    CHECK_EQ_U64(test, slices_found(g_mixed, CRED_ECHO_MIN), slices_of(g_mixed, CRED_ECHO_MIN));
    CHECK_EQ_U64(test, slices_found(g_hex, CRED_ECHO_HEX_MIN), slices_of(g_hex, CRED_ECHO_HEX_MIN));
    CHECK_EQ_U64(test, slices_found(g_digits, CRED_ECHO_DIGITS_MIN), slices_of(g_digits, CRED_ECHO_DIGITS_MIN));
    CHECK(test, slices_of(g_mixed, CRED_ECHO_MIN) == 60 && slices_of(g_digits, CRED_ECHO_DIGITS_MIN) == 27);
    credidx_build_one(&g_index, g_mixed);
    CHECK(test, credidx_finds(&g_index, g_mixed));
    CHECK(test, credidx_finds(&g_index, "FakeTok3"));
    CHECK(test, credidx_finds(&g_index, "a text that ends in 0000-xyz"));
}

static void t_index_misses_one_byte_below(ctest_t *test) {
    CHECK_EQ_U64(test, slices_found(g_mixed, CRED_ECHO_MIN - 1), 0);
    CHECK_EQ_U64(test, slices_found(g_hex, CRED_ECHO_HEX_MIN - 1), 0);
    CHECK_EQ_U64(test, slices_found(g_digits, CRED_ECHO_DIGITS_MIN - 1), 0);
    credidx_build_one(&g_index, g_mixed);
    CHECK(test, !credidx_finds(&g_index, "FakeTok"));
    CHECK(test, !credidx_finds(&g_index, "FakeTok#3n-not-#real-00#00-xyz"));
}

static void t_index_judges_a_run_by_its_own_class(ctest_t *test) {
    credidx_build_one(&g_index, "zz-12345678901-zz:abcdef012/");
    CHECK(test, !credidx_finds(&g_index, "#12345678901#"));
    CHECK(test, !credidx_finds(&g_index, "#abcdef012#"));
    CHECK(test, credidx_finds(&g_index, "#8901-zz:#"));
    CHECK(test, credidx_finds(&g_index, "#:abcdef0#"));
    CHECK(test, !credidx_finds(&g_index, "#:abcdef#"));
    credidx_build_one(&g_index, "12345678901");
    CHECK_EQ_U64(test, (uint64_t)g_index.mixed + g_index.digits, 0);
    CHECK(test, !credidx_finds(&g_index, "12345678901"));
    credidx_build_one(&g_index, "abcdef012");
    CHECK_EQ_U64(test, (uint64_t)g_index.mixed + g_index.digits, 0);
    credidx_build_one(&g_index, "zz-12345678901");
    CHECK(test, !credidx_finds(&g_index, "112345678901"));
}

static void t_index_finds_runs_where_the_classes_meet(ctest_t *test) {
    credidx_build_one(&g_index, "key=0123456789a;");
    CHECK(test, credidx_finds(&g_index, "#123456789a#"));
    CHECK(test, !credidx_finds(&g_index, "#23456789a#"));
    CHECK(test, !credidx_finds(&g_index, "#0123456789#"));
    credidx_build_one(&g_index, "abc123456789012def");
    CHECK(test, credidx_finds(&g_index, "#123456789012#"));
    CHECK(test, !credidx_finds(&g_index, "#23456789012#"));
    CHECK(test, credidx_finds(&g_index, "#c123456789#"));
    CHECK(test, !credidx_finds(&g_index, "#c12345678#"));
    credidx_build_one(&g_index, "0123456789-abcdef0123");
    CHECK(test, credidx_finds(&g_index, "#89-abcde#"));
    CHECK(test, !credidx_finds(&g_index, "#9-abcde#"));
    CHECK(test, !credidx_finds(&g_index, "#89-abcd#"));
    CHECK(test, credidx_finds(&g_index, "#abcdef0123#"));
    CHECK(test, !credidx_finds(&g_index, "#bcdef0123#"));
    credidx_build_one(&g_index, "98765432109fedcba");
    CHECK(test, credidx_finds(&g_index, "#8765432109f#"));
    CHECK(test, !credidx_finds(&g_index, "#98765432109#"));
}

static void t_index_folds_hex_case(ctest_t *test) {
    credidx_build_one(&g_index, "deadbeef00cafe1234");
    CHECK(test, credidx_finds(&g_index, "#DEADBEEF00#"));
    CHECK(test, credidx_finds(&g_index, "#00CaFe1234#"));
    credidx_build_one(&g_index, "0A1B2C3D4E5F");
    CHECK(test, credidx_finds(&g_index, "#0a1b2c3d4e#"));
    CHECK(test, !credidx_finds(&g_index, "#0a1b2c3d4#"));
    credidx_build_one(&g_index, "Fake-Token-Value");
    CHECK(test, credidx_finds(&g_index, "#FAkE-Tok#"));
    CHECK(test, credidx_finds(&g_index, "#fAkE-TokEn#"));
    CHECK(test, !credidx_finds(&g_index, "#fake-tok#"));
    credidx_build_one(&g_index, "GHIJKLMNOP");
    CHECK(test, !credidx_finds(&g_index, "ghijklmnop"));
    CHECK(test, credidx_finds(&g_index, "GHIJKLMN"));
}

static size_t windows_after_add(const char *value) {
    memset(&g_index, 0, sizeof g_index);
    cred_index_add(&g_index, credidx_view(value));
    return (size_t)g_index.mixed + g_index.digits;
}

static void t_index_holds_at_most_one_window_per_byte(ctest_t *test) {
    CHECK_EQ_U64(test, windows_after_add(g_mixed), strlen(g_mixed) - 7);
    CHECK_EQ_U64(test, windows_after_add(g_hex), strlen(g_hex) - 9);
    CHECK_EQ_U64(test, windows_after_add(g_digits), strlen(g_digits) - 11);
    CHECK_EQ_U64(test, windows_after_add("0123456789"), 0);
    CHECK_EQ_U64(test, windows_after_add("1234567"), 0);
    CHECK_EQ_U64(test, windows_after_add("12345678"), 0);
    CHECK_EQ_U64(test, windows_after_add("zzzzzzzz"), 1);
    CHECK_EQ_U64(test, windows_after_add("0123456789-abcdef0123"), 9);
    CHECK_EQ_U64(test, windows_after_add("xxxxxxxxxxxxxxxxxxxx"), 13);
    cred_index_seal(&g_index);
    CHECK_EQ_U64(test, (uint64_t)g_index.mixed + g_index.digits, 1);
    CHECK(test, credidx_all_zero(g_index.windows + 1, (CRED_INDEX_WINDOWS - 1) * sizeof g_index.windows[0]));
}

static size_t random_text(uint64_t *state, const char *alphabet, char *into, size_t most) {
    size_t letters = strlen(alphabet);
    size_t length = (size_t)(credidx_next(state) % (most + 1));
    for (size_t index = 0; index < length; index++) {
        into[index] = alphabet[credidx_next(state) % letters];
    }
    return length;
}

static size_t splice_slice(uint64_t *state, core_str_t value, size_t text_len) {
    size_t from = value.len > 0 ? (size_t)(credidx_next(state) % value.len) : 0;
    size_t length = (size_t)(credidx_next(state) % SLICE_MOST);
    size_t at = (size_t)(credidx_next(state) % (text_len + 1));
    length = length < value.len - from ? length : value.len - from;
    memmove(g_text + at + length, g_text + at, text_len - at);
    memcpy(g_text + at, value.ptr + from, length);
    return text_len + length;
}

static size_t value_minimum(core_str_t value) {
    bool decimal = true;
    bool hex = true;
    for (size_t index = 0; index < value.len; index++) {
        decimal = decimal && strchr("0123456789", value.ptr[index]) != NULL;
        hex = hex && strchr("0123456789abcdef", value.ptr[index]) != NULL;
    }
    if (decimal) {
        return CRED_ECHO_DIGITS_MIN;
    }
    return hex ? CRED_ECHO_HEX_MIN : CRED_ECHO_MIN;
}

static int agrees_once(uint64_t *state, char *value_room) {
    const char *alphabet = g_alphabets[credidx_next(state) % 4];
    core_str_t value = {value_room, random_text(state, alphabet, value_room, VALUE_ROOM)};
    size_t text_len = random_text(state, alphabet, g_text, CRED_PLAIN_TEXT_MAX - SLICE_MOST);
    bool shares;
    core_str_t text;
    text_len = splice_slice(state, value, text_len);
    text = (core_str_t){g_text, text_len};
    memset(&g_index, 0, sizeof g_index);
    cred_index_add(&g_index, value);
    cred_index_seal(&g_index);
    shares = cred_text_shares(text, value);
    if (value.len < value_minimum(value)) {
        return cred_index_finds(&g_index, text) ? AGREE_WRONG : AGREE_SKIPPED;
    }
    if (shares != cred_index_finds(&g_index, text)) {
        return AGREE_WRONG;
    }
    return shares ? AGREE_SHARED : AGREE_APART;
}

static void t_index_agrees_with_cred_text_shares(ctest_t *test) {
    uint64_t state = 0x538;
    size_t outcomes[AGREE_OUTCOMES] = {0, 0, 0, 0};
    char value_room[VALUE_ROOM];
    for (size_t round = 0; round < AGREE_CASES; round++) {
        outcomes[agrees_once(&state, value_room)]++;
    }
    CHECK_EQ_U64(test, outcomes[AGREE_WRONG], 0);
    CHECK(test, outcomes[AGREE_SHARED] > AGREE_CASES / 10);
    CHECK(test, outcomes[AGREE_APART] > AGREE_CASES / 10);
}

static void t_index_misses_a_secret_returned_in_pieces_below_the_minimum(ctest_t *test) {
    credidx_build_one(&g_index, g_mixed);
    CHECK(test, !credidx_finds(&g_index, "{\"a\":\"FakeTok\",\"b\":\"3n-not-\",\"c\":\"real-00\",\"d\":\"00-xyz\"}"));
    CHECK(test, !credidx_finds(&g_index, "FakeTok&#51;n-not-r&#101;al-000&#48;-xyz"));
    CHECK(test, !credidx_finds(&g_index, "RmFrZVRvazNuLW5vdC1yZWFsLTAwMDAteHl6"));
    CHECK(test, !credidx_finds(&g_index, "FakeTo%6B3n-not-%72eal-000%30-xyz"));
    CHECK(test, credidx_finds(&g_index, "FakeTo%6B3n-not-real-0000%2Dxyz"));
}

CTEST_SUITE("cred_index", {"index_finds_a_run_at_each_class_minimum", t_index_finds_a_run_at_each_class_minimum},
            {"index_misses_one_byte_below", t_index_misses_one_byte_below},
            {"index_judges_a_run_by_its_own_class", t_index_judges_a_run_by_its_own_class},
            {"index_finds_runs_where_the_classes_meet", t_index_finds_runs_where_the_classes_meet},
            {"index_folds_hex_case", t_index_folds_hex_case},
            {"index_holds_at_most_one_window_per_byte", t_index_holds_at_most_one_window_per_byte},
            {"index_agrees_with_cred_text_shares", t_index_agrees_with_cred_text_shares},
            {"index_misses_a_secret_returned_in_pieces_below_the_minimum",
             t_index_misses_a_secret_returned_in_pieces_below_the_minimum})

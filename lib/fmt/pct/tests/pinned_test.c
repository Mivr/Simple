/* Tests for pct.h: url_pct_encode outputs pinned before T538c (the wipe of the percent triple). The table was computed with the code
 * as it was before the wipe and committed as data: for each input and each buffer capacity, the status, the length and the text
 * that url_pct_encode leaves in the buffer (a too small buffer included). Public header only. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pct/pct.h"

typedef struct input_row {
    const char *bytes;
    size_t length;
} input_row;

static const input_row INPUTS[] = {
    {"", 0},
    {"AZaz09-._~", 10},
    {"a b+c/d", 7},
    {"\0\x01\xff\x80", 4},
    {"caf\xc3\xa9 \xe2\x82\xac", 9},
    {"100% sure?&x=1#frag", 19},
    {"~~~~\xe9", 5},
};

typedef struct result_row {
    size_t input;
    size_t capacity;
    url_status_t status;
    size_t length;
    const char *text;
} result_row;

static const result_row RESULTS[] = {
    {0, 1, URL_OK, 0, ""},
    {0, 2, URL_OK, 0, ""},
    {0, 3, URL_OK, 0, ""},
    {0, 4, URL_OK, 0, ""},
    {0, 8, URL_OK, 0, ""},
    {0, 16, URL_OK, 0, ""},
    {0, 512, URL_OK, 0, ""},
    {1, 1, URL_E_OVERFLOW, 0, ""},
    {1, 2, URL_E_OVERFLOW, 1, "A"},
    {1, 3, URL_E_OVERFLOW, 2, "AZ"},
    {1, 4, URL_E_OVERFLOW, 3, "AZa"},
    {1, 8, URL_E_OVERFLOW, 7, "AZaz09-"},
    {1, 16, URL_OK, 10, "AZaz09-._~"},
    {1, 512, URL_OK, 10, "AZaz09-._~"},
    {2, 1, URL_E_OVERFLOW, 0, ""},
    {2, 2, URL_E_OVERFLOW, 1, "a"},
    {2, 3, URL_E_OVERFLOW, 1, "a"},
    {2, 4, URL_E_OVERFLOW, 1, "a"},
    {2, 8, URL_E_OVERFLOW, 5, "a%20b"},
    {2, 16, URL_OK, 13, "a%20b%2Bc%2Fd"},
    {2, 512, URL_OK, 13, "a%20b%2Bc%2Fd"},
    {3, 1, URL_E_OVERFLOW, 0, ""},
    {3, 2, URL_E_OVERFLOW, 0, ""},
    {3, 3, URL_E_OVERFLOW, 0, ""},
    {3, 4, URL_E_OVERFLOW, 3, "%00"},
    {3, 8, URL_E_OVERFLOW, 6, "%00%01"},
    {3, 16, URL_OK, 12, "%00%01%FF%80"},
    {3, 512, URL_OK, 12, "%00%01%FF%80"},
    {4, 1, URL_E_OVERFLOW, 0, ""},
    {4, 2, URL_E_OVERFLOW, 1, "c"},
    {4, 3, URL_E_OVERFLOW, 2, "ca"},
    {4, 4, URL_E_OVERFLOW, 3, "caf"},
    {4, 8, URL_E_OVERFLOW, 6, "caf%C3"},
    {4, 16, URL_E_OVERFLOW, 15, "caf%C3%A9%20%E2"},
    {4, 512, URL_OK, 21, "caf%C3%A9%20%E2%82%AC"},
    {5, 1, URL_E_OVERFLOW, 0, ""},
    {5, 2, URL_E_OVERFLOW, 1, "1"},
    {5, 3, URL_E_OVERFLOW, 2, "10"},
    {5, 4, URL_E_OVERFLOW, 3, "100"},
    {5, 8, URL_E_OVERFLOW, 6, "100%25"},
    {5, 16, URL_E_OVERFLOW, 13, "100%25%20sure"},
    {5, 512, URL_OK, 31, "100%25%20sure%3F%26x%3D1%23frag"},
    {6, 1, URL_E_OVERFLOW, 0, ""},
    {6, 2, URL_E_OVERFLOW, 1, "~"},
    {6, 3, URL_E_OVERFLOW, 2, "~~"},
    {6, 4, URL_E_OVERFLOW, 3, "~~~"},
    {6, 8, URL_OK, 7, "~~~~%E9"},
    {6, 16, URL_OK, 7, "~~~~%E9"},
    {6, 512, URL_OK, 7, "~~~~%E9"},
};

static char STORE[600];

static void t_url_pct_encode_gives_the_pinned_result_per_input_and_capacity(ctest_t *t) {
    core_buf_t buf;
    for (size_t r = 0; r < sizeof RESULTS / sizeof RESULTS[0]; r++) {
        const result_row *row = &RESULTS[r];
        memset(STORE, 0x5a, sizeof STORE);
        CHECK(t, core_buf_init(&buf, STORE, row->capacity));
        CHECK(t, url_pct_encode(&buf, (core_str_t){INPUTS[row->input].bytes, INPUTS[row->input].length}) == row->status);
        CHECK_EQ_U64(t, core_buf_len(&buf), row->length);
        CHECK_EQ_MEM(t, core_buf_cstr(&buf), core_buf_len(&buf), row->text, strlen(row->text));
        CHECK(t, core_buf_overflow(&buf) == (row->status == URL_E_OVERFLOW));
    }
}

CTEST_SUITE("url_pct_pinned",
    {"url_pct_encode_gives_the_pinned_result_per_input_and_capacity",
     t_url_pct_encode_gives_the_pinned_result_per_input_and_capacity})

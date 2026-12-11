#include "ctest/ctest.h"
#include "tools/parity/cases/icash/iccase_windows.h"

static const char touching[] =
    "3 icash operations-list.normal 200 POST /p a=1&nonce=1767225600&OperationCompleteDateFrom=2025-12-25%2002%3A00%3A00\n"
    "4 icash login 200 POST /p nonce=1767225700\n"
    "5 icash operations-list.normal 200 POST /p nonce=1767225660&OperationCompleteDateFrom=2026-01-01%2002%3A00%3A00\n"
    "6 icash operations-list.deleted 200 POST /p nonce=1767225670&OperationCreateDateFrom=2025-12-31%2002%3A01%3A00\n";

static const char gapped[] =
    "3 icash operations-list.normal 200 POST /p nonce=1767225600&OperationCompleteDateFrom=2025-12-25%2002%3A00%3A00\n"
    "5 icash operations-list.normal 200 POST /p nonce=1767225660&OperationCompleteDateFrom=2026-01-01%2002%3A00%3A01\n"
    "6 icash operations-list.normal 200 POST /p nonce=1767225670&OperationCompleteDateFrom=2026-01-01%2002%3A0\n"
    "7 icash operations-list.deleted 200 POST /p OperationCreateDateFrom=2025-12-31%2002%3A01%3A00\n";

static void t_a_window_from_the_last_listing_time_touches(ctest_t *test) {
    iccase_windows windows;
    iccase_windows_check(core_str_from_cstr(touching), &windows);
    CHECK_EQ_U64(test, windows.listings, 3);
    CHECK_EQ_U64(test, windows.pairs, 1);
    CHECK_EQ_U64(test, windows.gaps, 0);
    CHECK_EQ_U64(test, windows.unread, 0);
}

static void t_a_window_a_second_after_the_last_listing_is_a_gap(ctest_t *test) {
    iccase_windows windows;
    iccase_windows_check(core_str_from_cstr(gapped), &windows);
    CHECK_EQ_U64(test, windows.listings, 4);
    CHECK_EQ_U64(test, windows.pairs, 1);
    CHECK_EQ_U64(test, windows.gaps, 1);
    CHECK_EQ_U64(test, windows.unread, 2);
    iccase_windows_check(core_str_from_cstr(""), &windows);
    CHECK_EQ_U64(test, windows.listings, 0);
    iccase_windows_check(core_str_from_cstr(touching), NULL);
}

CTEST_SUITE("icash_windows", {"a_window_from_the_last_listing_time_touches", t_a_window_from_the_last_listing_time_touches},
            {"a_window_a_second_after_the_last_listing_is_a_gap", t_a_window_a_second_after_the_last_listing_is_a_gap})

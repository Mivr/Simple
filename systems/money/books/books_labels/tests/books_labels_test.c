#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/books_labels/books_labels.h"

enum { TAIL_BYTES = 2048, TEXT_BYTES = 2048, NOVEMBER_FIRST = 20393 };

static const books_labels_keys keys = {.label = 1, .number = 2, .name = 3, .date = 4, .note = 5};
static unsigned char tail[TAIL_BYTES];
static char shown[TEXT_BYTES];
static rows builder;
static money_venue_venue venue;

static rows *begin(void) {
    memset(&builder, 0, sizeof builder);
    builder.bytes = tail;
    builder.capacity = sizeof tail;
    return &builder;
}

static const char *end(void) {
    core_buf_t text;
    if (!core_buf_init(&text, shown, sizeof shown)) return "";
    if (builder.overflow || rows_render(tail, builder.used, &text) != ROWS_RENDERED) return "";
    return core_buf_cstr(&text);
}

static void t_an_account_without_a_label_is_numbered(ctest_t *test) {
    books_labels_put_account(begin(), keys, core_str_from_cstr("main"), 2);
    CHECK_EQ_STR(test, end(), "main");
    books_labels_put_account(begin(), keys, (core_str_t){"main", 0}, 2);
    CHECK_EQ_STR(test, end(), "account 2");
    books_labels_put_account(begin(), keys, (core_str_t){NULL, 0}, 3);
    CHECK_EQ_STR(test, end(), "account 3");
}

static void t_a_held_account_keeps_an_empty_label(ctest_t *test) {
    books_labels_put_account_held(begin(), keys, core_str_from_cstr("main"), 2);
    CHECK_EQ_STR(test, end(), "main");
    books_labels_put_account_held(begin(), keys, (core_str_t){"main", 0}, 2);
    CHECK_EQ_STR(test, end(), "");
    books_labels_put_account_held(begin(), keys, (core_str_t){NULL, 0}, 4);
    CHECK_EQ_STR(test, end(), "account 4");
}

static void t_a_device_without_a_label_is_numbered(ctest_t *test) {
    books_labels_put_device(begin(), keys, core_str_from_cstr("bar-1"), 1);
    CHECK_EQ_STR(test, end(), "bar-1");
    books_labels_put_device(begin(), keys, (core_str_t){"x", 0}, 7);
    CHECK_EQ_STR(test, end(), "device 7");
    books_labels_put_device(begin(), keys, (core_str_t){NULL, 0}, 255);
    CHECK_EQ_STR(test, end(), "device 255");
}

static void t_a_person_is_a_name_a_number_or_nobody(ctest_t *test) {
    memset(&venue, 0, sizeof venue);
    venue.people.n_people = 2;
    venue.people.person[0].number = 1;
    memcpy(venue.people.person[0].name, "Ann Example", 11);
    venue.people.person[1].number = 2;
    books_labels_put_person(begin(), keys, &venue, 1);
    CHECK_EQ_STR(test, end(), "Ann Example");
    books_labels_put_person(begin(), keys, &venue, 2);
    CHECK_EQ_STR(test, end(), "person 2");
    books_labels_put_person(begin(), keys, &venue, 9);
    CHECK_EQ_STR(test, end(), "person 9");
    books_labels_put_person(begin(), keys, &venue, 0);
    CHECK_EQ_STR(test, end(), "nobody");
}

static void t_words_name_vendors_registers_and_kinds(ctest_t *test) {
    CHECK_EQ_STR(test, books_labels_vendor_word(1), "datecs");
    CHECK_EQ_STR(test, books_labels_vendor_word(2), "daisy");
    CHECK_EQ_STR(test, books_labels_vendor_word(3), "other");
    CHECK_EQ_STR(test, books_labels_vendor_word(4), "other");
    CHECK_EQ_STR(test, books_labels_vendor_word(0), "other");
    CHECK_EQ_STR(test, books_labels_register_word(1), "door");
    CHECK_EQ_STR(test, books_labels_register_word(2), "bar");
    CHECK_EQ_STR(test, books_labels_register_word(3), "other");
    CHECK_EQ_STR(test, books_labels_register_word(4), "other");
    CHECK_EQ_STR(test, books_labels_kind_word(BOOKS_LABELS_REPORT_VAT), "vat");
    CHECK_EQ_STR(test, books_labels_kind_word(BOOKS_LABELS_REPORT_PAYMENTS), "payments");
    CHECK_EQ_STR(test, books_labels_kind_word(BOOKS_LABELS_REPORT_BOTH), "payments");
}

static bool kind_is(uint8_t kind, const char *word) {
    core_str_t named = books_labels_invoice_kind_word(kind);
    return named.len == strlen(word) && memcmp(named.ptr, word, named.len) == 0;
}

static void t_invoice_kinds_have_their_old_names(ctest_t *test) {
    CHECK(test, kind_is(0, ""));
    CHECK(test, kind_is(1, "invoice"));
    CHECK(test, kind_is(2, "credit_note"));
    CHECK(test, kind_is(3, "debit_note"));
    CHECK(test, kind_is(4, "proforma"));
    CHECK(test, kind_is(5, ""));
    CHECK(test, kind_is(255, ""));
}

static void t_kind_zero_and_past_the_table_are_empty_with_a_pointer(ctest_t *test) {
    CHECK(test, books_labels_invoice_kind_word(0).ptr != NULL);
    CHECK(test, books_labels_invoice_kind_word(5).ptr != NULL);
    CHECK(test, books_labels_invoice_kind_word(255).ptr != NULL);
    CHECK_EQ_U64(test, books_labels_invoice_kind_word(0).len, 0);
    CHECK_EQ_U64(test, books_labels_invoice_kind_word(5).len, 0);
}

static void t_a_rate_has_two_decimals(ctest_t *test) {
    books_labels_put_rate(begin(), 1, 2000);
    CHECK_EQ_STR(test, end(), "20.00");
    books_labels_put_rate(begin(), 1, 905);
    CHECK_EQ_STR(test, end(), "9.05");
    books_labels_put_rate(begin(), 1, 0);
    CHECK_EQ_STR(test, end(), "0.00");
    books_labels_put_rate(begin(), 1, 65535);
    CHECK_EQ_STR(test, end(), "655.35");
}

CTEST_SUITE("books_labels",
    {"an_account_without_a_label_is_numbered", t_an_account_without_a_label_is_numbered},
    {"a_held_account_keeps_an_empty_label", t_a_held_account_keeps_an_empty_label},
    {"a_device_without_a_label_is_numbered", t_a_device_without_a_label_is_numbered},
    {"a_person_is_a_name_a_number_or_nobody", t_a_person_is_a_name_a_number_or_nobody},
    {"words_name_vendors_registers_and_kinds", t_words_name_vendors_registers_and_kinds},
    {"invoice_kinds_have_their_old_names", t_invoice_kinds_have_their_old_names},
    {"kind_zero_and_past_the_table_are_empty_with_a_pointer", t_kind_zero_and_past_the_table_are_empty_with_a_pointer},
    {"a_rate_has_two_decimals", t_a_rate_has_two_decimals})

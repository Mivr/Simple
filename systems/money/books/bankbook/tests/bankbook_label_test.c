#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/bankbook/bankbook.h"

static bankbook_book book;

static void t_an_account_label_is_its_label_bytes(ctest_t *test) {
    core_str_t label = {"x", 1};
    memset(&book, 0, sizeof book);
    book.n_accounts = 2;
    memcpy(book.accounts[0].label, "main", 4);
    book.accounts[0].label_len = 4;
    CHECK(test, bankbook_account_label(&book, 1, &label));
    CHECK_EQ_MEM(test, label.ptr, label.len, "main", 4);
    CHECK(test, bankbook_account_label(&book, 2, &label));
    CHECK_EQ_U64(test, label.len, 0);
    CHECK(test, label.ptr == book.accounts[1].label);
}

static void t_no_account_has_no_label(ctest_t *test) {
    core_str_t label = {"x", 1};
    memset(&book, 0, sizeof book);
    book.n_accounts = 1;
    CHECK(test, !bankbook_account_label(&book, 0, &label));
    CHECK(test, label.ptr == NULL && label.len == 0u);
    label = (core_str_t){"x", 1};
    CHECK(test, !bankbook_account_label(&book, 2, &label));
    CHECK(test, label.ptr == NULL && label.len == 0u);
    CHECK(test, !bankbook_account_label(NULL, 1, &label));
    CHECK(test, !bankbook_account_label(&book, 1, NULL));
}

static void t_a_stored_label_length_past_its_room_is_the_room(ctest_t *test) {
    core_str_t label;
    memset(&book, 0, sizeof book);
    book.n_accounts = 1;
    book.accounts[0].label_len = 255;
    CHECK(test, bankbook_account_label(&book, 1, &label));
    CHECK_EQ_U64(test, label.len, BOOKS_LABEL_MAX);
    book.accounts[0].label_len = BOOKS_LABEL_MAX - 1;
    CHECK(test, bankbook_account_label(&book, 1, &label));
    CHECK_EQ_U64(test, label.len, BOOKS_LABEL_MAX - 1);
}

CTEST_SUITE("bankbook_label",
    {"an_account_label_is_its_label_bytes", t_an_account_label_is_its_label_bytes},
    {"no_account_has_no_label", t_no_account_has_no_label},
    {"a_stored_label_length_past_its_room_is_the_room", t_a_stored_label_length_past_its_room_is_the_room})

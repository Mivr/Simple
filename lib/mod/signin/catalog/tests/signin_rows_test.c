#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/rt/evcat/evcat.h"

typedef struct row_expect {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} row_expect;

static const row_expect issuer_rows[] = {
    {"host_bytes", EV_U16, EV_TAIL_PART, 0, 1, true, 0, SIGNIN_HOST_MAX},
    {"reserved", EV_U8, EV_RESERVED, 2, SIGNIN_ISSUER_RESERVED_BYTES, false, 0, 0},
};

static const row_expect keys_wanted_rows[] = {
    {"reason", EV_U8, EV_PLAIN, 0, 1, true, SIGNIN_UNKNOWN_KEY, SIGNIN_NO_KEYS},
    {"reserved", EV_U8, EV_RESERVED, 1, SIGNIN_REASON_RESERVED_BYTES, false, 0, 0},
};

static const row_expect fetch_now_rows[] = {
    {"reason", EV_U8, EV_PLAIN, 0, 1, true, SIGNIN_MANUAL, SIGNIN_MANUAL},
    {"reserved", EV_U8, EV_RESERVED, 1, SIGNIN_REASON_RESERVED_BYTES, false, 0, 0},
};

static const row_expect fetch_status_rows[] = {
    {"call", EV_U32, EV_PLAIN, 0, 1, false, 0, 0},
    {"phase", EV_U8, EV_PLAIN, 4, 1, true, SIGNIN_STARTED, SIGNIN_ENDED},
    {"reason", EV_U8, EV_PLAIN, 5, 1, true, SIGNIN_SCHEDULE, SIGNIN_MANUAL},
    {"outcome", EV_U8, EV_PLAIN, 6, 1, true, 0, SIGNIN_OUTCOME_MAX},
    {"keys", EV_U8, EV_PLAIN, 7, 1, true, 0, SIGNIN_KEY_COUNT_MAX},
    {"skipped", EV_U8, EV_PLAIN, 8, 1, false, 0, 0},
    {"dropped", EV_U8, EV_PLAIN, 9, 1, false, 0, 0},
    {"http_status", EV_U16, EV_PLAIN, 10, 1, true, 0, SIGNIN_STATUS_MAX},
    {"retry_after_s", EV_U32, EV_PLAIN, 12, 1, true, 0, SIGNIN_RETRY_AFTER_MAX},
};

static const row_expect keys_fetched_rows[] = {
    {"issuer_bytes", EV_U16, EV_TAIL_PART, 0, 1, true, 0, SIGNIN_HOST_MAX},
    {"reserved", EV_U16, EV_RESERVED, 2, 1, false, 0, 0},
    {"keys_bytes", EV_U32, EV_TAIL_PART, 4, 1, true, 0, SIGNIN_KEYS_MAX},
};

static void expect_row(ctest_t *test, const ev_field *row, const row_expect *want) {
    CHECK_EQ_STR(test, row->name, want->name);
    CHECK_EQ_I64(test, row->scalar, want->scalar);
    CHECK_EQ_I64(test, row->role, want->role);
    CHECK_EQ_U64(test, row->offset, want->offset);
    CHECK_EQ_U64(test, row->count, want->count);
    CHECK_EQ_I64(test, row->bounded, want->bounded);
    CHECK_EQ_I64(test, row->low, want->low);
    CHECK_EQ_I64(test, row->high, want->high);
}

static void expect_rows(ctest_t *test, const ev_entry *entry, const row_expect *want, size_t want_count) {
    CHECK_EQ_U64(test, entry->field_count, want_count);
    for (size_t index = 0; index < want_count && index < entry->field_count; index++) {
        expect_row(test, &entry->fields[index], &want[index]);
    }
}

static void expect_entry(ctest_t *test, const ev_entry *entry, const char *name, uint32_t fixed) {
    CHECK_EQ_STR(test, entry->name, name);
    CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
    CHECK_EQ_U64(test, entry->fixed_bytes, fixed);
    CHECK_EQ_U64(test, entry->tail_record_bytes, 0);
    CHECK_EQ_U64(test, entry->tail_field_count, 0);
    CHECK(test, entry->tail_fields == NULL);
}

static void t_issuer_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &signin_issuer_entry, issuer_rows, sizeof issuer_rows / sizeof issuer_rows[0]);
}

static void t_keys_wanted_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &signin_keys_wanted_entry, keys_wanted_rows, sizeof keys_wanted_rows / sizeof keys_wanted_rows[0]);
}

static void t_fetch_now_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &signin_fetch_now_entry, fetch_now_rows, sizeof fetch_now_rows / sizeof fetch_now_rows[0]);
}

static void t_fetch_status_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &signin_fetch_status_entry, fetch_status_rows, sizeof fetch_status_rows / sizeof fetch_status_rows[0]);
}

static void t_keys_fetched_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &signin_keys_fetched_entry, keys_fetched_rows, sizeof keys_fetched_rows / sizeof keys_fetched_rows[0]);
}

static void t_entries_carry_their_fixed_size_border_and_use(ctest_t *test) {
    expect_entry(test, &signin_issuer_entry, "signin.issuer", sizeof(signin_issuer));
    expect_entry(test, &signin_keys_wanted_entry, "signin.keys_wanted", sizeof(signin_keys_wanted));
    expect_entry(test, &signin_fetch_now_entry, "signin.fetch_now", sizeof(signin_fetch_now));
    expect_entry(test, &signin_fetch_status_entry, "signin.fetch_status", sizeof(signin_fetch_status));
    expect_entry(test, &signin_keys_fetched_entry, "signin.keys_fetched", sizeof(signin_keys_fetched));
}

static void t_only_issuer_and_keys_fetched_have_a_text_tail(ctest_t *test) {
    CHECK_EQ_I64(test, signin_issuer_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_I64(test, signin_keys_wanted_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, signin_fetch_now_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, signin_fetch_status_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, signin_keys_fetched_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, signin_issuer_entry.tail_max_bytes, 253);
    CHECK_EQ_U64(test, signin_keys_wanted_entry.tail_max_bytes, 0);
    CHECK_EQ_U64(test, signin_keys_fetched_entry.tail_max_bytes, 2877);
}

static void t_fixed_sizes_and_payload_maxima_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, evcat_payload_max(&signin_issuer_entry), 8 + 253);
    CHECK_EQ_U64(test, evcat_payload_max(&signin_keys_wanted_entry), 8);
    CHECK_EQ_U64(test, evcat_payload_max(&signin_fetch_now_entry), 8);
    CHECK_EQ_U64(test, evcat_payload_max(&signin_fetch_status_entry), 16);
    CHECK_EQ_U64(test, evcat_payload_max(&signin_keys_fetched_entry), 8 + 2877);
}

static void t_every_entry_passes_the_layout_rules(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_entry_check(&signin_issuer_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&signin_keys_wanted_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&signin_fetch_now_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&signin_fetch_status_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&signin_keys_fetched_entry, &report), EVCAT_OK);
}

static void t_keys_fetched_tail_parts_are_issuer_then_keys(ctest_t *test) {
    const ev_entry *entry = &signin_keys_fetched_entry;
    CHECK_EQ_I64(test, entry->fields[0].role, EV_TAIL_PART);
    CHECK_EQ_I64(test, entry->fields[1].role, EV_RESERVED);
    CHECK_EQ_I64(test, entry->fields[2].role, EV_TAIL_PART);
    CHECK_EQ_STR(test, entry->fields[0].name, "issuer_bytes");
    CHECK_EQ_STR(test, entry->fields[2].name, "keys_bytes");
}

static void t_no_reserved_row_has_a_range(ctest_t *test) {
    const ev_entry *const entries[] = {&signin_issuer_entry, &signin_keys_wanted_entry, &signin_fetch_now_entry,
                                       &signin_fetch_status_entry, &signin_keys_fetched_entry};
    for (size_t entry = 0; entry < sizeof entries / sizeof entries[0]; entry++) {
        for (size_t row = 0; row < entries[entry]->field_count; row++) {
            if (entries[entry]->fields[row].role == EV_RESERVED) CHECK(test, !entries[entry]->fields[row].bounded);
        }
    }
}

static void t_value_codes_keep_the_keysync_numbers(ctest_t *test) {
    CHECK_EQ_U64(test, SIGNIN_SCHEDULE, 1);
    CHECK_EQ_U64(test, SIGNIN_START, 2);
    CHECK_EQ_U64(test, SIGNIN_UNKNOWN_KEY, 3);
    CHECK_EQ_U64(test, SIGNIN_NO_KEYS, 4);
    CHECK_EQ_U64(test, SIGNIN_MANUAL, 5);
    CHECK_EQ_U64(test, SIGNIN_STARTED, 1);
    CHECK_EQ_U64(test, SIGNIN_ENDED, 2);
}

CTEST_SUITE("signin_rows",
            {"issuer_rows_equal_the_struct", t_issuer_rows_equal_the_struct},
            {"keys_wanted_rows_equal_the_struct", t_keys_wanted_rows_equal_the_struct},
            {"fetch_now_rows_equal_the_struct", t_fetch_now_rows_equal_the_struct},
            {"fetch_status_rows_equal_the_struct", t_fetch_status_rows_equal_the_struct},
            {"keys_fetched_rows_equal_the_struct", t_keys_fetched_rows_equal_the_struct},
            {"entries_carry_their_fixed_size_border_and_use", t_entries_carry_their_fixed_size_border_and_use},
            {"only_issuer_and_keys_fetched_have_a_text_tail", t_only_issuer_and_keys_fetched_have_a_text_tail},
            {"fixed_sizes_and_payload_maxima_equal_the_plan", t_fixed_sizes_and_payload_maxima_equal_the_plan},
            {"every_entry_passes_the_layout_rules", t_every_entry_passes_the_layout_rules},
            {"keys_fetched_tail_parts_are_issuer_then_keys", t_keys_fetched_tail_parts_are_issuer_then_keys},
            {"no_reserved_row_has_a_range", t_no_reserved_row_has_a_range},
            {"value_codes_keep_the_keysync_numbers", t_value_codes_keep_the_keysync_numbers})

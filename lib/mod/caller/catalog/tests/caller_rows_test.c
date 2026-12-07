#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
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

static const row_expect ask_rows[] = {
    {"conn", EV_U64, EV_PLAIN, offsetof(caller_ask, conn), 1, false, 0, 0},
    {"email_bytes", EV_U16, EV_TAIL_PART, offsetof(caller_ask, email_bytes), 1, true, 0, CALLER_EMAIL_MAX},
    {"name_bytes", EV_U16, EV_TAIL_PART, offsetof(caller_ask, name_bytes), 1, true, 0, CALLER_NAME_MAX},
    {"reader", EV_U8, EV_PLAIN, offsetof(caller_ask, reader), 1, true, 0, 1},
    {"reserved", EV_U8, EV_RESERVED, offsetof(caller_ask, reserved), CALLER_ASK_RESERVED_BYTES, false, 0, 0},
};

static const row_expect known_rows[] = {
    {"conn", EV_U64, EV_PLAIN, offsetof(caller_known, conn), 1, false, 0, 0},
    {"person", EV_U32, EV_PLAIN, offsetof(caller_known, person), 1, false, 0, 0},
    {"email_bytes", EV_U16, EV_TAIL_PART, offsetof(caller_known, email_bytes), 1, true, 0, CALLER_EMAIL_MAX},
    {"reserved", EV_U16, EV_RESERVED, offsetof(caller_known, reserved), 1, false, 0, 0},
};

static const row_expect gone_rows[] = {
    {"person", EV_U32, EV_PLAIN, offsetof(caller_gone, person), 1, false, 0, 0},
    {"reserved", EV_U32, EV_RESERVED, offsetof(caller_gone, reserved), 1, false, 0, 0},
};

static const row_expect refused_rows[] = {
    {"conn", EV_U64, EV_PLAIN, offsetof(caller_refused, conn), 1, false, 0, 0},
    {"email_bytes", EV_U16, EV_TAIL_PART, offsetof(caller_refused, email_bytes), 1, true, 0, CALLER_EMAIL_MAX},
    {"reason", EV_U8, EV_PLAIN, offsetof(caller_refused, reason), 1, true, CALLER_BAD_EMAIL, CALLER_NOT_ADDED},
    {"reserved", EV_U8, EV_RESERVED, offsetof(caller_refused, reserved), CALLER_REFUSED_RESERVED_BYTES, false, 0, 0},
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

static void t_ask_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &caller_ask_entry, ask_rows, sizeof ask_rows / sizeof ask_rows[0]);
}

static void t_known_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &caller_known_entry, known_rows, sizeof known_rows / sizeof known_rows[0]);
}

static void t_gone_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &caller_gone_entry, gone_rows, sizeof gone_rows / sizeof gone_rows[0]);
}

static void t_refused_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &caller_refused_entry, refused_rows, sizeof refused_rows / sizeof refused_rows[0]);
}

static void t_entries_carry_their_fixed_size_tail_border_and_use(ctest_t *test) {
    expect_entry(test, &caller_ask_entry, "caller.ask", sizeof(caller_ask));
    expect_entry(test, &caller_known_entry, "caller.known", sizeof(caller_known));
    expect_entry(test, &caller_gone_entry, "caller.gone", sizeof(caller_gone));
    expect_entry(test, &caller_refused_entry, "caller.refused", sizeof(caller_refused));
    CHECK_EQ_I64(test, caller_ask_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, caller_ask_entry.tail_max_bytes, CALLER_ASK_TAIL_MAX);
    CHECK_EQ_I64(test, caller_known_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, caller_known_entry.tail_max_bytes, CALLER_EMAIL_MAX);
    CHECK_EQ_I64(test, caller_refused_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, caller_refused_entry.tail_max_bytes, CALLER_EMAIL_MAX);
    CHECK_EQ_I64(test, caller_gone_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, caller_gone_entry.tail_max_bytes, 0);
}

static void t_fixed_sizes_and_tail_maxima_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(caller_ask), 16);
    CHECK_EQ_U64(test, sizeof(caller_known), 16);
    CHECK_EQ_U64(test, sizeof(caller_gone), 8);
    CHECK_EQ_U64(test, sizeof(caller_refused), 16);
    CHECK_EQ_U64(test, CALLER_ASK_TAIL_MAX, CALLER_EMAIL_MAX + CALLER_NAME_MAX);
    CHECK_EQ_U64(test, evcat_payload_max(&caller_ask_entry), 16 + 318);
    CHECK_EQ_U64(test, evcat_payload_max(&caller_known_entry), 16 + 254);
    CHECK_EQ_U64(test, evcat_payload_max(&caller_gone_entry), 8);
    CHECK_EQ_U64(test, evcat_payload_max(&caller_refused_entry), 16 + 254);
}

static void t_every_entry_passes_the_layout_rules(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_entry_check(&caller_ask_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&caller_known_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&caller_gone_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&caller_refused_entry, &report), EVCAT_OK);
}

static void t_ask_tail_part_rows_are_email_then_name(ctest_t *test) {
    static const char *const order[] = {"email_bytes", "name_bytes"};
    size_t next = 0;
    for (size_t index = 0; index < caller_ask_entry.field_count; index++) {
        if (caller_ask_entry.fields[index].role != EV_TAIL_PART) continue;
        CHECK_EQ_STR(test, caller_ask_entry.fields[index].name, order[next]);
        next++;
    }
    CHECK_EQ_U64(test, next, sizeof order / sizeof order[0]);
}

static void t_reason_codes_are_one_to_three(ctest_t *test) {
    CHECK_EQ_U64(test, CALLER_BAD_EMAIL, 1);
    CHECK_EQ_U64(test, CALLER_FULL, 2);
    CHECK_EQ_U64(test, CALLER_NOT_ADDED, 3);
}

CTEST_SUITE("caller_rows",
            {"ask_rows_equal_the_struct", t_ask_rows_equal_the_struct},
            {"known_rows_equal_the_struct", t_known_rows_equal_the_struct},
            {"gone_rows_equal_the_struct", t_gone_rows_equal_the_struct},
            {"refused_rows_equal_the_struct", t_refused_rows_equal_the_struct},
            {"entries_carry_their_fixed_size_tail_border_and_use", t_entries_carry_their_fixed_size_tail_border_and_use},
            {"fixed_sizes_and_tail_maxima_equal_the_plan", t_fixed_sizes_and_tail_maxima_equal_the_plan},
            {"every_entry_passes_the_layout_rules", t_every_entry_passes_the_layout_rules},
            {"ask_tail_part_rows_are_email_then_name", t_ask_tail_part_rows_are_email_then_name},
            {"reason_codes_are_one_to_three", t_reason_codes_are_one_to_three})

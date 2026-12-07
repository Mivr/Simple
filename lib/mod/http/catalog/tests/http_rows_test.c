#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/http/catalog/http_catalog.h"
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

static const row_expect received_rows[] = {
    {"conn", EV_U64, EV_PLAIN, offsetof(http_received, conn), 1, false, 0, 0},
    {"check.present", EV_U8, EV_PLAIN, offsetof(http_received, check.present), 1, true, 0, 1},
    {"check.checked", EV_U8, EV_PLAIN, offsetof(http_received, check.checked), 1, true, 0, 1},
    {"check.verdict", EV_U8, EV_PLAIN, offsetof(http_received, check.verdict), 1, true, 0, HTTP_VERDICT_MAX},
    {"check.verdict_class", EV_U8, EV_PLAIN, offsetof(http_received, check.verdict_class), 1, true, 0, HTTP_VERDICT_CLASS_MAX},
    {"check.mode", EV_U8, EV_PLAIN, offsetof(http_received, check.mode), 1, true, 0, HTTP_MODE_MAX},
    {"check.identity", EV_U8, EV_PLAIN, offsetof(http_received, check.identity), 1, true, 0, HTTP_IDENTITY_MAX},
    {"check.times", EV_U8, EV_PLAIN, offsetof(http_received, check.times), 1, true, 0, HTTP_TIMES_MAX},
    {"check.reserved", EV_U8, EV_RESERVED, offsetof(http_received, check.reserved), 1, false, 0, 0},
    {"check.exp_utc", EV_I64, EV_PLAIN, offsetof(http_received, check.exp_utc), 1, false, 0, 0},
    {"check.nbf_utc", EV_I64, EV_PLAIN, offsetof(http_received, check.nbf_utc), 1, false, 0, 0},
    {"path_bytes", EV_U16, EV_TAIL_PART, offsetof(http_received, path_bytes), 1, true, 0, HTTP_PATH_MAX},
    {"kid_bytes", EV_U16, EV_TAIL_PART, offsetof(http_received, kid_bytes), 1, true, 0, HTTP_KID_MAX},
    {"email_bytes", EV_U16, EV_TAIL_PART, offsetof(http_received, email_bytes), 1, true, 0, HTTP_EMAIL_MAX},
    {"claim_bytes", EV_U16, EV_TAIL_PART, offsetof(http_received, claim_bytes), 1, true, 0, HTTP_CLAIM_MAX},
    {"version_bytes", EV_U16, EV_TAIL_PART, offsetof(http_received, version_bytes), 1, true, 0, HTTP_HEAD_PARTS_MAX},
    {"method_bytes", EV_U16, EV_TAIL_PART, offsetof(http_received, method_bytes), 1, true, 0, HTTP_HEAD_PARTS_MAX},
    {"name_bytes", EV_U16, EV_TAIL_PART, offsetof(http_received, name_bytes), 1, true, 0, HTTP_HEAD_PARTS_MAX},
    {"verb", EV_U8, EV_PLAIN, offsetof(http_received, verb), 1, true, 1, HTTP_VERB_MAX},
    {"headers", EV_U8, EV_PLAIN, offsetof(http_received, headers), 1, true, 0, 7},
    {"body_bytes", EV_U32, EV_TAIL_PART, offsetof(http_received, body_bytes), 1, true, 0, HTTP_BODY_MAX},
    {"reserved_body", EV_U32, EV_RESERVED, offsetof(http_received, reserved_body), 1, false, 0, 0},
};

static const row_expect refused_rows[] = {
    {"conn", EV_U64, EV_PLAIN, offsetof(http_refused, conn), 1, false, 0, 0},
    {"check.present", EV_U8, EV_PLAIN, offsetof(http_refused, check.present), 1, true, 0, 1},
    {"check.checked", EV_U8, EV_PLAIN, offsetof(http_refused, check.checked), 1, true, 0, 1},
    {"check.verdict", EV_U8, EV_PLAIN, offsetof(http_refused, check.verdict), 1, true, 0, HTTP_VERDICT_MAX},
    {"check.verdict_class", EV_U8, EV_PLAIN, offsetof(http_refused, check.verdict_class), 1, true, 0, HTTP_VERDICT_CLASS_MAX},
    {"check.mode", EV_U8, EV_PLAIN, offsetof(http_refused, check.mode), 1, true, 0, HTTP_MODE_MAX},
    {"check.identity", EV_U8, EV_PLAIN, offsetof(http_refused, check.identity), 1, true, 0, HTTP_IDENTITY_MAX},
    {"check.times", EV_U8, EV_PLAIN, offsetof(http_refused, check.times), 1, true, 0, HTTP_TIMES_MAX},
    {"check.reserved", EV_U8, EV_RESERVED, offsetof(http_refused, check.reserved), 1, false, 0, 0},
    {"check.exp_utc", EV_I64, EV_PLAIN, offsetof(http_refused, check.exp_utc), 1, false, 0, 0},
    {"check.nbf_utc", EV_I64, EV_PLAIN, offsetof(http_refused, check.nbf_utc), 1, false, 0, 0},
    {"path_bytes", EV_U16, EV_TAIL_PART, offsetof(http_refused, path_bytes), 1, true, 0, HTTP_PATH_MAX},
    {"status", EV_U16, EV_PLAIN, offsetof(http_refused, status), 1, true, 0, HTTP_STATUS_MAX},
    {"reason", EV_U8, EV_PLAIN, offsetof(http_refused, reason), 1, true, HTTP_REFUSED_FRAME, HTTP_REFUSED_ENDPOINT},
    {"kid_bytes", EV_U8, EV_TAIL_PART, offsetof(http_refused, kid_bytes), 1, true, 0, HTTP_KID_MAX},
    {"verb", EV_U8, EV_PLAIN, offsetof(http_refused, verb), 1, true, 0, HTTP_VERB_MAX},
    {"reserved", EV_U8, EV_RESERVED, offsetof(http_refused, reserved), 1, false, 0, 0},
    {"head_bytes", EV_U32, EV_PLAIN, offsetof(http_refused, head_bytes), 1, false, 0, 0},
    {"body_bytes", EV_U32, EV_PLAIN, offsetof(http_refused, body_bytes), 1, false, 0, 0},
};

static const row_expect closed_rows[] = {
    {"conn", EV_U64, EV_PLAIN, offsetof(http_closed, conn), 1, false, 0, 0},
    {"sent", EV_U32, EV_PLAIN, offsetof(http_closed, sent), 1, false, 0, 0},
    {"reason", EV_U8, EV_PLAIN, offsetof(http_closed, reason), 1, true, HTTP_CLOSED_SENT, HTTP_CLOSED_UNKNOWN},
    {"reserved", EV_U8, EV_RESERVED, offsetof(http_closed, reserved), HTTP_CLOSED_RESERVED_BYTES, false, 0, 0},
};

static const row_expect send_rows[] = {
    {"conn", EV_U64, EV_PLAIN, offsetof(http_send, conn), 1, false, 0, 0},
    {"offset", EV_U32, EV_PLAIN, offsetof(http_send, offset), 1, false, 0, 0},
    {"total", EV_U32, EV_PLAIN, offsetof(http_send, total), 1, false, 0, 0},
    {"bytes", EV_U32, EV_TAIL_PART, offsetof(http_send, bytes), 1, true, 0, HTTP_SEND_TAIL_MAX},
    {"last", EV_U8, EV_PLAIN, offsetof(http_send, last), 1, true, 0, 1},
    {"reserved", EV_U8, EV_RESERVED, offsetof(http_send, reserved), HTTP_SEND_RESERVED_BYTES, false, 0, 0},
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

static void t_received_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &http_received_entry, received_rows, sizeof received_rows / sizeof received_rows[0]);
}

static void t_refused_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &http_refused_entry, refused_rows, sizeof refused_rows / sizeof refused_rows[0]);
}

static void t_closed_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &http_closed_entry, closed_rows, sizeof closed_rows / sizeof closed_rows[0]);
}

static void t_send_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &http_send_entry, send_rows, sizeof send_rows / sizeof send_rows[0]);
}

static void t_entries_carry_their_fixed_size_tail_border_and_use(ctest_t *test) {
    expect_entry(test, &http_received_entry, "http.received", sizeof(http_received));
    expect_entry(test, &http_refused_entry, "http.refused", sizeof(http_refused));
    expect_entry(test, &http_closed_entry, "http.closed", sizeof(http_closed));
    expect_entry(test, &http_send_entry, "http.send", sizeof(http_send));
    CHECK_EQ_I64(test, http_send_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, http_send_entry.tail_max_bytes, HTTP_SEND_TAIL_MAX);
    CHECK_EQ_I64(test, http_received_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, http_received_entry.tail_max_bytes, HTTP_RECEIVED_TAIL_MAX);
    CHECK_EQ_I64(test, http_refused_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, http_refused_entry.tail_max_bytes, HTTP_REFUSED_TAIL_MAX);
    CHECK_EQ_I64(test, http_closed_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, http_closed_entry.tail_max_bytes, 0);
}

static void t_fixed_sizes_and_tail_maxima_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(caller_check), 24);
    CHECK_EQ_U64(test, sizeof(http_received), 56);
    CHECK_EQ_U64(test, sizeof(http_refused), 48);
    CHECK_EQ_U64(test, sizeof(http_closed), 16);
    CHECK_EQ_U64(test, sizeof(http_send), 24);
    CHECK_EQ_U64(test, evcat_payload_max(&http_send_entry), 24 + 65480);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&http_send_entry), 65536);
    CHECK_EQ_U64(test, evcat_payload_max(&http_received_entry), 56 + 65448);
    CHECK_EQ_U64(test, evcat_payload_max(&http_refused_entry), 48 + 384);
    CHECK_EQ_U64(test, evcat_payload_max(&http_closed_entry), 16);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&http_received_entry), 65536);
}

static void t_every_entry_passes_the_layout_rules(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_entry_check(&http_received_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&http_refused_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&http_closed_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&http_send_entry, &report), EVCAT_OK);
}

static void t_tail_part_rows_are_in_the_order_of_the_tail(ctest_t *test) {
    static const char *const order[] = {"path_bytes", "kid_bytes", "email_bytes", "claim_bytes",
                                        "version_bytes", "method_bytes", "name_bytes", "body_bytes"};
    size_t next = 0;
    for (size_t index = 0; index < http_received_entry.field_count; index++) {
        if (http_received_entry.fields[index].role != EV_TAIL_PART) continue;
        CHECK_EQ_STR(test, http_received_entry.fields[index].name, order[next]);
        next++;
    }
    CHECK_EQ_U64(test, next, sizeof order / sizeof order[0]);
}

CTEST_SUITE("http_rows",
            {"received_rows_equal_the_struct", t_received_rows_equal_the_struct},
            {"refused_rows_equal_the_struct", t_refused_rows_equal_the_struct},
            {"closed_rows_equal_the_struct", t_closed_rows_equal_the_struct},
            {"send_rows_equal_the_struct", t_send_rows_equal_the_struct},
            {"entries_carry_their_fixed_size_tail_border_and_use", t_entries_carry_their_fixed_size_tail_border_and_use},
            {"fixed_sizes_and_tail_maxima_equal_the_plan", t_fixed_sizes_and_tail_maxima_equal_the_plan},
            {"every_entry_passes_the_layout_rules", t_every_entry_passes_the_layout_rules},
            {"tail_part_rows_are_in_the_order_of_the_tail", t_tail_part_rows_are_in_the_order_of_the_tail})

#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashwire/tests/icashfx.h"

enum { EVENING = 1764961200, LATER = 1764964800 };

typedef struct {
    const char *status;
    const char *type;
    const char *complete;
    const char *create;
    const char *reg;
    const char *payed;
} op_row_t;

static icash_session_t g_session;
static char g_doc[ICASHFX_JSON_BYTES];
static size_t g_rows;

static op_row_t normal(void) {
    op_row_t spec = {"'NORMAL'", "'Sell'", "'2025-12-05 21:00:00'", "'2025-12-05 20:40:00'", "4", "'4.00000'"};
    return spec;
}

static void put(const char *text) {
    strncat(g_doc, text, sizeof g_doc - strlen(g_doc) - 1u);
}

static void begin(void) {
    g_doc[0] = 0;
    g_rows = 0;
    put("{'status':1,'data':{'Data':[");
}

static void field(const char *key, const char *value) {
    if (value == NULL) return;
    put(",'");
    put(key);
    put("':");
    put(value);
}

static void add(uint32_t receipt, const op_row_t *spec) {
    char text[32];
    snprintf(text, sizeof text, "%s{'OperationID':%u", g_rows == 0 ? "" : ",", (unsigned)receipt);
    put(text);
    field("OperationStatus", spec->status);
    field("OperationType", spec->type);
    field("OperationCompleteDate", spec->complete);
    field("OperationCreateDate", spec->create);
    field("OperationCashRegisterID", spec->reg);
    field("OperationPayedSum", spec->payed);
    put("}");
    g_rows++;
}

static void add_many(uint32_t first, uint32_t count, const op_row_t *spec) {
    uint32_t index;
    for (index = 0; index < count; index++) add(first + index, spec);
}

static icashfx_parsed_t finish(uint16_t operation, const icash_arg_t *arg, const char *total) {
    put("]");
    if (total != NULL) {
        put(",'TotalRecords':");
        put(total);
    }
    put("}}");
    return icashfx_parse(&g_session, operation, arg, g_doc);
}

static bool is_listed(size_t index, uint8_t pass, uint32_t prev, uint8_t flags, uint32_t first, uint8_t count) {
    uint32_t ids[ICASH_LISTED_IDS];
    icash_listed_t expected;
    uint8_t slot;
    for (slot = 0; slot < count; slot++) ids[slot] = first + slot;
    expected = icashfx_listed(pass, prev, flags, ids, count);
    return icashfx_command_is(index, ICASH_LISTED, &expected, sizeof expected);
}

static size_t listed_index(size_t nth) {
    size_t index;
    for (index = 0; index < icashfx_count(); index++) {
        if (icashfx_command(index)->h.type == ICASH_LISTED && nth-- == 0) return index;
    }
    return ICASHFX_COMMANDS_CAP;
}

static bool is_receipt(size_t index, const sales_receipt_t *expected) {
    return icashfx_command_is(index, SALES_PUT_RECEIPT, expected, sizeof *expected);
}

static void t_the_mark_goes_first_then_the_listed_ids(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    op_row_t spec = normal();
    sales_taken_up_to_t mark = {1764900000};
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    arg.mark_utc = mark.up_to_utc;
    arg.from_utc = 1764360000;
    begin();
    add(5021, &spec);
    spec.complete = "'2025-12-05 22:00:00'";
    add(5022, &spec);
    parsed = finish(ICASH_OP_COMPLETED, &arg, "2");
    CHECK_EQ_U64(t, parsed.commands, 2);
    CHECK(t, icashfx_command_is(0, SALES_PUT_TAKEN_UP_TO, &mark, sizeof mark));
    CHECK(t, is_listed(1, ICASH_PASS_COMPLETED, 0, 0, 5021, 2));
    CHECK_EQ_I64(t, parsed.done.newest_utc, LATER);
    CHECK_EQ_U64(t, parsed.done.flags, ICASH_DONE_END);
    CHECK_EQ_U64(t, parsed.done.total, 2);
    CHECK_EQ_U64(t, parsed.done.last_id, 5022);
}

static void t_completed_ids_go_in_chunks_of_sixteen(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    op_row_t spec = normal();
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    begin();
    add_many(100, 16, &spec);
    parsed = finish(ICASH_OP_COMPLETED, &arg, NULL);
    CHECK_EQ_U64(t, parsed.commands, 1);
    CHECK(t, is_listed(0, ICASH_PASS_COMPLETED, 0, 0, 100, 16));
    begin();
    add_many(100, 17, &spec);
    parsed = finish(ICASH_OP_COMPLETED, &arg, NULL);
    CHECK_EQ_U64(t, parsed.commands, 2);
    CHECK(t, is_listed(1, ICASH_PASS_COMPLETED, 0, 0, 116, 1));
    begin();
    add_many(100, 33, &spec);
    parsed = finish(ICASH_OP_COMPLETED, &arg, NULL);
    CHECK_EQ_U64(t, parsed.commands, 3);
    CHECK(t, is_listed(0, ICASH_PASS_COMPLETED, 0, 0, 100, 16));
    CHECK(t, is_listed(1, ICASH_PASS_COMPLETED, 0, 0, 116, 16));
    CHECK(t, is_listed(2, ICASH_PASS_COMPLETED, 0, 0, 132, 1));
}

static void t_completed_rows_of_another_status_type_or_time_are_skipped(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    op_row_t open = normal(), revision = normal(), timeless = normal();
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    open.status = "'POS_OPEN'";
    revision.type = "'Revision'";
    timeless.complete = "'0000-00-00 00:00:00'";
    begin();
    add(1, &open);
    add(2, &revision);
    add(3, &timeless);
    parsed = finish(ICASH_OP_COMPLETED, &arg, NULL);
    CHECK_EQ_U64(t, parsed.commands, 0);
    CHECK_EQ_U64(t, parsed.done.skipped, 3);
    CHECK_EQ_U64(t, parsed.done.rows, 3);
    CHECK_EQ_I64(t, parsed.done.newest_utc, 0);
}

static void t_a_full_completed_page_is_not_the_end(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    op_row_t spec = normal();
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    begin();
    add_many(1, 100, &spec);
    parsed = finish(ICASH_OP_COMPLETED, &arg, "180");
    CHECK_EQ_U64(t, parsed.done.flags, 0);
    CHECK_EQ_U64(t, parsed.commands, 7);
    CHECK(t, is_listed(6, ICASH_PASS_COMPLETED, 0, 0, 97, 4));
    CHECK_EQ_U64(t, parsed.done.rows, 100);
    CHECK_EQ_U64(t, parsed.done.total, 180);
}

static void t_deleted_rows_are_voids_by_completion_or_creation_night(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    op_row_t created = normal(), completed = normal(), neither = normal();
    sales_receipt_t first = icashfx_receipt(8, EVENING - 1200, SALES_STATUS_VOID, SALES_KIND_SALE, SALES_REG_BAR);
    sales_receipt_t second = icashfx_receipt(9, EVENING, SALES_STATUS_VOID, SALES_KIND_REFUND, SALES_REG_DOOR);
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    created.status = completed.status = neither.status = "'DELETED'";
    created.complete = "null";
    completed.type = "'ReturnClient'";
    completed.reg = "'5'";
    completed.create = "'2025-12-04 20:00:00'";
    neither.complete = neither.create = "''";
    begin();
    add(8, &created);
    add(9, &completed);
    add(10, &neither);
    parsed = finish(ICASH_OP_DELETED, &arg, NULL);
    CHECK_EQ_U64(t, parsed.commands, 2);
    CHECK(t, is_receipt(0, &first));
    CHECK(t, is_receipt(1, &second));
    CHECK_EQ_U64(t, parsed.done.put, 2);
    CHECK_EQ_U64(t, parsed.done.skipped, 1);
    CHECK_EQ_U64(t, parsed.done.flags, ICASH_DONE_END);
}

static void t_registers_map_to_door_bar_and_other(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    op_row_t spec = normal();
    sales_receipt_t door = icashfx_receipt(1, EVENING, SALES_STATUS_VOID, SALES_KIND_SALE, SALES_REG_DOOR);
    sales_receipt_t other = icashfx_receipt(2, EVENING, SALES_STATUS_VOID, SALES_KIND_SALE, SALES_REG_OTHER);
    sales_receipt_t null_reg = icashfx_receipt(3, EVENING, SALES_STATUS_VOID, SALES_KIND_SALE, SALES_REG_OTHER);
    icashfx_session_open(&g_session);
    spec.status = "'DELETED'";
    begin();
    spec.reg = "1";
    add(1, &spec);
    spec.reg = "2";
    add(2, &spec);
    spec.reg = "null";
    add(3, &spec);
    (void)finish(ICASH_OP_DELETED, &arg, NULL);
    CHECK(t, is_receipt(0, &door));
    CHECK(t, is_receipt(1, &other));
    CHECK(t, is_receipt(2, &null_reg));
}

static void t_open_rows_put_the_paid_sum_and_list_their_ids(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    op_row_t spec = normal();
    sales_receipt_t open = icashfx_receipt(519, EVENING - 1200, SALES_STATUS_OPEN, SALES_KIND_SALE, SALES_REG_BAR);
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    spec.status = "'POS_OPEN'";
    spec.complete = "'0000-00-00 00:00:00'";
    spec.payed = "'-12.50000'";
    open.other_cents = 1250;
    begin();
    add(519, &spec);
    add(520, &spec);
    parsed = finish(ICASH_OP_OPEN, &arg, NULL);
    CHECK_EQ_U64(t, parsed.commands, 3);
    CHECK(t, is_receipt(0, &open));
    CHECK(t, is_listed(2, ICASH_PASS_OPEN, 0, ICASH_LISTED_END, 519, 2));
    CHECK_EQ_U64(t, parsed.done.put, 2);
    CHECK_EQ_U64(t, parsed.done.last_id, 520);
}

static void t_open_chunks_chain_prev_across_pages(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    op_row_t spec = normal();
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    spec.status = "'POS_OPEN'";
    spec.payed = "null";
    begin();
    add_many(201, 100, &spec);
    parsed = finish(ICASH_OP_OPEN, &arg, "120");
    CHECK_EQ_U64(t, parsed.done.flags, 0);
    CHECK_EQ_U64(t, parsed.done.last_id, 300);
    CHECK_EQ_U64(t, parsed.commands, 107);
    CHECK_EQ_U64(t, listed_index(0), 17);
    CHECK(t, is_listed(listed_index(0), ICASH_PASS_OPEN, 0, 0, 201, 16));
    CHECK(t, is_listed(listed_index(1), ICASH_PASS_OPEN, 216, 0, 217, 16));
    CHECK(t, is_listed(listed_index(6), ICASH_PASS_OPEN, 296, 0, 297, 4));
    CHECK_EQ_U64(t, listed_index(6), 106);
    arg.offset = 100;
    arg.prev_id = 300;
    begin();
    add_many(301, 17, &spec);
    parsed = finish(ICASH_OP_OPEN, &arg, "117");
    CHECK_EQ_U64(t, parsed.done.flags, ICASH_DONE_END);
    CHECK(t, is_listed(listed_index(0), ICASH_PASS_OPEN, 300, 0, 301, 16));
    CHECK(t, is_listed(listed_index(1), ICASH_PASS_OPEN, 316, ICASH_LISTED_END, 317, 1));
    CHECK_EQ_U64(t, listed_index(1), 18);
}

static void t_an_empty_last_open_page_sends_one_end_chunk(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    arg.offset = 100;
    arg.prev_id = 300;
    begin();
    parsed = finish(ICASH_OP_OPEN, &arg, "100");
    CHECK_EQ_U64(t, parsed.commands, 1);
    CHECK(t, is_listed(0, ICASH_PASS_OPEN, 300, ICASH_LISTED_END, 0, 0));
    CHECK_EQ_U64(t, parsed.done.last_id, 300);
}

static void t_open_ids_out_of_order_mark_the_chunk_unsorted(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    op_row_t spec = normal();
    uint32_t ids[3] = {40, 30, 50};
    icash_listed_t expected = icashfx_listed(ICASH_PASS_OPEN, 0, ICASH_LISTED_END | ICASH_LISTED_UNSORTED, ids, 3);
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    spec.status = "'TEMP'";
    begin();
    add(60, &spec);
    spec.status = "'POS_OPEN'";
    add(40, &spec);
    add(30, &spec);
    add(50, &spec);
    parsed = finish(ICASH_OP_OPEN, &arg, NULL);
    CHECK_EQ_U64(t, parsed.done.flags, ICASH_DONE_END | ICASH_DONE_UNSORTED);
    CHECK_EQ_U64(t, parsed.done.skipped, 1);
    CHECK(t, icashfx_command_is(3, ICASH_LISTED, &expected, sizeof expected));
    arg.flags = ICASH_ARG_UNSORTED;
    begin();
    add(70, &spec);
    parsed = finish(ICASH_OP_OPEN, &arg, NULL);
    CHECK(t, is_listed(1, ICASH_PASS_OPEN, 0, ICASH_LISTED_END | ICASH_LISTED_UNSORTED, 70, 1));
}

CTEST_SUITE("icashwire_lists", {"the_mark_goes_first_then_the_listed_ids", t_the_mark_goes_first_then_the_listed_ids},
            {"completed_ids_go_in_chunks_of_sixteen", t_completed_ids_go_in_chunks_of_sixteen},
            {"completed_rows_of_another_status_type_or_time_are_skipped",
             t_completed_rows_of_another_status_type_or_time_are_skipped},
            {"a_full_completed_page_is_not_the_end", t_a_full_completed_page_is_not_the_end},
            {"deleted_rows_are_voids_by_completion_or_creation_night",
             t_deleted_rows_are_voids_by_completion_or_creation_night},
            {"registers_map_to_door_bar_and_other", t_registers_map_to_door_bar_and_other},
            {"open_rows_put_the_paid_sum_and_list_their_ids", t_open_rows_put_the_paid_sum_and_list_their_ids},
            {"open_chunks_chain_prev_across_pages", t_open_chunks_chain_prev_across_pages},
            {"an_empty_last_open_page_sends_one_end_chunk", t_an_empty_last_open_page_sends_one_end_chunk},
            {"open_ids_out_of_order_mark_the_chunk_unsorted", t_open_ids_out_of_order_mark_the_chunk_unsorted})

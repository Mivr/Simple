#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashwire/tests/icashfx.h"

enum { THIRTY = 30, FULL_PAGE = 100, AT_LIMIT = 6, OVER_LIMIT = 7, WITH_STAND = 10, WITH_COMMENT = 11, TEXT_BYTES = 96 };

typedef struct {
    char id[16];
    char quoted[TEXT_BYTES];
    char plain[TEXT_BYTES];
    char order[16];
} spec_t;

static icash_session_t g_session;
static spec_t g_spec;

static const char *letters(char *out, const char *quote, size_t count) {
    size_t index;
    out[0] = 0;
    strncat(out, quote, TEXT_BYTES - 1u);
    for (index = 0; index < count; index++) strncat(out, "Ж", TEXT_BYTES - strlen(out) - 1u);
    strncat(out, quote, TEXT_BYTES - strlen(out) - 1u);
    return out;
}

static uint32_t id_at(uint32_t index) {
    return 2u * (index + 1u);
}

static int32_t order_at(uint32_t index) {
    return (int32_t)THIRTY - 2 - (int32_t)index;
}

static void name_at(uint32_t index, uint32_t id) {
    if (index == AT_LIMIT || index == OVER_LIMIT) {
        letters(g_spec.quoted, "'", index == AT_LIMIT ? 28u : 29u);
        letters(g_spec.plain, "", 28u);
        return;
    }
    snprintf(g_spec.plain, sizeof g_spec.plain, "Група %u", (unsigned)id);
    snprintf(g_spec.quoted, sizeof g_spec.quoted, "'%s'", g_spec.plain);
}

static icashfx_group_row_t row_at(uint32_t index) {
    icashfx_group_row_t row;
    uint32_t id = id_at(index);
    snprintf(g_spec.id, sizeof g_spec.id, "%u", (unsigned)id);
    snprintf(g_spec.order, sizeof g_spec.order, "%d", (int)order_at(index));
    name_at(index, id);
    row = icashfx_group_row(g_spec.id, g_spec.quoted, g_spec.order);
    if (index == WITH_STAND) row.stand = "2";
    if (index == WITH_STAND) row.stand_name = "'Бар до входа'";
    if (index == WITH_COMMENT) row.comment = "'Само в петък'";
    return row;
}

static bool listed_as_row(size_t command, uint32_t index, uint32_t prev) {
    uint32_t id = id_at(index);
    pos_group_t name;
    pos_put_category_t put = icashfx_put_category(id, prev, order_at(index), 0);
    name_at(index, id);
    name = icashfx_put_group(id, g_spec.plain, index == OVER_LIMIT ? POS_FLAG_NAME_CUT : 0);
    if (index == WITH_STAND || index == WITH_COMMENT) put.flags = POS_CATEGORY_FLAG_EXTRAS;
    if (index == WITH_STAND) put.stand = 2;
    if (index == WITH_STAND) memcpy(put.stand_name, "Бар до входа", strlen("Бар до входа"));
    return icashfx_listed_at(command, &name, &put);
}

static bool completed_at(size_t index, uint32_t last_group, uint32_t count) {
    pos_categories_complete_t complete = {last_group, count};
    return icashfx_command_is(index, POS_CATEGORIES_COMPLETE, &complete, sizeof complete);
}

static icash_done_t page_done(uint32_t rows, uint32_t total, uint32_t last_id, uint8_t flags) {
    icash_done_t done;
    memset(&done, 0, sizeof done);
    done.rows = rows;
    done.total = total;
    done.last_id = last_id;
    done.put = rows;
    done.answer = ICASH_ANSWER_DATA;
    done.flags = flags;
    return done;
}

static bool done_is(const icashfx_parsed_t *parsed, const icash_done_t *expected) {
    return parsed->outcome == CLUB_NET_OK && memcmp(&parsed->done, expected, sizeof *expected) == 0;
}

static icashfx_parsed_t page_of(uint32_t first, uint32_t count, const char *total, const icash_arg_t *arg) {
    uint32_t index;
    icashfx_session_open(&g_session);
    icashfx_groups_begin(total);
    for (index = first; index < first + count; index++) {
        icashfx_group_row_t row = row_at(index);
        icashfx_groups_add(&row);
    }
    return icashfx_groups_finish(&g_session, arg);
}

static bool rows_listed(uint32_t first, uint32_t count, uint32_t prev) {
    uint32_t index;
    for (index = first; index < first + count; index++) {
        if (!listed_as_row(2u * (index - first), index, index == first ? prev : id_at(index - 1u))) return false;
    }
    return true;
}

static void t_thirty_groups_with_cyrillic_names_fit_one_page(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    icashfx_parsed_t parsed = page_of(0, THIRTY, "30", &arg);
    icash_done_t done = page_done(THIRTY, THIRTY, id_at(THIRTY - 1u), ICASH_DONE_END);
    CHECK(t, done_is(&parsed, &done));
    CHECK_EQ_U64(t, parsed.commands, 2u * THIRTY + 1u);
    CHECK(t, rows_listed(0, THIRTY, 0));
    CHECK(t, completed_at(2u * THIRTY, id_at(THIRTY - 1u), THIRTY));
}

static void t_two_pages_chain_the_previous_id_and_the_count(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    icashfx_parsed_t parsed = page_of(0, FULL_PAGE, "130", &arg);
    icash_done_t done = page_done(FULL_PAGE, 130, id_at(FULL_PAGE - 1u), 0);
    CHECK(t, done_is(&parsed, &done));
    CHECK_EQ_U64(t, parsed.commands, 2u * FULL_PAGE);
    CHECK(t, rows_listed(0, FULL_PAGE, 0));
    arg.offset = FULL_PAGE;
    arg.prev_id = parsed.done.last_id;
    arg.count = parsed.done.put;
    parsed = page_of(FULL_PAGE, THIRTY, "130", &arg);
    done = page_done(THIRTY, 130, id_at(FULL_PAGE + THIRTY - 1u), ICASH_DONE_END);
    CHECK(t, done_is(&parsed, &done));
    CHECK_EQ_U64(t, parsed.commands, 2u * THIRTY + 1u);
    CHECK(t, rows_listed(FULL_PAGE, THIRTY, id_at(FULL_PAGE - 1u)));
    CHECK(t, completed_at(2u * THIRTY, id_at(FULL_PAGE + THIRTY - 1u), FULL_PAGE + THIRTY));
}

static void t_a_full_page_is_the_last_only_when_the_total_says_so(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    CHECK_EQ_U64(t, page_of(0, FULL_PAGE, "100", &arg).done.flags, ICASH_DONE_END);
    CHECK(t, completed_at(2u * FULL_PAGE, id_at(FULL_PAGE - 1u), FULL_PAGE));
    CHECK_EQ_U64(t, page_of(0, FULL_PAGE, "250", &arg).done.flags, 0);
    CHECK_EQ_U64(t, page_of(0, FULL_PAGE, NULL, &arg).done.flags, 0);
    CHECK_EQ_U64(t, icashfx_count(), 2u * FULL_PAGE);
    arg.offset = 200;
    CHECK_EQ_U64(t, page_of(0, FULL_PAGE, "300", &arg).done.flags, ICASH_DONE_END);
}

static icashfx_parsed_t ids_page(const char *const *ids, size_t count, const char *total, const icash_arg_t *arg) {
    size_t index;
    icashfx_session_open(&g_session);
    icashfx_groups_begin(total);
    for (index = 0; index < count; index++) {
        icashfx_group_row_t row = icashfx_group_row(ids[index], "'Бира'", "1");
        if (ids[index][0] == '8') row.name = "null";
        icashfx_groups_add(&row);
    }
    return icashfx_groups_finish(&g_session, arg);
}

static bool put_at(size_t index, uint32_t group, uint32_t prev) {
    pos_group_t name = icashfx_put_group(group, "Бира", 0);
    pos_put_category_t put = icashfx_put_category(group, prev, 1, 0);
    return icashfx_listed_at(index, &name, &put);
}

static void t_unsorted_rows_turn_gone_detection_off(ctest_t *t) {
    static const char *const ids[] = {"5", "9", "7", "12"};
    icash_arg_t arg = icashfx_arg();
    icashfx_parsed_t parsed = ids_page(ids, 4, "4", &arg);
    CHECK_EQ_U64(t, parsed.done.flags, ICASH_DONE_END | ICASH_DONE_UNSORTED);
    CHECK_EQ_U64(t, parsed.done.last_id, 12);
    CHECK(t, put_at(0, 5, 0) && put_at(2, 9, 5) && put_at(4, 7, 7) && put_at(6, 12, 12));
    CHECK(t, completed_at(8, 12, 0));
}

static void t_an_unsorted_earlier_page_or_a_bad_previous_id_stays_unsorted(ctest_t *t) {
    static const char *const ids[] = {"5", "9"};
    icash_arg_t arg = icashfx_arg();
    icashfx_parsed_t parsed;
    arg.prev_id = 3;
    arg.count = 4;
    arg.flags = ICASH_ARG_UNSORTED;
    parsed = ids_page(ids, 2, "2", &arg);
    CHECK_EQ_U64(t, parsed.done.flags, ICASH_DONE_END | ICASH_DONE_UNSORTED);
    CHECK(t, put_at(0, 5, 5) && put_at(2, 9, 9) && completed_at(4, 9, 0));
    arg.flags = 0;
    arg.prev_id = POS_GROUP_LOCAL + 1u;
    parsed = ids_page(ids, 2, "2", &arg);
    CHECK_EQ_U64(t, parsed.done.flags, ICASH_DONE_END | ICASH_DONE_UNSORTED);
    CHECK(t, put_at(0, 5, 5) && put_at(2, 9, 9) && completed_at(4, 9, 0));
}

static void t_an_invalid_row_is_still_the_previous_id_of_the_next(ctest_t *t) {
    static const char *const ids[] = {"5", "8", "11"};
    icash_arg_t arg = icashfx_arg();
    icashfx_parsed_t parsed = ids_page(ids, 3, "3", &arg);
    CHECK_EQ_U64(t, parsed.done.skipped, 1);
    CHECK_EQ_U64(t, parsed.done.put, 2);
    CHECK(t, put_at(0, 5, 0) && put_at(2, 11, 8) && completed_at(4, 11, 2));
}

static void t_an_empty_page_at_the_total_completes_with_the_count_so_far(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    icashfx_parsed_t parsed = ids_page(NULL, 0, "0", &arg);
    CHECK_EQ_U64(t, parsed.done.flags, ICASH_DONE_END);
    CHECK(t, parsed.commands == 1 && completed_at(0, 0, 0));
    arg.offset = FULL_PAGE;
    arg.prev_id = 140;
    arg.count = FULL_PAGE;
    parsed = ids_page(NULL, 0, "100", &arg);
    CHECK_EQ_U64(t, parsed.done.last_id, 140);
    CHECK(t, parsed.commands == 1 && completed_at(0, 140, FULL_PAGE));
}

static void t_a_group_list_without_its_array_or_broken_issues_nothing(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    icashfx_session_open(&g_session);
    CHECK_EQ_U64(t, icashfx_parse(&g_session, ICASH_OP_GROUPS, &arg, "{'status':1,'data':{}}").done.answer,
                 ICASH_ANSWER_MALFORMED);
    CHECK_EQ_U64(t, icashfx_parse(&g_session, ICASH_OP_GROUPS, &arg, "{'status':1,'data':{'Data':{}}}").outcome,
                 CLUB_NET_BAD_ANSWER);
    CHECK_EQ_U64(t, icashfx_parse(&g_session, ICASH_OP_GROUPS, &arg,
                                  "{'status':1,'data':{'Data':[{'SaleItemGroupID':5,'SaleItemGroupName':'Бира',"
                                  "'SaleItemGroupStandID':null,'SaleItemGroupOrder':1}],}}")
                        .commands,
                 0);
}

static void t_a_refused_sort_on_the_group_list_is_an_api_error(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    parsed = icashfx_parse(&g_session, ICASH_OP_GROUPS, &arg, "{'status':0,'error_message':'sort must be in list: x'}");
    CHECK_EQ_U64(t, parsed.outcome, CLUB_NET_REFUSED);
    CHECK_EQ_U64(t, parsed.done.answer, ICASH_ANSWER_API_ERROR);
    CHECK_EQ_U64(t, parsed.commands, 0);
}

static void t_a_command_that_is_not_taken_stops_the_page(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    icashfx_parsed_t parsed;
    icashfx_fail_at(1);
    parsed = page_of(0, 3, "3", &arg);
    icashfx_fail_at(ICASHFX_NO_FAILURE);
    CHECK_EQ_U64(t, parsed.done.answer, ICASH_ANSWER_MALFORMED);
    CHECK_EQ_U64(t, parsed.commands, 1);
}

CTEST_SUITE("icashwire_groups_list",
            {"thirty_groups_with_cyrillic_names_fit_one_page", t_thirty_groups_with_cyrillic_names_fit_one_page},
            {"two_pages_chain_the_previous_id_and_the_count", t_two_pages_chain_the_previous_id_and_the_count},
            {"a_full_page_is_the_last_only_when_the_total_says_so", t_a_full_page_is_the_last_only_when_the_total_says_so},
            {"unsorted_rows_turn_gone_detection_off", t_unsorted_rows_turn_gone_detection_off},
            {"an_unsorted_earlier_page_or_a_bad_previous_id_stays_unsorted",
             t_an_unsorted_earlier_page_or_a_bad_previous_id_stays_unsorted},
            {"an_invalid_row_is_still_the_previous_id_of_the_next", t_an_invalid_row_is_still_the_previous_id_of_the_next},
            {"an_empty_page_at_the_total_completes_with_the_count_so_far",
             t_an_empty_page_at_the_total_completes_with_the_count_so_far},
            {"a_group_list_without_its_array_or_broken_issues_nothing",
             t_a_group_list_without_its_array_or_broken_issues_nothing},
            {"a_refused_sort_on_the_group_list_is_an_api_error", t_a_refused_sort_on_the_group_list_is_an_api_error},
            {"a_command_that_is_not_taken_stops_the_page", t_a_command_that_is_not_taken_stops_the_page})

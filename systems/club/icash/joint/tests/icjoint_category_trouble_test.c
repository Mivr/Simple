#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/joint/tests/icjoint.h"

enum {
    COLD_EXCHANGES = 6,
    AT = IJ_NOW + 300,
    LATER = AT + 100,
    NEW_GROUP = IJ_CATEGORIES + 1,
    RETRY_AFTER_S = 30,
    CHANGED_GROUP = 6
};

static const char k_new_name[] = "Нова категория";
static const char k_refusal[] = "Групата не е записана";
static const char k_made_a_new_one[] = "the POS made a new category instead of changing this one";

static bool cold_start(void) {
    if (!ij_open(IJ_CONFIG_FULL)) return false;
    ij_seed_categories();
    return ij_ticks(IJ_NOW, AT) == COLD_EXCHANGES;
}

static void fault_next(ij_fault_t fault, ij_method_t method, uint16_t retry_after_s) {
    ij_pos.fault = (uint8_t)fault;
    ij_pos.fault_method = (uint8_t)method;
    ij_pos.fault_times = 1;
    ij_pos.retry_after_s = retry_after_s;
}

static void check_mirror(ctest_t *t, uint32_t exchanges) {
    CHECK_EQ_U64(t, ij_category_mismatches(), 0);
    CHECK_EQ_U64(t, ij_item_mismatches(), 0);
    CHECK_EQ_U64(t, ij_pos.trap_calls, 0);
    CHECK_EQ_U64(t, ij_pos.exchanges, exchanges);
}

static size_t categories_not_gone(void) {
    size_t count = 0;
    for (uint32_t group = 1; group <= IJ_CATEGORIES; group++) {
        pos_category_info_t info;
        if (pos_category(ij_catalog(), group, &info) && (info.flags & POS_CATEGORY_FLAG_GONE) == 0) count++;
    }
    return count;
}

static void t_a_short_page_below_its_total_is_continued_and_marks_nothing_gone(ctest_t *t) {
    CHECK(t, cold_start());
    fault_next(IJ_FAULT_SHORT, IJ_M_GROUPS, 0);
    ij_sync_now();
    CHECK_EQ_U64(t, ij_ticks(AT, LATER), 6);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_GROUPS], 1 + 2);
    CHECK_EQ_U64(t, ij_facts_of(POS_CATEGORY_GONE), 0);
    CHECK_EQ_U64(t, categories_not_gone(), IJ_CATEGORIES);
    check_mirror(t, COLD_EXCHANGES + 6);
    CHECK(t, ij_quiet());
}

static void t_a_list_without_a_total_marks_nothing_gone(ctest_t *t) {
    CHECK(t, cold_start());
    fault_next(IJ_FAULT_NO_TOTAL, IJ_M_GROUPS, 0);
    ij_sync_now();
    CHECK_EQ_U64(t, ij_ticks(AT, LATER), 5);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_GROUPS], 1 + 1);
    CHECK_EQ_U64(t, ij_facts_of(POS_CATEGORY_GONE), 0);
    CHECK_EQ_U64(t, categories_not_gone(), IJ_CATEGORIES);
    check_mirror(t, COLD_EXCHANGES + 5);
    CHECK(t, ij_quiet());
}

static void t_a_first_list_without_a_total_holds_category_pushes_back(ctest_t *t) {
    CHECK(t, ij_open(IJ_CONFIG_FULL));
    ij_seed_categories();
    CHECK(t, pos_group_is_local(ij_request_category_add(k_new_name, POS_CATEGORY_FIELD_NAME, 0)));
    fault_next(IJ_FAULT_NO_TOTAL, IJ_M_GROUPS, 0);
    CHECK_EQ_U64(t, ij_ticks(IJ_NOW, AT), COLD_EXCHANGES);
    CHECK_EQ_U64(t, ij_sync()->groups_listed, 0);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_GROUP_ADD], 0);
    ij_sync_now();
    CHECK_EQ_U64(t, ij_ticks(AT, LATER), 5 + 3);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_GROUP_ADD], 1);
    CHECK_EQ_U64(t, pos_category_of_key(ij_catalog(), 1), NEW_GROUP);
    check_mirror(t, COLD_EXCHANGES + 5 + 3);
    CHECK(t, ij_quiet());
}

static void t_a_rate_limited_category_add_waits_its_retry_after(ctest_t *t) {
    CHECK(t, cold_start());
    CHECK(t, pos_group_is_local(ij_request_category_add(k_new_name, POS_CATEGORY_FIELD_NAME, 0)));
    fault_next(IJ_FAULT_LIMITED, IJ_M_GROUP_ADD, RETRY_AFTER_S);
    CHECK_EQ_U64(t, ij_tick(AT), 1);
    CHECK_EQ_U64(t, ij_stats.last_outcome, CLUB_NET_LIMITED);
    CHECK_EQ_U64(t, ij_ticks(AT + 1, AT + RETRY_AFTER_S), 0);
    CHECK_EQ_U64(t, ij_ticks(AT + RETRY_AFTER_S, LATER), 3);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_GROUP_ADD], 2);
    CHECK_EQ_U64(t, ij_pos.n_groups, IJ_CATEGORIES + 1);
    CHECK_EQ_U64(t, pos_category_of_key(ij_catalog(), 1), NEW_GROUP);
    check_mirror(t, COLD_EXCHANGES + 4);
    CHECK(t, ij_quiet());
}

static void t_an_expired_session_during_a_category_add_logs_in_and_repeats(ctest_t *t) {
    CHECK(t, cold_start());
    CHECK(t, pos_group_is_local(ij_request_category_add(k_new_name, POS_CATEGORY_FIELD_NAME, 0)));
    fault_next(IJ_FAULT_EXPIRE, IJ_M_GROUP_ADD, 0);
    CHECK_EQ_U64(t, ij_tick(AT), 1);
    CHECK_EQ_U64(t, ij_stats.last_outcome, CLUB_NET_REFUSED);
    CHECK_EQ_U64(t, ij_tick(AT + 1), 1);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_LOGIN], 2);
    CHECK_EQ_U64(t, ij_ticks(AT + 2, LATER), 3);
    CHECK_EQ_U64(t, ij_pos.served[IJ_M_GROUP_ADD], 2);
    CHECK_EQ_U64(t, ij_pos.n_groups, IJ_CATEGORIES + 1);
    CHECK_EQ_U64(t, pos_category_of_key(ij_catalog(), 1), NEW_GROUP);
    check_mirror(t, COLD_EXCHANGES + 5);
    CHECK(t, ij_quiet());
}

static bool discarded(uint32_t local) {
    pos_group_id_t discard;
    memset(&discard, 0, sizeof discard);
    discard.group = local;
    return ij_command(POS_REQUEST_CATEGORY_DISCARD, &discard, sizeof discard) == HUB_OK &&
           ij_facts_of(POS_CATEGORY_DROPPED) == 1;
}

static void t_a_refused_category_add_shows_the_reason_and_can_be_discarded(ctest_t *t) {
    pos_category_info_t info;
    uint32_t local;
    CHECK(t, cold_start());
    local = ij_request_category_add(k_new_name, POS_CATEGORY_FIELD_NAME, 0);
    fault_next(IJ_FAULT_REFUSE, IJ_M_GROUP_ADD, 0);
    CHECK_EQ_U64(t, ij_tick(AT), 1);
    CHECK_EQ_U64(t, ij_stats.last_outcome, CLUB_NET_REFUSED);
    CHECK(t, pos_category(ij_catalog(), local, &info));
    CHECK_EQ_U64(t, info.sync, POS_SYNC_FAILED);
    CHECK(t, core_str_eq(info.reason, core_str_from_cstr(k_refusal)));
    CHECK_EQ_U64(t, ij_ticks(AT + 1, LATER), 2);
    CHECK(t, discarded(local));
    CHECK(t, !pos_category(ij_catalog(), local, &info));
    CHECK_EQ_U64(t, ij_ticks(LATER, LATER + 100), 0);
    CHECK_EQ_U64(t, ij_pos.n_groups, IJ_CATEGORIES);
    check_mirror(t, COLD_EXCHANGES + 3);
    CHECK(t, ij_quiet());
}

static void t_an_update_answered_as_a_creation_fails_the_change(ctest_t *t) {
    pos_category_info_t info;
    CHECK(t, cold_start());
    CHECK(t, ij_request_category_change(CHANGED_GROUP, POS_CATEGORY_FIELD_NAME, 0, "Нов мост"));
    fault_next(IJ_FAULT_CREATES, IJ_M_GROUP_ADD, 0);
    CHECK_EQ_U64(t, ij_tick(AT), 1);
    CHECK_EQ_U64(t, ij_stats.last_outcome, CLUB_NET_REFUSED);
    CHECK_EQ_U64(t, ij_ticks(AT + 1, LATER), 2);
    CHECK(t, pos_category(ij_catalog(), CHANGED_GROUP, &info));
    CHECK_EQ_U64(t, info.sync, POS_SYNC_FAILED);
    CHECK(t, core_str_eq(info.reason, core_str_from_cstr(k_made_a_new_one)));
    CHECK_EQ_STR(t, ij_group_of(CHANGED_GROUP)->name, "Мост");
    CHECK_EQ_U64(t, ij_pos.n_groups, IJ_CATEGORIES + 1);
    CHECK_EQ_U64(t, ij_ticks(LATER, LATER + 100), 0);
    check_mirror(t, COLD_EXCHANGES + 3);
    CHECK(t, ij_quiet());
}

CTEST_SUITE("icjoint_category_trouble",
            {"a_short_page_below_its_total_is_continued_marks_nothing_gone",
             t_a_short_page_below_its_total_is_continued_and_marks_nothing_gone},
            {"a_list_without_a_total_marks_nothing_gone", t_a_list_without_a_total_marks_nothing_gone},
            {"a_first_list_without_a_total_holds_category_pushes_back",
             t_a_first_list_without_a_total_holds_category_pushes_back},
            {"a_rate_limited_category_add_waits_its_retry_after",
             t_a_rate_limited_category_add_waits_its_retry_after},
            {"an_expired_session_during_a_category_add_logs_in_and_repeats",
             t_an_expired_session_during_a_category_add_logs_in_and_repeats},
            {"a_refused_category_add_shows_the_reason_and_can_be_discarded",
             t_a_refused_category_add_shows_the_reason_and_can_be_discarded},
            {"an_update_answered_as_a_creation_fails_the_change",
             t_an_update_answered_as_a_creation_fails_the_change})

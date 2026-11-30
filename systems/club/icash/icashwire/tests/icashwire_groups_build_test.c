#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashwire/tests/icashfx.h"

enum { DRINKS = 9, COFFEE = 12, NEW_ID = 30 };

static icash_session_t g_session;
static icash_session_t g_before;

static const char head[] = "api_key=k3y&nonce=1764964800&signature="
                           "AA8BF8891293D62535A8B39B3327EE7643E8CC60CEB0657F5F07D5EA8E72EE8A";
static const char ses[] = "&ses=0a1b2c3d4e5f60718293a4b5c6d7e8f9";
static const char shots[] = "%D0%A8%D0%BE%D1%82%D0%BE%D0%B2%D0%B5";
static const char cocktails[] = "%D0%9A%D0%BE%D0%BA%D1%82%D0%B5%D0%B9%D0%BB%D0%B8";
static const char coffee[] = "%D0%9A%D0%B0%D1%84%D0%B5";
static const char tonic[] = "%D0%A2%D0%BE%D0%BD%D0%B8%D0%BA";

static char g_expected[1024];
static char g_storage[ICASHFX_SCRATCH_BYTES];

static const char *body(const char *const *parts, size_t count) {
    size_t index;
    g_expected[0] = 0;
    for (index = 0; index < count; index++) strncat(g_expected, parts[index], sizeof g_expected - strlen(g_expected) - 1u);
    return g_expected;
}

static icash_arg_t push_arg(uint32_t change, uint32_t rev, uint32_t group) {
    icash_arg_t arg = icashfx_arg();
    arg.id = change;
    arg.rev = rev;
    arg.group = group;
    return arg;
}

static bool built_as(uint16_t operation, const icash_arg_t *arg, const char *path, const char *const *parts, size_t count) {
    club_request_t request;
    icashfx_session_open(&g_session);
    return icashfx_build(&g_session, operation, arg, &request) && icashfx_request_is(&request, path, body(parts, count));
}

static bool refused_in(const club_slices_t *slices, uint16_t operation, const icash_arg_t *arg) {
    club_config_t config = icashfx_config();
    club_net_wanted_t wanted = icashfx_wanted(operation, arg);
    core_buf_t scratch;
    club_request_t request;
    icashfx_session_open(&g_session);
    g_before = g_session;
    memset(&request, 0x5A, sizeof request);
    if (!core_buf_init(&scratch, g_storage, sizeof g_storage)) return false;
    if (icash_build(&g_session, &config, slices, &wanted, &scratch, &request)) return false;
    return memcmp(&g_before, &g_session, sizeof g_before) == 0 && ((const uint8_t *)&request)[0] == 0x5A &&
           core_buf_len(&scratch) == 0;
}

static bool refused(uint16_t operation, const icash_arg_t *arg) {
    club_slices_t slices = icashfx_slices();
    return refused_in(&slices, operation, arg);
}

static const void *no_slice(void *ctx, uint8_t slice) {
    (void)ctx;
    (void)slice;
    return NULL;
}

static void open_listed_catalog(void) {
    icashfx_catalog_open();
    icashfx_list_category(DRINKS, "Напитки", 0, -3, 0);
    icashfx_list_category(COFFEE, "Кафе", 0, 4, 0);
}

static void t_group_list_page_sorts_by_id_and_pages_by_offset(ctest_t *t) {
    icash_arg_t arg = icashfx_arg();
    const char *first[] = {head, ses, "&sort=SaleItemGroupID&order=ASC&offset=0&count=100"};
    const char *second[] = {head, ses, "&sort=SaleItemGroupID&order=ASC&offset=100&count=100"};
    CHECK(t, built_as(ICASH_OP_GROUPS, &arg, "get-sale-item-groups", first, 3));
    arg.offset = 100;
    arg.prev_id = 77;
    arg.count = 100;
    arg.flags = ICASH_ARG_UNSORTED | ICASH_ARG_SORT_OFF;
    CHECK(t, built_as(ICASH_OP_GROUPS, &arg, "get-sale-item-groups", second, 3));
}

static void t_group_add_without_an_order_sends_the_name_alone(ctest_t *t) {
    const char *parts[] = {head, ses, "&SaleItemGroupName=", shots};
    icash_arg_t arg;
    open_listed_catalog();
    arg = push_arg(icashfx_category_add("Шотове", 0, POS_CATEGORY_FIELD_NAME), 1, 0);
    CHECK_EQ_U64(t, arg.id, 1);
    CHECK(t, built_as(ICASH_OP_GROUP_ADD, &arg, "add-sale-item-group", parts, 4));
}

static void t_group_add_with_an_order_sends_it_after_the_name(ctest_t *t) {
    const char *parts[] = {head, ses, "&SaleItemGroupName=", shots, "&SaleItemGroupOrder=15"};
    icash_arg_t arg;
    open_listed_catalog();
    arg = push_arg(icashfx_category_add("Шотове", 15, POS_CATEGORY_FIELDS_ALL), 1, 0);
    CHECK(t, built_as(ICASH_OP_GROUP_ADD, &arg, "add-sale-item-group", parts, 5));
}

static void t_a_rename_sends_the_id_the_name_and_the_negative_pos_order(ctest_t *t) {
    const char *parts[] = {head, ses, "&EditSaleItemGroupID=9&SaleItemGroupName=", cocktails, "&SaleItemGroupOrder=-3"};
    icash_arg_t arg;
    open_listed_catalog();
    arg = push_arg(icashfx_category_change(DRINKS, "Коктейли", 0, POS_CATEGORY_FIELD_NAME), 1, DRINKS);
    CHECK(t, arg.id != 0);
    CHECK(t, built_as(ICASH_OP_GROUP_UPDATE, &arg, "add-sale-item-group", parts, 5));
}

static void t_a_new_order_alone_sends_the_mirrored_name_back(ctest_t *t) {
    const char *parts[] = {head, ses, "&EditSaleItemGroupID=12&SaleItemGroupName=", coffee, "&SaleItemGroupOrder=7"};
    icash_arg_t arg;
    open_listed_catalog();
    arg = push_arg(icashfx_category_change(COFFEE, NULL, 7, POS_CATEGORY_FIELD_ORDER), 1, COFFEE);
    CHECK(t, built_as(ICASH_OP_GROUP_UPDATE, &arg, "add-sale-item-group", parts, 5));
}

static void t_a_merged_change_sends_every_requested_value_at_its_rev(ctest_t *t) {
    const char *parts[] = {head, ses, "&EditSaleItemGroupID=12&SaleItemGroupName=", cocktails, "&SaleItemGroupOrder=0"};
    icash_arg_t arg;
    open_listed_catalog();
    arg = push_arg(icashfx_category_change(COFFEE, "Коктейли", 0, POS_CATEGORY_FIELD_NAME), 1, COFFEE);
    CHECK_EQ_U64(t, icashfx_category_change(COFFEE, NULL, 0, POS_CATEGORY_FIELD_ORDER), arg.id);
    CHECK(t, refused(ICASH_OP_GROUP_UPDATE, &arg));
    arg.rev = 2;
    CHECK(t, built_as(ICASH_OP_GROUP_UPDATE, &arg, "add-sale-item-group", parts, 5));
}

static void t_without_a_catalog_slice_a_group_write_is_refused(ctest_t *t) {
    club_slices_t without_function = {NULL, NULL};
    club_slices_t without_catalog = {NULL, no_slice};
    icash_arg_t arg;
    open_listed_catalog();
    arg = push_arg(icashfx_category_add("Шотове", 0, POS_CATEGORY_FIELD_NAME), 1, 0);
    CHECK(t, refused_in(&without_function, ICASH_OP_GROUP_ADD, &arg));
    CHECK(t, refused_in(&without_catalog, ICASH_OP_GROUP_ADD, &arg));
}

static void t_an_unknown_a_failed_or_a_stale_change_is_refused(ctest_t *t) {
    icash_arg_t arg;
    open_listed_catalog();
    arg = push_arg(99, 1, 0);
    CHECK(t, refused(ICASH_OP_GROUP_ADD, &arg));
    arg = push_arg(icashfx_category_add("Шотове", 0, POS_CATEGORY_FIELD_NAME), 2, 0);
    CHECK(t, refused(ICASH_OP_GROUP_ADD, &arg));
    arg.rev = 1;
    icashfx_category_refused(arg.id, 1);
    CHECK(t, refused(ICASH_OP_GROUP_ADD, &arg));
}

static void t_an_update_of_a_category_the_list_has_not_described_is_refused(ctest_t *t) {
    icash_arg_t arg;
    icashfx_catalog_open();
    arg = push_arg(icashfx_category_change(DRINKS, "Коктейли", 0, POS_CATEGORY_FIELD_NAME), 1, DRINKS);
    CHECK(t, arg.id != 0);
    CHECK(t, refused(ICASH_OP_GROUP_UPDATE, &arg));
    icashfx_list_category(DRINKS, "Напитки", 0, 2, 0);
    CHECK(t, !refused(ICASH_OP_GROUP_UPDATE, &arg));
}

static void t_an_update_of_a_category_that_gained_pos_settings_is_refused(ctest_t *t) {
    icash_arg_t arg;
    open_listed_catalog();
    arg = push_arg(icashfx_category_change(DRINKS, "Коктейли", 0, POS_CATEGORY_FIELD_NAME), 1, DRINKS);
    icashfx_list_category(DRINKS, "Напитки", 0, -3, POS_CATEGORY_FLAG_EXTRAS);
    CHECK(t, refused(ICASH_OP_GROUP_UPDATE, &arg));
}

static void t_an_update_of_a_cut_name_without_a_new_name_is_refused(ctest_t *t) {
    icash_arg_t arg;
    open_listed_catalog();
    arg = push_arg(icashfx_category_change(COFFEE, NULL, 7, POS_CATEGORY_FIELD_ORDER), 1, COFFEE);
    icashfx_list_category(COFFEE, "Кафе", POS_FLAG_NAME_CUT, 4, 0);
    CHECK(t, refused(ICASH_OP_GROUP_UPDATE, &arg));
}

static void t_the_op_must_match_the_kind_and_the_group(ctest_t *t) {
    icash_arg_t add, update;
    open_listed_catalog();
    add = push_arg(icashfx_category_add("Шотове", 0, POS_CATEGORY_FIELD_NAME), 1, 0);
    update = push_arg(icashfx_category_change(DRINKS, "Коктейли", 0, POS_CATEGORY_FIELD_NAME), 1, DRINKS);
    CHECK(t, refused(ICASH_OP_GROUP_UPDATE, &add));
    add.group = DRINKS;
    CHECK(t, refused(ICASH_OP_GROUP_ADD, &add));
    CHECK(t, refused(ICASH_OP_GROUP_UPDATE, &add));
    CHECK(t, refused(ICASH_OP_GROUP_ADD, &update));
    update.group = 0;
    CHECK(t, refused(ICASH_OP_GROUP_ADD, &update));
    CHECK(t, refused(ICASH_OP_GROUP_UPDATE, &update));
    update.group = COFFEE;
    CHECK(t, refused(ICASH_OP_GROUP_UPDATE, &update));
    update.group = DRINKS;
    CHECK(t, !refused(ICASH_OP_GROUP_UPDATE, &update));
}

static void t_a_product_for_a_local_category_waits_for_the_category_id(ctest_t *t) {
    const char *parts[] = {head, ses, "&SaleItemInventoryID=CLUB-3&SaleItemName=", tonic, "&SaleItemCashRegisterName=", tonic,
                           "&SaleItemType=PRODUCT&SaleItemPrimaryMeasureUnitID=1&SaleItemTaxGroupID=2"
                           "&SaleItemSellPrice=3.00&SaleItemForbidSales=0&SaleItemSaleItemGroupID=30"};
    uint32_t category;
    icash_arg_t arg;
    open_listed_catalog();
    category = icashfx_category_add("Шотове", 0, POS_CATEGORY_FIELD_NAME);
    arg = push_arg(icashfx_request_add_in("Тоник", 300, POS_GROUP_LOCAL + 1u), 1, 0);
    CHECK(t, arg.id != 0);
    CHECK(t, refused(ICASH_OP_ADD, &arg));
    icashfx_category_done(category, 1, NEW_ID);
    CHECK(t, built_as(ICASH_OP_ADD, &arg, "add-sale-item", parts, 7));
}

static void t_a_product_moved_into_a_local_category_is_refused(ctest_t *t) {
    pos_request_change_t change;
    icash_arg_t arg;
    open_listed_catalog();
    CHECK(t, icashfx_category_add("Шотове", 0, POS_CATEGORY_FIELD_NAME) != 0);
    memset(&change, 0, sizeof change);
    change.key = icashfx_key_of(41);
    change.mask = POS_FIELD_GROUP;
    change.group = POS_GROUP_LOCAL + 1u;
    arg = push_arg(icashfx_request_change(&change), 1, 0);
    CHECK(t, arg.id != 0);
    CHECK(t, refused(ICASH_OP_UPDATE, &arg));
}

CTEST_SUITE("icashwire_groups_build",
            {"group_list_page_sorts_by_id_and_pages_by_offset", t_group_list_page_sorts_by_id_and_pages_by_offset},
            {"group_add_without_an_order_sends_the_name_alone", t_group_add_without_an_order_sends_the_name_alone},
            {"group_add_with_an_order_sends_it_after_the_name", t_group_add_with_an_order_sends_it_after_the_name},
            {"a_rename_sends_the_id_the_name_and_the_negative_pos_order",
             t_a_rename_sends_the_id_the_name_and_the_negative_pos_order},
            {"a_new_order_alone_sends_the_mirrored_name_back", t_a_new_order_alone_sends_the_mirrored_name_back},
            {"a_merged_change_sends_every_requested_value_at_its_rev",
             t_a_merged_change_sends_every_requested_value_at_its_rev},
            {"without_a_catalog_slice_a_group_write_is_refused", t_without_a_catalog_slice_a_group_write_is_refused},
            {"an_unknown_a_failed_or_a_stale_change_is_refused", t_an_unknown_a_failed_or_a_stale_change_is_refused},
            {"an_update_of_a_category_the_list_has_not_described_is_refused",
             t_an_update_of_a_category_the_list_has_not_described_is_refused},
            {"an_update_of_a_category_that_gained_pos_settings_is_refused",
             t_an_update_of_a_category_that_gained_pos_settings_is_refused},
            {"an_update_of_a_cut_name_without_a_new_name_is_refused",
             t_an_update_of_a_cut_name_without_a_new_name_is_refused},
            {"the_op_must_match_the_kind_and_the_group", t_the_op_must_match_the_kind_and_the_group},
            {"a_product_for_a_local_category_waits_for_the_category_id",
             t_a_product_for_a_local_category_waits_for_the_category_id},
            {"a_product_moved_into_a_local_category_is_refused", t_a_product_moved_into_a_local_category_is_refused})

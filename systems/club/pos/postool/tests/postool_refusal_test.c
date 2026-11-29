#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/club/pos/postool/tests/ptfx.h"

static const char gin_line[] = "17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS";
static const char add_in_specials[] = "{\"name\":\"Punch\",\"category\":\"Specials\",\"price_cents\":500}";

static void expect_refused(ctest_t *t, unsigned tool, const char *args, const char *text) {
    CHECK(t, ptfx_call(tool, args));
    CHECK(t, ptfx_error());
    CHECK_EQ_STR(t, ptfx_text(), text);
}

static void expect_rejection_logged(ctest_t *t, uint8_t reason) {
    CHECK_EQ_U64(t, ptfx_fact_type(ptfx_logged() - 1), POS_REJECTED);
    CHECK_EQ_U64(t, ptfx_rejected(ptfx_logged() - 1).reason, reason);
}

static void open_menu(ctest_t *t) {
    CHECK(t, ptfx_open());
    ptfx_menu();
    CHECK_EQ_U64(t, ptfx_failures(), 0);
}

static void t_an_add_with_a_name_taken_in_the_category_is_refused(ctest_t *t) {
    char expected[256];
    core_buf_t text;
    open_menu(t);
    CHECK(t, core_buf_init(&text, expected, sizeof expected));
    core_buf_put_str(&text, core_str_from_cstr("Refused: 17 in Cocktails already has that name.\n"));
    core_buf_put_str(&text, core_str_from_cstr(gin_line));
    expect_refused(t, PTFX_ADD_PRODUCT, "{\"name\":\"gin TONIC\",\"category\":\"Cocktails\",\"price_cents\":500}",
                   core_buf_cstr(&text));
    expect_rejection_logged(t, POS_REJECT_DUPLICATE_NAME);
    expect_refused(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":18,\"name\":\"GIN TONIC\"}", core_buf_cstr(&text));
}

static void t_restoring_into_a_taken_name_is_refused_with_cyrillic_folding(ctest_t *t) {
    open_menu(t);
    CHECK(t, ptfx_call(PTFX_ADD_PRODUCT, "{\"name\":\"АЙРЯН\",\"category\":\"Soft drinks\",\"price_cents\":260}"));
    CHECK(t, !ptfx_error());
    expect_refused(t, PTFX_RESTORE_PRODUCT, "{\"product_id\":31}",
                   "Refused: new-8 in Soft drinks already has that name.\n"
                   "new-8 | АЙРЯН | 2.60 EUR | Soft drinks | on sale | change waiting");
    expect_rejection_logged(t, POS_REJECT_DUPLICATE_NAME);
}

static void t_a_category_without_a_product_on_the_pos_has_no_defaults(ctest_t *t) {
    open_menu(t);
    expect_refused(t, PTFX_ADD_PRODUCT, add_in_specials,
                   "Refused: no product of Specials is on the POS to copy the tax group and unit from; give tax_group "
                   "and unit (list_categories shows the values in use).");
    expect_rejection_logged(t, POS_REJECT_NO_DEFAULTS);
    CHECK(t, ptfx_call(PTFX_ADD_PRODUCT,
                       "{\"name\":\"Punch\",\"category\":\"Specials\",\"price_cents\":500,\"tax_group\":2,\"unit\":1}"));
    CHECK(t, !ptfx_error());
    CHECK_EQ_STR(t, ptfx_text(),
                 "Requested; not yet on the POS.\nnew-8 | Punch | 5.00 EUR | Specials | on sale | change waiting");
}

static void t_a_tax_group_or_unit_nobody_uses_is_refused(ctest_t *t) {
    open_menu(t);
    expect_refused(t, PTFX_ADD_PRODUCT, "{\"name\":\"Punch\",\"category\":\"5\",\"price_cents\":500,\"tax_group\":9}",
                   "Refused: no product on the POS uses tax group 9; list_categories shows the values in use.");
    expect_rejection_logged(t, POS_REJECT_UNKNOWN_TAX_GROUP);
    expect_refused(t, PTFX_ADD_PRODUCT, "{\"name\":\"Punch\",\"category\":\"5\",\"price_cents\":500,\"unit\":5}",
                   "Refused: no product on the POS uses unit 5; list_categories shows the values in use.");
    expect_rejection_logged(t, POS_REJECT_UNKNOWN_UNIT);
}

static void t_deleted_and_gone_products_cannot_be_changed(ctest_t *t) {
    pos_put_item_t deleted = ptfx_put_of(70, 300, PTFX_SPECIALS);
    open_menu(t);
    deleted.status = POS_STATUS_DELETED;
    ptfx_put(&deleted, "Old punch");
    ptfx_item(80, 350, PTFX_SPECIALS, "Summer punch");
    ptfx_pull_complete(75, 1);
    expect_refused(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":70,\"price_cents\":100}",
                   "Refused: 70 is deleted on the POS and cannot be changed here.");
    expect_rejection_logged(t, POS_REJECT_NOT_ON_POS);
    expect_refused(t, PTFX_RESTORE_PRODUCT, "{\"product_id\":80}",
                   "Refused: 80 is gone from the POS and cannot be changed here.");
    expect_refused(t, PTFX_REMOVE_PRODUCT, "{\"product_id\":\"new-9\"}",
                   "Refused: 80 is gone from the POS and cannot be changed here.");
}

static void t_a_full_catalog_refuses_an_add(ctest_t *t) {
    uint32_t pos_id;
    CHECK(t, ptfx_open());
    ptfx_group(PTFX_SOFT, "Soft drinks");
    for (pos_id = 1; pos_id <= POS_ITEMS_CAP; pos_id++) ptfx_item(pos_id, 100, PTFX_SOFT, "Water");
    CHECK_EQ_U64(t, ptfx_failures(), 0);
    expect_refused(t, PTFX_ADD_PRODUCT, "{\"name\":\"Tonic\",\"category\":\"Soft drinks\",\"price_cents\":100}",
                   "Refused: the catalog holds 512 products, the most it can.");
    expect_rejection_logged(t, POS_REJECT_ITEMS_FULL);
}

static void t_a_full_change_table_refuses_one_more_change(ctest_t *t) {
    uint32_t pos_id;
    char storage[64];
    CHECK(t, ptfx_open());
    ptfx_group(PTFX_SOFT, "Soft drinks");
    for (pos_id = 1; pos_id <= POS_CHANGES_CAP + 1; pos_id++) ptfx_item(pos_id, 100, PTFX_SOFT, "Water");
    for (pos_id = 1; pos_id <= POS_CHANGES_CAP; pos_id++) {
        core_buf_t text;
        CHECK(t, core_buf_init(&text, storage, sizeof storage));
        core_buf_put_str(&text, core_str_from_cstr("{\"price_cents\":200,\"product_id\":"));
        core_buf_put_u64(&text, pos_id);
        core_buf_put_char(&text, '}');
        CHECK(t, ptfx_call(PTFX_UPDATE_PRODUCT, core_buf_cstr(&text)) && !ptfx_error());
    }
    expect_refused(t, PTFX_REMOVE_PRODUCT, "{\"product_id\":257}",
                   "Refused: 256 changes are waiting or failed, the most the catalog holds; get_product_change lists "
                   "them.");
    expect_rejection_logged(t, POS_REJECT_CHANGES_FULL);
}

static void expect_injected(ctest_t *t, uint8_t reason, const char *text) {
    open_menu(t);
    ptfx_use_sink(PTFX_SINK_REJECTS, reason, 0);
    expect_refused(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":17,\"name\":\"Tonic\"}", text);
}

static void t_refusals_the_tool_prevents_still_read_plainly(ctest_t *t) {
    expect_injected(t, POS_REJECT_BAD_NAME, "Refused: the name is not valid text.");
    expect_injected(t, POS_REJECT_BAD_PRICE, "Refused: the price must be from 0.00 to 1000.00 EUR.");
    expect_injected(t, POS_REJECT_UNKNOWN_ITEM, "Refused: unknown product.");
    expect_injected(t, POS_REJECT_UNKNOWN_GROUP, "Refused: unknown category.");
}

static void t_any_other_reason_is_given_by_its_code(ctest_t *t) {
    expect_injected(t, POS_REJECT_BAD_COMMAND, "Refused: the catalog did not accept the request (reason 4).");
    expect_injected(t, POS_REJECT_STALE, "Refused: the catalog did not accept the request (reason 16).");
    expect_injected(t, 200, "Refused: the catalog did not accept the request (reason 200).");
}

static void t_a_duplicate_whose_other_product_is_unknown_still_reads(ctest_t *t) {
    open_menu(t);
    ptfx_use_sink(PTFX_SINK_REJECTS, POS_REJECT_DUPLICATE_NAME, 999);
    expect_refused(t, PTFX_ADD_PRODUCT, "{\"name\":\"Tonic\",\"category\":\"5\",\"price_cents\":1}",
                   "Refused: another product of that category already has that name.");
}

static void t_a_sink_that_fails_or_stays_silent_is_a_tool_error(ctest_t *t) {
    open_menu(t);
    ptfx_use_sink(PTFX_SINK_FAILS, 0, 0);
    expect_refused(t, PTFX_REMOVE_PRODUCT, "{\"product_id\":17}", "the catalog could not record the request");
    ptfx_use_sink(PTFX_SINK_SILENT, 0, 0);
    expect_refused(t, PTFX_REMOVE_PRODUCT, "{\"product_id\":17}", "the catalog did not answer the request");
    ptfx_use_sink(PTFX_SINK_HUB, 0, 0);
    CHECK(t, ptfx_call(PTFX_REMOVE_PRODUCT, "{\"product_id\":17}"));
    CHECK(t, !ptfx_error());
}

CTEST_SUITE("postool_refusal",
            {"an_add_with_a_name_taken_in_the_category_is_refused",
             t_an_add_with_a_name_taken_in_the_category_is_refused},
            {"restoring_into_a_taken_name_is_refused_with_cyrillic_folding",
             t_restoring_into_a_taken_name_is_refused_with_cyrillic_folding},
            {"a_category_without_a_product_on_the_pos_has_no_defaults",
             t_a_category_without_a_product_on_the_pos_has_no_defaults},
            {"a_tax_group_or_unit_nobody_uses_is_refused", t_a_tax_group_or_unit_nobody_uses_is_refused},
            {"deleted_and_gone_products_cannot_be_changed", t_deleted_and_gone_products_cannot_be_changed},
            {"a_full_catalog_refuses_an_add", t_a_full_catalog_refuses_an_add},
            {"a_full_change_table_refuses_one_more_change", t_a_full_change_table_refuses_one_more_change},
            {"refusals_the_tool_prevents_still_read_plainly", t_refusals_the_tool_prevents_still_read_plainly},
            {"any_other_reason_is_given_by_its_code", t_any_other_reason_is_given_by_its_code},
            {"a_duplicate_whose_other_product_is_unknown_still_reads",
             t_a_duplicate_whose_other_product_is_unknown_still_reads},
            {"a_sink_that_fails_or_stays_silent_is_a_tool_error", t_a_sink_that_fails_or_stays_silent_is_a_tool_error})

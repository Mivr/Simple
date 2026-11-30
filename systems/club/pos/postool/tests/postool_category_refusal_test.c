#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/pos/postool/tests/ptfx.h"

enum { MANY_DRINKS = 400, FIRST_DRINK = 1000 };

static const char cocktails[] =
    "5 | Cocktails | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order 3 | no stand | on the POS";
static const char hot[] =
    "7 | Hot drinks | 2 on sale, 0 retired | defaults: tax group 2, unit 1 | order 4 | no stand | on the POS";
static const char door[] = "12 | Вход | 1 on sale, 0 retired | defaults: tax group 2, unit 1 | order 7 | "
                           "stand Door printer | on the POS";
static const char add_summer[] = "{\"name\":\"Лятно меню\",\"order\":12}";
static const char water_into_summer[] =
    "{\"name\":\"Ледена вода\",\"category\":\"new-1\",\"price_cents\":300,\"tax_group\":2,\"unit\":1}";
static const char back_office[] = "a person can delete it in the POS back office (Стоки, Артикулни групи).";

static char storage[1024];

static void expect_refused(ctest_t *t, unsigned tool, const char *args, const char *text) {
    CHECK(t, ptfx_call(tool, args));
    CHECK(t, ptfx_error());
    CHECK_EQ_STR(t, ptfx_text(), text);
}

static const char *joined(const char *first, const char *second, const char *third) {
    core_buf_t text;
    if (!core_buf_init(&text, storage, sizeof storage)) return "";
    core_buf_put_str(&text, core_str_from_cstr(first));
    core_buf_put_str(&text, core_str_from_cstr(second));
    core_buf_put_str(&text, core_str_from_cstr(third));
    return core_buf_cstr(&text);
}

static void open_listed_menu(ctest_t *t) {
    CHECK(t, ptfx_open());
    ptfx_menu();
    ptfx_list_menu();
    CHECK_EQ_U64(t, ptfx_failures(), 0);
}

static void t_a_duplicate_name_is_refused_with_ascii_case_folded(ctest_t *t) {
    open_listed_menu(t);
    expect_refused(t, PTFX_ADD_CATEGORY, "{\"name\":\"HOT DRINKS\"}",
                   joined("Refused: category 7 already has that name.\n", hot, ""));
    expect_refused(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"5\",\"name\":\"hot Drinks\"}",
                   joined("Refused: category 7 already has that name.\n", hot, ""));
}

static void t_a_duplicate_name_is_refused_with_cyrillic_case_folded(ctest_t *t) {
    open_listed_menu(t);
    expect_refused(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"5\",\"name\":\"вХОД\"}",
                   joined("Refused: category 12 already has that name.\n", door, ""));
    CHECK(t, ptfx_call(PTFX_ADD_CATEGORY, add_summer));
    expect_refused(t, PTFX_ADD_CATEGORY, "{\"name\":\"ЛЯТНО МЕНЮ\"}",
                   "Refused: category new-1 already has that name.\nnew-1 | Лятно меню | 0 on sale, 0 retired | no "
                   "defaults | order 12 | no stand | change waiting | empty");
}

static void t_a_locked_category_is_refused_with_the_reason(ctest_t *t) {
    open_listed_menu(t);
    expect_refused(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"Вход\",\"name\":\"Entry\"}",
                   "Refused: category 12 has settings on the POS that a change sent from here would erase (a remark, a "
                   "picture, accounting codes or a stand); change it in the POS back office.");
}

static void t_a_cut_pos_name_needs_a_new_name(ctest_t *t) {
    open_listed_menu(t);
    ptfx_category(33, PTFX_SPECIALS, 2, "Long drinks served in the tall glasses at the back bar ok");
    expect_refused(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"33\",\"order\":1}",
                   "Refused: the POS name of category 33 is longer than 56 bytes and a change sent from here would cut "
                   "it; give a new name as well, or change it in the POS back office.");
    CHECK(t, ptfx_call(PTFX_UPDATE_CATEGORY, "{\"category\":\"33\",\"order\":1,\"name\":\"Long drinks\"}"));
    CHECK(t, !ptfx_error());
}

static void open_with_gone_categories(ctest_t *t) {
    CHECK(t, ptfx_open());
    ptfx_menu();
    ptfx_category(PTFX_COCKTAILS, 0, 3, "Cocktails");
    ptfx_category(PTFX_HOT, PTFX_COCKTAILS, 4, "Hot drinks");
    ptfx_category(PTFX_SOFT, PTFX_HOT, 5, "Soft drinks");
    ptfx_categories_complete(PTFX_SOFT, 3);
    CHECK_EQ_U64(t, ptfx_failures(), 0);
}

static void t_a_gone_category_is_refused_by_every_tool(ctest_t *t) {
    static const char gone[] = "Refused: category 15 is gone from the POS.";
    open_with_gone_categories(t);
    expect_refused(t, PTFX_ADD_PRODUCT, "{\"name\":\"Punch\",\"category\":\"15\",\"price_cents\":500,\"tax_group\":2,"
                                        "\"unit\":1}",
                   gone);
    expect_refused(t, PTFX_UPDATE_PRODUCT, "{\"product_id\":17,\"category\":\"15\"}", gone);
    expect_refused(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"15\",\"name\":\"Punches\"}", gone);
    expect_refused(t, PTFX_REMOVE_CATEGORY, "{\"category\":\"15\"}", gone);
    expect_refused(t, PTFX_REMOVE_CATEGORY, "{\"category\":\"Specials\"}",
                   "unknown category; list_categories shows them");
}

static void add_numbered_category(unsigned number) {
    char name[32] = "Категория ";
    size_t length = strlen(name);
    name[length] = (char)('0' + number / 10);
    name[length + 1] = (char)('0' + number % 10);
    core_buf_t args;
    char text[96];
    if (!core_buf_init(&args, text, sizeof text)) return;
    core_buf_put_str(&args, core_str_from_cstr("{\"name\":\""));
    core_buf_put_str(&args, core_str_from_cstr(name));
    core_buf_put_str(&args, core_str_from_cstr("\"}"));
    (void)ptfx_call(PTFX_ADD_CATEGORY, core_buf_cstr(&args));
}

static void t_a_full_catalog_refuses_the_sixty_fifth_category(ctest_t *t) {
    unsigned number;
    CHECK(t, ptfx_open());
    for (number = 0; number < POS_GROUPS_CAP; number++) {
        add_numbered_category(number);
        CHECK(t, !ptfx_error());
    }
    expect_refused(t, PTFX_ADD_CATEGORY, "{\"name\":\"One too many\"}",
                   "Refused: the catalog holds 64 categories, the most it can.");
    CHECK(t, ptfx_call(PTFX_LIST_CATEGORIES, NULL));
    CHECK(t, strncmp(ptfx_text(), "64 categories.\n", 15) == 0);
    CHECK(t, strlen(ptfx_text()) <= POSTOOL_TEXT_BUDGET);
}

static void expect_injected(ctest_t *t, uint8_t reason, uint32_t other, const char *text) {
    ptfx_use_sink(PTFX_SINK_REJECTS, reason, other);
    expect_refused(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"5\",\"name\":\"Cocktail bar\"}", text);
}

static void t_every_category_refusal_has_its_text(ctest_t *t) {
    open_listed_menu(t);
    expect_injected(t, POS_REJECT_BAD_NAME, 0, "Refused: the name is not valid text.");
    expect_injected(t, POS_REJECT_BAD_ORDER, 0, "Refused: the order must be a whole number from 0 to 9999.");
    expect_injected(t, POS_REJECT_UNKNOWN_GROUP, 0, "Refused: unknown category.");
    expect_injected(t, POS_REJECT_CATEGORY_GONE, 0, "Refused: category 5 is gone from the POS.");
    expect_injected(t, POS_REJECT_CATEGORY_LOCKED, 5,
                    "Refused: category 5 has settings on the POS that a change sent from here would erase (a remark, a "
                    "picture, accounting codes or a stand); change it in the POS back office.");
    expect_injected(t, POS_REJECT_CATEGORY_NAME_CUT, 0,
                    "Refused: the POS name of category 5 is longer than 56 bytes and a change sent from here would cut "
                    "it; give a new name as well, or change it in the POS back office.");
    expect_injected(t, POS_REJECT_DUPLICATE_NAME, PTFX_HOT, joined("Refused: category 7 already has that name.\n", hot,
                                                                   ""));
    expect_injected(t, POS_REJECT_GROUPS_FULL, 0, "Refused: the catalog holds 64 categories, the most it can.");
    expect_injected(t, POS_REJECT_CHANGES_FULL, 0, "Refused: the catalog did not accept the request (reason 3).");
    expect_injected(t, POS_REJECT_STALE, 0, "Refused: the catalog did not accept the request (reason 16).");
}

static void t_a_sink_that_fails_or_stays_silent_is_a_tool_error(ctest_t *t) {
    open_listed_menu(t);
    ptfx_use_sink(PTFX_SINK_FAILS, 0, 0);
    expect_refused(t, PTFX_ADD_CATEGORY, add_summer, "the catalog could not record the request");
    ptfx_use_sink(PTFX_SINK_SILENT, 0, 0);
    expect_refused(t, PTFX_ADD_CATEGORY, add_summer, "the catalog did not answer the request");
    expect_refused(t, PTFX_UPDATE_CATEGORY, "{\"category\":\"5\",\"order\":1}", "the catalog did not answer the request");
}

static void t_removing_a_category_with_products_lists_them(ctest_t *t) {
    size_t logged;
    open_listed_menu(t);
    logged = ptfx_logged();
    expect_refused(t, PTFX_REMOVE_CATEGORY, "{\"category\":\"Cocktails\"}",
                   joined("Refused: the POS does not let this server delete categories; category 5 (Cocktails) still "
                          "holds 2 products. Move them to another category with update_product, then a person can "
                          "delete it in the POS back office (Стоки, Артикулни групи).\n",
                          cocktails,
                          "\n17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS\n18 | Mojito | 7.00 EUR | "
                          "Cocktails | on sale | on the POS"));
    CHECK_EQ_U64(t, ptfx_logged(), logged);
}

static void t_removing_lists_retired_and_deleted_products_but_not_gone_ones(ctest_t *t) {
    pos_put_item_t deleted = ptfx_put_of(70, 300, PTFX_SPECIALS);
    open_listed_menu(t);
    expect_refused(t, PTFX_REMOVE_CATEGORY, "{\"category\":\"9\"}",
                   "Refused: the POS does not let this server delete categories; category 9 (Soft drinks) still holds 2 "
                   "products. Move them to another category with update_product, then a person can delete it in the POS "
                   "back office (Стоки, Артикулни групи).\n9 | Soft drinks | 1 on sale, 1 retired | defaults: tax group "
                   "2, unit 1 | order 5 | no stand | on the POS\n31 | Айрян | 2.50 EUR | Soft drinks | retired | on the "
                   "POS\n30 | Лимонада | 4.00 EUR | Soft drinks | on sale | on the POS");
    deleted.status = POS_STATUS_DELETED;
    ptfx_put(&deleted, "Old punch");
    ptfx_item(80, 350, PTFX_SPECIALS, "Summer punch");
    ptfx_pull_complete(75, 1);
    expect_refused(t, PTFX_REMOVE_CATEGORY, "{\"category\":\"Specials\"}",
                   "Refused: the POS does not let this server delete categories; category 15 (Specials) still holds 1 "
                   "product. Move them to another category with update_product, then a person can delete it in the POS "
                   "back office (Стоки, Артикулни групи).\n15 | Specials | 0 on sale, 0 retired, 1 deleted on the POS | "
                   "no defaults | order 9 | no stand | on the POS\n70 | Old punch | 3.00 EUR | Specials | deleted on the "
                   "POS | -");
}

static void t_removing_an_empty_category_says_where_to_delete_it(ctest_t *t) {
    size_t logged;
    open_listed_menu(t);
    logged = ptfx_logged();
    expect_refused(t, PTFX_REMOVE_CATEGORY, "{\"category\":\"15\"}",
                   joined("Refused: the POS does not let this server delete categories; category 15 (Specials) holds no "
                          "products, so ",
                          back_office,
                          "\n15 | Specials | 0 on sale, 0 retired | no defaults | order 9 | no stand | on the POS | "
                          "empty"));
    CHECK_EQ_U64(t, ptfx_logged(), logged);
}

static void t_removing_a_waiting_add_is_refused(ctest_t *t) {
    open_listed_menu(t);
    CHECK(t, ptfx_call(PTFX_ADD_CATEGORY, add_summer));
    expect_refused(t, PTFX_REMOVE_CATEGORY, "{\"category\":\"new-1\"}",
                   joined("Refused: category new-1 (Лятно меню) is still waiting to be added to the POS and cannot be "
                          "withdrawn now; once it is on the POS, ",
                          back_office,
                          "\nnew-1 | Лятно меню | 0 on sale, 0 retired | no defaults | order 12 | no stand | change "
                          "waiting | empty"));
}

static void t_removing_a_refused_add_discards_it(ctest_t *t) {
    open_listed_menu(t);
    CHECK(t, ptfx_call(PTFX_ADD_CATEGORY, add_summer));
    ptfx_category_refused(1, 1, "Group name refused");
    CHECK(t, ptfx_call(PTFX_REMOVE_CATEGORY, "{\"category\":\"Лятно меню\"}"));
    CHECK(t, !ptfx_error());
    CHECK_EQ_STR(t, ptfx_text(), "Removed; the POS had refused to add it, so it never reached the POS.");
    CHECK_EQ_U64(t, ptfx_fact_type(ptfx_logged() - 1), POS_CATEGORY_DROPPED);
    expect_refused(t, PTFX_REMOVE_CATEGORY, "{\"category\":\"new-1\"}", "unknown category; list_categories shows them");
    CHECK(t, ptfx_call(PTFX_LIST_CATEGORIES, NULL));
    CHECK(t, strncmp(ptfx_text(), "5 categories.\n", 14) == 0);
}

static void t_a_refused_add_with_products_waiting_is_not_discarded(ctest_t *t) {
    open_listed_menu(t);
    CHECK(t, ptfx_call(PTFX_ADD_CATEGORY, add_summer));
    CHECK(t, ptfx_call(PTFX_ADD_PRODUCT, water_into_summer));
    ptfx_category_refused(1, 1, "Group name refused");
    expect_refused(t, PTFX_REMOVE_CATEGORY, "{\"category\":\"new-1\"}",
                   "Refused: 1 product waits to go into category new-1 (Лятно меню); give them another category with "
                   "update_product, or remove them with remove_product, first.\nnew-8 | Ледена вода | 3.00 EUR | Лятно "
                   "меню | on sale | change waiting");
    CHECK(t, ptfx_call(PTFX_UPDATE_PRODUCT, "{\"product_id\":\"new-8\",\"category\":\"Specials\"}"));
    CHECK(t, ptfx_call(PTFX_REMOVE_CATEGORY, "{\"category\":\"new-1\"}"));
    CHECK_EQ_STR(t, ptfx_text(), "Removed; the POS had refused to add it, so it never reached the POS.");
}

static void add_many_drinks(void) {
    unsigned index;
    for (index = 0; index < MANY_DRINKS; index++) {
        char name[16] = "Drink 000";
        name[6] = (char)('0' + index / 100);
        name[7] = (char)('0' + index / 10 % 10);
        name[8] = (char)('0' + index % 10);
        ptfx_item(FIRST_DRINK + index, 700, PTFX_COCKTAILS, name);
    }
}

static size_t lines_of(const char *text) {
    size_t count = 1;
    for (; *text != '\0'; text++) count += *text == '\n';
    return count;
}

static void t_a_long_product_list_is_cut_at_the_budget(ctest_t *t) {
    static const char tail[] = " more not shown; list_products with category 5 and include_retired shows them.";
    static const char head[] =
        "Refused: the POS does not let this server delete categories; category 5 (Cocktails) still holds 402 products.";
    const char *text, *last;
    size_t shown;
    CHECK(t, ptfx_open());
    ptfx_menu();
    add_many_drinks();
    CHECK_EQ_U64(t, ptfx_failures(), 0);
    CHECK(t, ptfx_call(PTFX_REMOVE_CATEGORY, "{\"category\":\"5\"}"));
    CHECK(t, ptfx_error());
    text = ptfx_text();
    CHECK(t, strlen(text) <= POSTOOL_TEXT_BUDGET);
    CHECK(t, strncmp(text, head, sizeof head - 1) == 0);
    last = strrchr(text, '\n');
    CHECK(t, last != NULL && strlen(last) > strlen(tail) && strcmp(last + strlen(last) - strlen(tail), tail) == 0);
    shown = lines_of(text) - 3;
    CHECK(t, shown > 0 && shown < MANY_DRINKS + 2);
    CHECK_EQ_U64(t, strtoul(last + 1, NULL, 10), MANY_DRINKS + 2 - shown);
}

CTEST_SUITE("postool_category_refusal",
            {"a_duplicate_name_is_refused_with_ascii_case_folded", t_a_duplicate_name_is_refused_with_ascii_case_folded},
            {"a_duplicate_name_is_refused_with_cyrillic_case_folded",
             t_a_duplicate_name_is_refused_with_cyrillic_case_folded},
            {"a_locked_category_is_refused_with_the_reason", t_a_locked_category_is_refused_with_the_reason},
            {"a_cut_pos_name_needs_a_new_name", t_a_cut_pos_name_needs_a_new_name},
            {"a_gone_category_is_refused_by_every_tool", t_a_gone_category_is_refused_by_every_tool},
            {"a_full_catalog_refuses_the_sixty_fifth_category", t_a_full_catalog_refuses_the_sixty_fifth_category},
            {"every_category_refusal_has_its_text", t_every_category_refusal_has_its_text},
            {"a_sink_that_fails_or_stays_silent_is_a_tool_error", t_a_sink_that_fails_or_stays_silent_is_a_tool_error},
            {"removing_a_category_with_products_lists_them", t_removing_a_category_with_products_lists_them},
            {"removing_lists_retired_and_deleted_products_but_not_gone_ones",
             t_removing_lists_retired_and_deleted_products_but_not_gone_ones},
            {"removing_an_empty_category_says_where_to_delete_it", t_removing_an_empty_category_says_where_to_delete_it},
            {"removing_a_waiting_add_is_refused", t_removing_a_waiting_add_is_refused},
            {"removing_a_refused_add_discards_it", t_removing_a_refused_add_discards_it},
            {"a_refused_add_with_products_waiting_is_not_discarded",
             t_a_refused_add_with_products_waiting_is_not_discarded},
            {"a_long_product_list_is_cut_at_the_budget", t_a_long_product_list_is_cut_at_the_budget})

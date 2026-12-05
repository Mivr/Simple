#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "tools/convert/money/old/old_pos.h"
#include "tools/convert/money/tests/money_app.h"
#include "tools/convert/money/tests/money_kit.h"

enum { POKES = 6, KEY = 11, GROUP = 3, CHANGE = 5 };

typedef struct {
    uint8_t offset;
    uint8_t bytes;
    uint32_t value;
} poke;

typedef struct {
    uint16_t old_type;
    uint16_t kind;
    uint8_t bytes;
    uint8_t text_at;
    const char *text;
    poke pokes[POKES];
} pos_case;

static const pos_case CASES[OLD_POS_FACTS] = {
    {OLD_POS_ITEM_SET, POS_ITEM_SET, 64, 40, "SKU-1", {{0, 4, KEY}, {4, 4, 22}, {8, 4, 1999}, {36, 1, 1}, {37, 1, 1}, {39, 1, 2}}},
    {OLD_POS_ITEM_NAMED, POS_ITEM_NAMED, 64, 8, "Lemon soda", {{0, 4, KEY}, {4, 1, 1}}},
    {OLD_POS_ITEM_GONE, POS_ITEM_GONE, 8, 0, NULL, {{0, 4, KEY}}},
    {OLD_POS_ITEM_DROPPED, POS_ITEM_DROPPED, 8, 0, NULL, {{0, 4, KEY}}},
    {OLD_POS_GROUP_SET, POS_GROUP_SET, 64, 8, "Drinks", {{0, 4, GROUP}, {4, 1, 1}}},
    {OLD_POS_GROUP_DROPPED, POS_GROUP_DROPPED, 8, 0, NULL, {{0, 4, GROUP}}},
    {OLD_POS_CHANGE_SET, POS_CHANGE_SET, 32, 0, NULL, {{0, 4, CHANGE}, {4, 4, 1}, {8, 4, KEY}, {12, 4, 2450}, {28, 1, 1}, {29, 1, 15}}},
    {OLD_POS_CHANGE_NAMED, POS_CHANGE_NAMED, 64, 8, "Lemon soda large", {{0, 4, CHANGE}}},
    {OLD_POS_CHANGE_APPLIED, POS_CHANGE_APPLIED, 24, 0, NULL, {{0, 4, CHANGE}, {4, 4, 1}, {8, 4, KEY}, {12, 4, 22}, {16, 1, 1}}},
    {OLD_POS_CHANGE_FAILED, POS_CHANGE_FAILED, 72, 8, "till did not answer", {{0, 4, CHANGE}, {4, 4, 1}}},
    {OLD_POS_REJECTED, POS_REJECTED, 24, 0, NULL, {{0, 2, OLD_POS_PUT_ITEM + 3u}, {2, 1, 4}, {4, 4, KEY}}},
    {OLD_POS_CATEGORY_SET, POS_CATEGORY_SET, 68, 16, "Main bar", {{0, 4, GROUP}, {4, 4, 10}, {8, 4, 2}, {12, 1, 8}}},
    {OLD_POS_CATEGORY_GONE, POS_CATEGORY_GONE, 8, 0, NULL, {{0, 4, GROUP}}},
    {OLD_POS_CATEGORY_CHANGE_SET, POS_CATEGORY_CHANGE_SET, 72, 16, "Cocktails",
     {{0, 4, CHANGE}, {4, 4, 1}, {8, 4, GROUP}, {12, 2, 10}, {14, 1, 1}, {15, 1, 3}}},
    {OLD_POS_CATEGORY_APPLIED, POS_CATEGORY_APPLIED, 24, 0, NULL, {{0, 4, CHANGE}, {4, 4, 1}, {8, 4, GROUP}, {12, 4, 4}, {16, 1, 2}}},
    {OLD_POS_CATEGORY_FAILED, POS_CATEGORY_FAILED, 72, 8, "name taken", {{0, 4, CHANGE}, {4, 4, 1}}},
    {OLD_POS_CATEGORY_DROPPED, POS_CATEGORY_DROPPED, 8, 0, NULL, {{0, 4, GROUP}}},
};

static void fill(const pos_case *row, unsigned char *payload) {
    memset(payload, 0, CONVERT_OLD_PAYLOAD_BYTES);
    for (uint32_t index = 0; index < POKES && row->pokes[index].bytes != 0; index++) {
        for (uint32_t byte = 0; byte < row->pokes[index].bytes; byte++) {
            payload[row->pokes[index].offset + byte] = (unsigned char)(row->pokes[index].value >> (8u * byte));
        }
    }
    if (row->text != NULL) memcpy(payload + row->text_at, row->text, strlen(row->text));
}

static void check_case(ctest_t *test, uint32_t index) {
    const pos_case *row = &CASES[index];
    unsigned char payload[CONVERT_OLD_PAYLOAD_BYTES];
    int found;
    fill(row, payload);
    found = kit_one(row->old_type, payload, row->bytes, row->kind);
    CHECK(test, found >= 0);
    if (found < 0) return;
    CHECK_EQ_U64(test, kit_records[found].bytes, row->bytes);
    CHECK_EQ_MEM(test, kit_records[found].copy, row->bytes, payload, row->bytes);
    CHECK_EQ_U64(test, kit_records[found].head.kind, POS_ITEM_SET + (row->old_type - OLD_POS_ITEM_SET));
}

static void t_item_set_is_copied(ctest_t *test) { check_case(test, 0); }
static void t_item_named_is_copied(ctest_t *test) { check_case(test, 1); }
static void t_item_gone_is_copied(ctest_t *test) { check_case(test, 2); }
static void t_item_dropped_is_copied(ctest_t *test) { check_case(test, 3); }
static void t_group_set_is_copied(ctest_t *test) { check_case(test, 4); }
static void t_group_dropped_is_copied(ctest_t *test) { check_case(test, 5); }
static void t_change_set_is_copied(ctest_t *test) { check_case(test, 6); }
static void t_change_named_is_copied(ctest_t *test) { check_case(test, 7); }
static void t_change_applied_is_copied(ctest_t *test) { check_case(test, 8); }
static void t_change_failed_is_copied(ctest_t *test) { check_case(test, 9); }
static void t_rejected_keeps_the_old_command_id(ctest_t *test) { check_case(test, 10); }
static void t_category_set_is_copied(ctest_t *test) { check_case(test, 11); }
static void t_category_gone_is_copied(ctest_t *test) { check_case(test, 12); }
static void t_category_change_set_is_copied(ctest_t *test) { check_case(test, 13); }
static void t_category_applied_is_copied(ctest_t *test) { check_case(test, 14); }
static void t_category_failed_is_copied(ctest_t *test) { check_case(test, 15); }
static void t_category_dropped_is_copied(ctest_t *test) { check_case(test, 16); }

static void t_a_set_reserved_byte_stops(ctest_t *test) {
    unsigned char payload[CONVERT_OLD_PAYLOAD_BYTES];
    convert_report report;
    fill(&CASES[2], payload);
    payload[4] = 1;
    CHECK(test, kit_reset());
    kit_log(OLD_POS_ITEM_GONE, 0, payload, CASES[2].bytes);
    CHECK(test, kit_convert(&report) != CONVERT_OK);
}

static void t_the_real_pos_catalog_is_a_second_call_entry(ctest_t *test) {
    unsigned char payload[CONVERT_OLD_PAYLOAD_BYTES];
    convert_report report;
    fill(&CASES[2], payload);
    CHECK(test, kit_reset());
    kit_use(&money_real_pos_app);
    kit_log(OLD_POS_ITEM_GONE, 0, payload, CASES[2].bytes);
    CHECK_EQ_I64(test, kit_convert(&report), CONVERT_CALL_ENTRY);
    kit_use(&money_test_app);
}

CTEST_SUITE("money_convert_pos", {"item_set_is_copied", t_item_set_is_copied}, {"item_named_is_copied", t_item_named_is_copied},
            {"item_gone_is_copied", t_item_gone_is_copied}, {"item_dropped_is_copied", t_item_dropped_is_copied},
            {"group_set_is_copied", t_group_set_is_copied}, {"group_dropped_is_copied", t_group_dropped_is_copied},
            {"change_set_is_copied", t_change_set_is_copied}, {"change_named_is_copied", t_change_named_is_copied},
            {"change_applied_is_copied", t_change_applied_is_copied}, {"change_failed_is_copied", t_change_failed_is_copied},
            {"rejected_keeps_the_old_command_id", t_rejected_keeps_the_old_command_id},
            {"category_set_is_copied", t_category_set_is_copied}, {"category_gone_is_copied", t_category_gone_is_copied},
            {"category_change_set_is_copied", t_category_change_set_is_copied},
            {"category_applied_is_copied", t_category_applied_is_copied},
            {"category_failed_is_copied", t_category_failed_is_copied},
            {"category_dropped_is_copied", t_category_dropped_is_copied}, {"a_set_reserved_byte_stops", t_a_set_reserved_byte_stops},
            {"the_real_pos_catalog_is_a_second_call_entry", t_the_real_pos_catalog_is_a_second_call_entry})

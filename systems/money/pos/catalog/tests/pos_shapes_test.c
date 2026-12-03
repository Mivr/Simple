#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/catalog/tests/pos_kit.h"

enum { EVENT_BYTES_MAX = 65536, HEAD_BYTES = 32, CALL_ROWS = 9, FIRST_REQUEST = 11, FIRST_FACT = 16, FIRST_ANSWER = 33 };

typedef struct {
    const char *name;
    uint32_t fixed;
    uint32_t tail_max;
} entry_shape;

static const entry_shape shapes[POS_OWN_ENTRIES] = {
    {"pos.put_item", 64, 0}, {"pos.put_item_name", 64, 0}, {"pos.put_group", 64, 0}, {"pos.pull_complete", 8, 0},
    {"pos.put_category", 72, 0}, {"pos.put_category_name", 64, 0}, {"pos.categories_complete", 8, 0},
    {"pos.change_done", 16, 0}, {"pos.change_refused", 72, 0}, {"pos.category_done", 16, 0},
    {"pos.category_refused", 72, 0}, {"pos.request_add", 104, 0}, {"pos.request_change", 104, 0},
    {"pos.request_category_add", 96, 0}, {"pos.request_category_change", 96, 0},
    {"pos.request_category_discard", 40, 0}, {"pos.item_set", 64, 0}, {"pos.item_named", 64, 0},
    {"pos.item_gone", 8, 0}, {"pos.item_dropped", 8, 0}, {"pos.group_set", 64, 0}, {"pos.group_dropped", 8, 0},
    {"pos.change_set", 32, 0}, {"pos.change_named", 64, 0}, {"pos.change_applied", 24, 0},
    {"pos.change_failed", 72, 0}, {"pos.rejected", 24, 0}, {"pos.category_set", 68, 0},
    {"pos.category_gone", 8, 0}, {"pos.category_change_set", 72, 0}, {"pos.category_applied", 24, 0},
    {"pos.category_failed", 72, 0}, {"pos.category_dropped", 8, 0}, {"pos.answered_products", 64, 4096},
    {"pos.answered_categories", 48, 4096}, {"pos.imported_call", 8, 0}};

static const char *const call_rows[CALL_ROWS] = {
    "call.ticket.conn", "call.ticket.person", "call.ticket.tool", "call.ticket.caller", "call.ticket.reserved",
    "call.starts", "call.address.system", "call.address.slot", "call.args_bytes"};

static void t_every_own_entry_has_its_fixed_part_and_tail(ctest_t *test) {
    for (uint16_t index = 0; index < POS_OWN_ENTRIES; index++) {
        const ev_entry *entry = pos_kit_own_entry(index);
        CHECK_EQ_STR(test, entry->name, shapes[index].name);
        CHECK_EQ_U64(test, entry->fixed_bytes, shapes[index].fixed);
        CHECK_EQ_I64(test, entry->tail, shapes[index].tail_max == 0 ? EV_TAIL_NONE : EV_TAIL_TEXT);
        CHECK_EQ_U64(test, entry->tail_max_bytes, shapes[index].tail_max);
        CHECK_EQ_U64(test, evcat_payload_max(entry), shapes[index].fixed + shapes[index].tail_max);
    }
}

static void t_every_fixed_part_fits_and_every_tail_is_aligned(ctest_t *test) {
    for (uint16_t index = 0; index < POS_OWN_ENTRIES; index++) {
        const ev_entry *entry = pos_kit_own_entry(index);
        CHECK(test, entry->fixed_bytes <= 256);
        CHECK(test, entry->tail == EV_TAIL_NONE || entry->fixed_bytes % 8 == 0);
        CHECK(test, HEAD_BYTES + entry->fixed_bytes + entry->tail_max_bytes <= EVENT_BYTES_MAX);
        CHECK(test, entry->field_count <= EV_MAX_FIELDS);
    }
}

static void t_every_request_and_answer_starts_with_the_call_prefix(ctest_t *test) {
    for (uint16_t index = FIRST_REQUEST; index < FIRST_FACT; index++) {
        const ev_entry *entry = pos_kit_own_entry(index);
        for (uint16_t row = 0; row < CALL_ROWS; row++) CHECK_EQ_STR(test, entry->fields[row].name, call_rows[row]);
        CHECK_EQ_U64(test, entry->fields[CALL_ROWS].offset, CALL_REQUEST_BYTES);
    }
    for (uint16_t index = FIRST_ANSWER; index < FIRST_ANSWER + 2; index++) {
        const ev_entry *entry = pos_kit_own_entry(index);
        for (uint16_t row = 0; row < CALL_ROWS; row++) CHECK_EQ_STR(test, entry->fields[row].name, call_rows[row]);
    }
}

static void t_no_input_fact_or_import_carries_the_call_prefix(ctest_t *test) {
    for (uint16_t index = 0; index < FIRST_REQUEST; index++)
        CHECK(test, strncmp(pos_kit_own_entry(index)->fields[0].name, "call.", 5) != 0);
    for (uint16_t index = FIRST_FACT; index < FIRST_ANSWER; index++)
        CHECK(test, strncmp(pos_kit_own_entry(index)->fields[0].name, "call.", 5) != 0);
    CHECK(test, strncmp(pos_imported_call_entry.fields[0].name, "call.", 5) != 0);
}

static void t_the_facts_keep_the_old_layouts(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(pos_item_set), 64);
    CHECK_EQ_U64(test, sizeof(pos_item_named), 64);
    CHECK_EQ_U64(test, sizeof(pos_group), 64);
    CHECK_EQ_U64(test, sizeof(pos_key), 8);
    CHECK_EQ_U64(test, sizeof(pos_group_id), 8);
    CHECK_EQ_U64(test, sizeof(pos_change_set), 32);
    CHECK_EQ_U64(test, sizeof(pos_change_named), 64);
    CHECK_EQ_U64(test, sizeof(pos_change_applied), 24);
    CHECK_EQ_U64(test, sizeof(pos_failure), 72);
    CHECK_EQ_U64(test, sizeof(pos_rejected), 24);
    CHECK_EQ_U64(test, sizeof(pos_category_set), 68);
    CHECK_EQ_U64(test, sizeof(pos_category_change_set), 72);
    CHECK_EQ_U64(test, sizeof(pos_category_applied), 24);
    CHECK_EQ_U64(test, offsetof(pos_item_set, groups), 20);
    CHECK_EQ_U64(test, offsetof(pos_item_set, inv), 40);
    CHECK_EQ_U64(test, offsetof(pos_item_named, name), 8);
    CHECK_EQ_U64(test, offsetof(pos_failure, reason), 8);
    CHECK_EQ_U64(test, offsetof(pos_category_set, stand_name), 16);
    CHECK_EQ_U64(test, offsetof(pos_category_change_set, name), 16);
}

static void t_the_inputs_keep_the_old_layouts(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(pos_put_item), 64);
    CHECK_EQ_U64(test, sizeof(pos_put_name), 64);
    CHECK_EQ_U64(test, sizeof(pos_pull_complete), 8);
    CHECK_EQ_U64(test, sizeof(pos_change_done), 16);
    CHECK_EQ_U64(test, sizeof(pos_put_category), 72);
    CHECK_EQ_U64(test, sizeof(pos_categories_complete), 8);
    CHECK_EQ_U64(test, sizeof(pos_category_done), 16);
    CHECK_EQ_U64(test, offsetof(pos_put_item, inv), 40);
    CHECK_EQ_U64(test, offsetof(pos_put_item, reserved), 60);
    CHECK_EQ_U64(test, offsetof(pos_put_category, flags), 16);
    CHECK_EQ_U64(test, offsetof(pos_put_category, stand_name), 20);
    CHECK_EQ_U64(test, offsetof(pos_category_done, group), 8);
}

CTEST_SUITE("pos_shapes",
            {"every_own_entry_has_its_fixed_part_and_tail", t_every_own_entry_has_its_fixed_part_and_tail},
            {"every_fixed_part_fits_and_every_tail_is_aligned", t_every_fixed_part_fits_and_every_tail_is_aligned},
            {"every_request_and_answer_starts_with_the_call_prefix",
             t_every_request_and_answer_starts_with_the_call_prefix},
            {"no_input_fact_or_import_carries_the_call_prefix", t_no_input_fact_or_import_carries_the_call_prefix},
            {"the_facts_keep_the_old_layouts", t_the_facts_keep_the_old_layouts},
            {"the_inputs_keep_the_old_layouts", t_the_inputs_keep_the_old_layouts})

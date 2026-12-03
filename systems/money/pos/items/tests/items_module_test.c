#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/items/items.h"

static const uint16_t handled[] = {POS_PUT_ITEM, POS_PUT_ITEM_NAME, POS_PUT_GROUP, POS_PULL_COMPLETE};

static const uint16_t folded[] = {
    POS_ITEM_SET,       POS_ITEM_NAMED,       POS_ITEM_GONE,          POS_ITEM_DROPPED,  POS_GROUP_SET,
    POS_GROUP_DROPPED,  POS_CHANGE_SET,       POS_CHANGE_NAMED,       POS_CHANGE_APPLIED, POS_CHANGE_FAILED,
    POS_REJECTED,       POS_CATEGORY_SET,     POS_CATEGORY_GONE,      POS_CATEGORY_CHANGE_SET,
    POS_CATEGORY_APPLIED, POS_CATEGORY_FAILED, POS_CATEGORY_DROPPED,
};

static const ev_handler *handler_of(uint16_t kind) {
    for (uint32_t index = 0; index < items_module.handler_count; index++) {
        if (items_module.handlers[index].kind == kind) return &items_module.handlers[index];
    }
    return NULL;
}

static uint16_t most_of(uint16_t handler, uint16_t kind) {
    const ev_handler *found = handler_of(handler);
    for (uint32_t index = 0; found != NULL && index < found->emit_count; index++) {
        if (found->emits[index].kind == kind) return found->emits[index].most;
    }
    return 0;
}

static bool folds(uint16_t kind) {
    const ev_selector *selector = &items_module.selectors[0];
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return selector->folds[index].fold != NULL;
    }
    return false;
}

static void t_the_module_owns_the_menu_selector_and_reads_it(ctest_t *test) {
    CHECK_EQ_STR(test, items_module.name, "pos.items");
    CHECK_EQ_U64(test, items_module.selector_count, 1);
    CHECK_EQ_STR(test, items_module.selectors[0].name, "pos.menu");
    CHECK_EQ_U64(test, items_module.selectors[0].offset, 0);
    CHECK_EQ_U64(test, items_module.selectors[0].bytes, sizeof(items_menu));
    CHECK_EQ_U64(test, items_module.state_bytes, sizeof(items_state));
    CHECK_EQ_U64(test, items_module.read_count, 1);
    CHECK_EQ_STR(test, items_module.reads[0].selector, "pos.menu");
    CHECK_EQ_U64(test, items_module.reads[0].bytes, sizeof(items_menu));
}

static void t_every_menu_fact_has_one_fold(ctest_t *test) {
    CHECK_EQ_U64(test, items_module.selectors[0].fold_count, sizeof folded / sizeof folded[0]);
    for (uint32_t index = 0; index < sizeof folded / sizeof folded[0]; index++) CHECK(test, folds(folded[index]));
    CHECK(test, !folds(POS_PUT_ITEM));
}

static void t_the_four_inputs_are_handled_with_their_emits(ctest_t *test) {
    CHECK_EQ_U64(test, items_module.handler_count, sizeof handled / sizeof handled[0]);
    for (uint32_t index = 0; index < sizeof handled / sizeof handled[0]; index++) {
        CHECK(test, handler_of(handled[index]) != NULL);
    }
    CHECK_EQ_U64(test, most_of(POS_PUT_ITEM, POS_ITEM_GONE), ITEMS_GONE_PER_PUT);
    CHECK_EQ_U64(test, most_of(POS_PUT_ITEM, POS_ITEM_SET), 1);
    CHECK_EQ_U64(test, most_of(POS_PUT_ITEM, POS_CHANGE_APPLIED), 1);
    CHECK_EQ_U64(test, most_of(POS_PUT_ITEM, POS_REJECTED), 1);
    CHECK_EQ_U64(test, most_of(POS_PUT_ITEM_NAME, POS_ITEM_NAMED), 1);
    CHECK_EQ_U64(test, most_of(POS_PUT_GROUP, POS_GROUP_DROPPED), 1);
    CHECK_EQ_U64(test, most_of(POS_PUT_GROUP, POS_CATEGORY_APPLIED), 1);
    CHECK_EQ_U64(test, most_of(POS_PULL_COMPLETE, POS_ITEM_GONE), ITEMS_GONE_PER_PULL);
    CHECK_EQ_U64(test, most_of(POS_PULL_COMPLETE, POS_REJECTED), 0);
}

CTEST_SUITE("items_module",
    {"the_module_owns_the_menu_selector_and_reads_it", t_the_module_owns_the_menu_selector_and_reads_it},
    {"every_menu_fact_has_one_fold", t_every_menu_fact_has_one_fold},
    {"the_four_inputs_are_handled_with_their_emits", t_the_four_inputs_are_handled_with_their_emits})

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argtext/argtext.h"
#include "systems/money/pos/pos_ask/src/pos_ask_glue.h"

static const char *const pos_ask_products_names[] = {"category", "search", "include_retired", "offset"};

static const args_keys pos_ask_products_keys = {
    .names = pos_ask_products_names, .count = 4, .echo = ARGS_ECHO_NONE,
    .before = "unknown argument; the arguments are category, search, include_retired and offset", .after = ""};

static const char *const pos_ask_change_names[] = {"product_id", "offset"};

static const args_keys pos_ask_change_keys = {.names = pos_ask_change_names, .count = 2, .echo = ARGS_ECHO_NONE,
                                              .before = "unknown argument; the arguments are product_id and offset",
                                              .after = ""};

static const char pos_ask_search_rule[] = "search must be 1 to 56 bytes of text";

static const args_field pos_ask_search_field = {.name = "search", .missing = NULL, .wrong = pos_ask_search_rule,
                                                .bad = NULL, .low = 0, .high = 0};

static const args_field pos_ask_retired_field = {.name = "include_retired", .missing = NULL,
                                                 .wrong = "include_retired must be true or false", .bad = NULL,
                                                 .low = 0, .high = 0};

static const args_field pos_ask_products_offset = {.name = "offset", .missing = NULL,
                                                   .wrong = "offset must be a whole number from 0 to 512", .bad = NULL,
                                                   .low = 0, .high = POS_ITEMS_CAP};

static const args_field pos_ask_changes_offset = {.name = "offset", .missing = NULL,
                                                  .wrong = "offset must be a whole number from 0 to 256", .bad = NULL,
                                                  .low = 0, .high = POS_CHANGES_CAP};

_Static_assert(POS_ITEMS_CAP == 512 && POS_CHANGES_CAP == 256, "the offset rules name 512 and 256");
_Static_assert(POS_ITEMS_CAP <= POS_LIST_OFFSET_MAX, "every offset fits the answer's range");

static void pos_ask_search(const pos_ask_run *run, core_str_t *search) {
    core_str_t written = {NULL, 0};
    if (args_string(run->reader, &pos_ask_search_field, &written) != ARGS_GIVEN) return;
    written = core_str_trim(written);
    if (written.len == 0u || written.len > POS_NAME_BYTES) {
        args_fail(run->reader, pos_ask_search_rule);
        return;
    }
    *search = written;
}

void pos_ask_list_products(const pos_ask_run *run) {
    pos_answered_products answered = {.outcome = POS_OUTCOME_READ};
    args_ref category = {.number = 0};
    core_str_t search = {NULL, 0};
    bool retired = false;
    uint64_t offset = 0;
    (void)args_known(run->reader, &pos_ask_products_keys);
    args_rc by_category = argpick_category(run->reader, &pos_ask_category_optional, &category);
    pos_ask_search(run, &search);
    (void)args_bool(run->reader, &pos_ask_retired_field, &retired);
    (void)args_u64(run->reader, &pos_ask_products_offset, &offset);
    if (by_category == ARGS_GIVEN && !args_failing(run->reader)) answered.group = pos_ask_find_category(run, &category);
    if (args_failing(run->reader)) {
        pos_ask_refuse(run);
        return;
    }
    answered.include_retired = retired ? 1u : 0u;
    answered.offset = (uint32_t)offset;
    pos_ask_answer_products(run, &answered, search);
}

void pos_ask_get_product_change(const pos_ask_run *run) {
    pos_answered_products answered = {.outcome = POS_OUTCOME_READ};
    uint64_t product = 0;
    uint64_t offset = 0;
    (void)args_known(run->reader, &pos_ask_change_keys);
    args_rc by_product = argtext_product_id(run->reader, &pos_ask_product_optional, &product);
    (void)args_u64(run->reader, &pos_ask_changes_offset, &offset);
    if (by_product == ARGS_GIVEN && !args_failing(run->reader)) answered.key = pos_ask_find_product(run, product);
    if (args_failing(run->reader)) {
        pos_ask_refuse(run);
        return;
    }
    answered.offset = (uint32_t)offset;
    pos_ask_answer_products(run, &answered, (core_str_t){NULL, 0});
}

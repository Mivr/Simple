#include <string.h>

#include "systems/money/pos/changes/tests/changes_bench.h"

uint32_t changes_bench_outputs(void) {
    return evtest_output_count(&changes_bench_kit()->bench);
}

const unsigned char *changes_bench_payload(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&changes_bench_kit()->bench, index, &head, &payload)) return NULL;
    return payload;
}

uint16_t bench_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&changes_bench_kit()->bench, index, &head, &payload)) return BENCH_NO_KIND;
    return head.kind;
}

uint32_t bench_facts(void) {
    uint32_t count = changes_bench_outputs();
    if (count == 0) return 0;
    uint16_t last = bench_kind(count - 1u);
    return last == POS_ANSWERED_PRODUCTS || last == POS_ANSWERED_CATEGORIES ? count - 1u : count;
}

static void copy_fact(uint32_t index, uint16_t kind, void *fact, size_t bytes) {
    memset(fact, 0xFF, bytes);
    if (bench_kind(index) == kind) memcpy(fact, changes_bench_payload(index), bytes);
}

pos_rejected bench_rejected(uint32_t index) {
    pos_rejected rejected;
    copy_fact(index, POS_REJECTED, &rejected, sizeof rejected);
    return rejected;
}

uint8_t bench_reason(uint32_t index) {
    return bench_rejected(index).reason;
}

const pos_answered_products *bench_answered_products(void) {
    static pos_answered_products answered;
    uint32_t last = changes_bench_outputs() == 0 ? 0 : changes_bench_outputs() - 1u;
    copy_fact(last, POS_ANSWERED_PRODUCTS, &answered, sizeof answered);
    return &answered;
}

const pos_answered_categories *bench_answered_categories(void) {
    static pos_answered_categories answered;
    uint32_t last = changes_bench_outputs() == 0 ? 0 : changes_bench_outputs() - 1u;
    copy_fact(last, POS_ANSWERED_CATEGORIES, &answered, sizeof answered);
    return &answered;
}

const pos_change_set *bench_set_fact(uint32_t index) {
    static pos_change_set set;
    copy_fact(index, POS_CHANGE_SET, &set, sizeof set);
    return &set;
}

const pos_change_applied *bench_applied_fact(uint32_t index) {
    static pos_change_applied applied;
    copy_fact(index, POS_CHANGE_APPLIED, &applied, sizeof applied);
    return &applied;
}

const pos_failure *bench_failed_fact(uint32_t index) {
    static pos_failure failed;
    uint16_t kind = bench_kind(index) == POS_CATEGORY_FAILED ? POS_CATEGORY_FAILED : POS_CHANGE_FAILED;
    copy_fact(index, kind, &failed, sizeof failed);
    return &failed;
}

const pos_category_change_set *bench_category_set_fact(uint32_t index) {
    static pos_category_change_set set;
    copy_fact(index, POS_CATEGORY_CHANGE_SET, &set, sizeof set);
    return &set;
}

const pos_category_applied *bench_category_applied_fact(uint32_t index) {
    static pos_category_applied applied;
    copy_fact(index, POS_CATEGORY_APPLIED, &applied, sizeof applied);
    return &applied;
}

const pos_category_set *bench_listing_fact(uint32_t index) {
    static pos_category_set set;
    copy_fact(index, POS_CATEGORY_SET, &set, sizeof set);
    return &set;
}

const pos_group *bench_group_fact(uint32_t index) {
    static pos_group set;
    copy_fact(index, POS_GROUP_SET, &set, sizeof set);
    return &set;
}

uint32_t bench_group_of(uint32_t index) {
    pos_group_id fact = {.group = UINT32_MAX};
    uint16_t kind = bench_kind(index);
    bool known = kind == POS_CATEGORY_GONE || kind == POS_CATEGORY_DROPPED || kind == POS_GROUP_DROPPED;
    if (known) memcpy(&fact, changes_bench_payload(index), sizeof fact);
    return fact.group;
}

bool bench_named(uint32_t key, const char *name) {
    return changes_bench_is(bench_view(key)->name, name);
}

bool bench_inv_is(uint32_t key, const char *inv) {
    return changes_bench_is(bench_view(key)->inv, inv);
}

bool bench_category_named(uint32_t group, const char *name) {
    const items_category_info *info = bench_category(group);
    return info->group != UINT32_MAX && changes_bench_is(info->name, name);
}

bool bench_failed_is(uint32_t index, uint32_t change, const char *reason) {
    const pos_failure *failed = bench_failed_fact(index);
    return failed->change == change && strncmp(failed->reason, reason, sizeof failed->reason) == 0 &&
           strlen(reason) <= sizeof failed->reason;
}

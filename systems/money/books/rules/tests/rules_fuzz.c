#include <string.h>

#include "systems/money/books/rules/tests/rules_bench.h"
#include "systems/money/books/rules/tests/rules_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { KIT_ONE_IN = 64 };

static model_world model;
static model_range range;
static uint64_t runs_seen;

static void compare_candidate(const rules_candidate *real, const model_candidate *expected) {
    rules_fuzz_require(real->rule == expected->rule && real->kind == expected->kind);
    rules_fuzz_require(real->reason == expected->reason && real->undocumented == expected->undocumented);
    rules_fuzz_require(real->certain == expected->certain && real->transit == expected->transit);
    rules_fuzz_require(real->night == expected->night && real->ref_count == expected->ref_count);
    for (uint32_t place = 0; place < RULES_REFS_MAX; place++) rules_fuzz_require(real->refs[place] == expected->refs[place]);
}

static void compare_plan(const rules_item *item, const model_item *expected, int32_t chosen) {
    static rules_plan plan;
    static model_plan wanted;
    int64_t cents = 0;
    rules_model_plan_of(&model, expected, &expected->candidates[chosen], &wanted);
    rules_fuzz_require(rules_plan_of(world_inputs(), item, &item->candidates[chosen], &plan) == wanted.fits);
    rules_fuzz_require(plan.count == wanted.count);
    for (uint32_t member = 0; member < plan.count; member++) {
        bool known = rules_allocation(world_inputs(), &plan, member, &cents);
        rules_fuzz_require(plan.members[member].kind == wanted.kinds[member] && plan.members[member].ref == wanted.refs[member]);
        rules_fuzz_require(known == (wanted.cents[member] != INT64_MIN));
        rules_fuzz_require(!known || cents == wanted.cents[member]);
    }
}

static void compare_item(rules_item *item, uint32_t ref) {
    static model_item expected;
    const rules_candidate *applied;
    int32_t chosen;
    memset(&expected, 0, sizeof expected);
    expected.item = ref;
    expected.source = item->source;
    rules_fuzz_require(item->item == ref);
    rules_fuzz_require(rules_find(world_inputs(), item) == rules_model_find(&model, &expected));
    rules_fuzz_require(item->count == expected.count);
    for (uint32_t place = 0; place < item->count; place++) compare_candidate(&item->candidates[place], &expected.candidates[place]);
    applied = rules_to_apply(item);
    chosen = model_applied(&expected);
    rules_fuzz_require(applied == (chosen < 0 ? NULL : &item->candidates[chosen]));
    if (item->count > 0) compare_plan(item, &expected, chosen < 0 ? 0 : chosen);
}

static void compare_items(void) {
    rules_range real = {.from_day = range.from_day, .to_day = range.to_day, .account = range.account, .source = range.source};
    rules_cursor cursor;
    rules_item item;
    uint32_t refs[MODEL_ITEMS], count = model_items(&model, &range, refs), seen = 0;
    rules_tally tally;
    uint32_t items = 0, certain = 0;
    rules_cursor_start(&cursor);
    while (rules_next_item(world_inputs(), &real, &cursor, &item)) {
        rules_fuzz_require(seen < count);
        compare_item(&item, refs[seen++]);
    }
    rules_fuzz_require(seen == count);
    model_tally(&model, &range, &items, &certain);
    rules_fuzz_require(rules_tally_of(world_inputs(), &real, &tally));
    rules_fuzz_require(tally.items == items && tally.certain == certain);
}

static void compare_answer(bool kit_run) {
    rules_range real = {.from_day = range.from_day, .to_day = range.to_day, .account = range.account, .source = range.source};
    books_suggest request = rules_bench_request(&real, 0);
    books_answered direct, kit;
    uint32_t items = 0, certain = 0;
    bool used = model.draft_used;
    model.draft_used = false;
    model_tally(&model, &range, &items, &certain);
    model.draft_used = used;
    rules_fuzz_require(rules_bench_direct(&request, 5, &direct));
    rules_fuzz_require(direct.outcome == BOOKS_OUTCOME_READ && direct.count == items && direct.item == certain);
    if (!kit_run) return;
    rules_fuzz_require(rules_bench_open());
    rules_fuzz_require(bench_suggest(&request) == EVTEST_OK && rules_bench_outputs() == 1u);
    kit = rules_bench_answer();
    rules_fuzz_require(memcmp(&kit, &direct, sizeof kit) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader reader = {.data = data, .size = size, .position = 0};
    bool kit_run = runs_seen++ % KIT_ONE_IN == 0;
    fuzz_decode(&reader, &model, &range);
    rules_fuzz_build(&model);
    compare_items();
    compare_answer(kit_run);
    return 0;
}

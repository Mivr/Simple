#include <string.h>

#include "systems/money/pos/pos_ask/tests/pos_ask_model.h"

typedef struct model_state {
    const model_call *call;
    const items_menu *menu;
    const char *text;
} model_state;

typedef struct model_values {
    const char *name;
    size_t name_bytes;
    bool named;
    const char *category;
    bool priced;
    int32_t price;
} model_values;

static const char name_rule[] =
    "name must be 1 to 56 bytes of text (about 28 Cyrillic or 56 Latin letters) without control characters";
static const char unknown_category[] = "unknown category; list_categories shows them";

static void fail(model_state *state, const char *text) {
    if (state->text == NULL) state->text = text;
}

static bool failed(const model_state *state) {
    return state->text != NULL;
}

static uint64_t read_product(model_state *state, bool required) {
    const model_pick *pick = state->call->product;
    if (pick->shape == MODEL_ABSENT && required) fail(state, "product_id is required");
    if (pick->shape == MODEL_WRONG) fail(state, "product_id must be an id from list_products, for example 17 or new-231");
    return pick->shape == MODEL_GOOD ? pick->number : 0u;
}

static void read_name(model_state *state, bool required, model_values *values) {
    const model_pick *pick = state->call->name;
    if (pick->shape == MODEL_ABSENT && required) fail(state, "name is required");
    if (pick->shape == MODEL_ABSENT) return;
    values->named = pos_ask_model_name_of(pick, &values->name, &values->name_bytes);
    if (!values->named) fail(state, name_rule);
}

static void read_category(model_state *state, bool required, model_values *values) {
    const model_pick *pick = state->call->category;
    if (pick->shape == MODEL_ABSENT && required) fail(state, "category is required");
    if (pick->shape == MODEL_WRONG) fail(state, "category must be a string");
    if (pick->shape == MODEL_TEXT) values->category = pick->text;
}

static void read_prices(model_state *state, model_values *values) {
    const model_pick *euro = state->call->price_eur;
    const model_pick *cent = state->call->price_cents;
    if (euro->shape == MODEL_WRONG) fail(state, "price_eur must be euro with at most two decimals, from 0 to 1000, "
                                                "for example 6.50");
    if (cent->shape == MODEL_WRONG) fail(state, "price_cents must be whole cents from 0 to 100000, for example 650 "
                                                "for 6.50 EUR");
    values->priced = euro->shape == MODEL_GOOD || cent->shape == MODEL_GOOD;
    values->price = (int32_t)(euro->shape == MODEL_GOOD ? euro->number : cent->number);
}

static void both_prices(model_state *state) {
    if (failed(state) || state->call->price_eur->shape != MODEL_GOOD) return;
    if (state->call->price_cents->shape == MODEL_GOOD) fail(state, "give the price as price_eur or as price_cents, not both");
}

static uint32_t read_positive(model_state *state, const model_pick *pick, const char *rule) {
    if (pick->shape == MODEL_WRONG) fail(state, rule);
    return pick->shape == MODEL_GOOD ? (uint32_t)pick->number : 0u;
}

static uint64_t read_offset(model_state *state, uint64_t most, const char *rule) {
    const model_pick *pick = state->call->offset;
    if (pick->shape == MODEL_WRONG || (pick->shape == MODEL_GOOD && pick->number > most)) fail(state, rule);
    return pick->shape == MODEL_GOOD ? pick->number : 0u;
}

static uint32_t find_category(model_state *state, const char *text) {
    uint32_t group = 0;
    if (failed(state) || text == NULL) return 0;
    group = model_category(state->menu, text);
    if (group == 0u) fail(state, unknown_category);
    return group;
}

static uint32_t find_product(model_state *state, uint64_t number) {
    uint32_t key = 0;
    if (failed(state)) return 0;
    key = model_product(state->menu, number);
    if (key == 0u) fail(state, "unknown product_id; list_products shows the ids");
    return key;
}

static void put_record(model_expect *want, uint16_t kind, const void *fixed, size_t bytes) {
    want->kind = kind;
    want->bytes = (uint32_t)bytes;
    memcpy(want->payload, fixed, bytes);
}

static void put_products(model_expect *want, pos_answered_products *answered, const char *text, size_t bytes) {
    answered->text_bytes = (uint16_t)bytes;
    put_record(want, POS_ANSWERED_PRODUCTS, answered, sizeof *answered);
    if (bytes > 0u) memcpy(want->payload + sizeof *answered, text, bytes);
    want->bytes += (uint32_t)bytes;
}

static void put_categories(model_expect *want, pos_answered_categories *answered, const char *text) {
    size_t bytes = text == NULL ? 0u : strlen(text);
    answered->text_bytes = (uint16_t)bytes;
    put_record(want, POS_ANSWERED_CATEGORIES, answered, sizeof *answered);
    if (bytes > 0u) memcpy(want->payload + sizeof *answered, text, bytes);
    want->bytes += (uint32_t)bytes;
}

static void copy_name(char name[POS_NAME_BYTES], const model_values *values) {
    memset(name, 0, POS_NAME_BYTES);
    if (values->named) memcpy(name, values->name, values->name_bytes);
}

static bool refused(const model_state *state, const call_request *prefix, model_expect *want) {
    pos_answered_products products = {.call = *prefix, .outcome = POS_OUTCOME_BAD_ARGUMENTS};
    pos_answered_categories categories = {.call = *prefix, .outcome = POS_OUTCOME_BAD_ARGUMENTS};
    uint16_t tool = state->call->tool;
    if (!failed(state)) return false;
    if (tool == POS_TOOL_LIST_CATEGORIES || tool >= POS_TOOL_ADD_CATEGORY) {
        put_categories(want, &categories, state->text);
    } else {
        put_products(want, &products, state->text, strlen(state->text));
    }
    return true;
}

static void list_products(model_state *state, const call_request *prefix, model_expect *want) {
    pos_answered_products answered = {.call = *prefix, .outcome = POS_OUTCOME_READ};
    model_values values = {.name = NULL};
    const char *search = NULL;
    size_t bytes = 0;
    read_category(state, false, &values);
    if (state->call->search->shape == MODEL_WRONG) fail(state, "search must be 1 to 56 bytes of text");
    bool searched = model_search_of(state->call->search, &search, &bytes);
    if (state->call->search->shape == MODEL_TEXT && !searched) fail(state, "search must be 1 to 56 bytes of text");
    if (state->call->retired->shape == MODEL_WRONG) fail(state, "include_retired must be true or false");
    answered.include_retired = (uint8_t)state->call->retired->number;
    answered.offset = (uint32_t)read_offset(state, POS_ITEMS_CAP, "offset must be a whole number from 0 to 512");
    answered.group = find_category(state, values.category);
    if (refused(state, prefix, want)) return;
    put_products(want, &answered, search, searched ? bytes : 0u);
}

static void get_change(model_state *state, const call_request *prefix, model_expect *want) {
    pos_answered_products answered = {.call = *prefix, .outcome = POS_OUTCOME_READ};
    uint64_t product = read_product(state, false);
    answered.offset = (uint32_t)read_offset(state, POS_CHANGES_CAP, "offset must be a whole number from 0 to 256");
    if (state->call->product->shape == MODEL_GOOD) answered.key = find_product(state, product);
    if (refused(state, prefix, want)) return;
    put_products(want, &answered, NULL, 0);
}

static void add_product(model_state *state, const call_request *prefix, model_expect *want) {
    pos_request_add request = {.call = *prefix};
    model_values values = {.name = NULL};
    read_name(state, true, &values);
    read_category(state, true, &values);
    read_prices(state, &values);
    request.tax_group = read_positive(state, state->call->tax_group, "tax_group must be a positive integer");
    request.unit = read_positive(state, state->call->unit, "unit must be a positive integer");
    both_prices(state);
    if (!failed(state) && !values.priced) fail(state, "give the price as price_eur or as price_cents");
    request.group = find_category(state, values.category);
    if (refused(state, prefix, want)) return;
    request.price_cents = values.price;
    copy_name(request.name, &values);
    put_record(want, POS_REQUEST_ADD, &request, sizeof request);
}

static void update_mask(pos_request_change *request, const model_values *values, bool grouped) {
    request->mask = (uint8_t)((values->named ? POS_FIELD_NAME : 0) | (grouped ? POS_FIELD_GROUP : 0));
    if (values->priced) request->mask |= POS_FIELD_PRICE;
    request->price_cents = values->priced ? values->price : 0;
}

static void update_product(model_state *state, const call_request *prefix, model_expect *want) {
    pos_request_change request = {.call = *prefix};
    model_values values = {.name = NULL};
    uint64_t product = read_product(state, true);
    read_name(state, false, &values);
    read_category(state, false, &values);
    read_prices(state, &values);
    both_prices(state);
    bool something = values.named || values.category != NULL || values.priced;
    if (!failed(state) && !something) fail(state, "give at least one of name, category, price_eur and price_cents");
    request.key = find_product(state, product);
    request.group = find_category(state, values.category);
    if (refused(state, prefix, want)) return;
    update_mask(&request, &values, values.category != NULL);
    copy_name(request.name, &values);
    put_record(want, POS_REQUEST_CHANGE, &request, sizeof request);
}

static void sales(model_state *state, const call_request *prefix, model_expect *want) {
    pos_request_change request = {.call = *prefix, .mask = POS_FIELD_SALES};
    request.forbid = state->call->tool == POS_TOOL_REMOVE_PRODUCT ? 1u : 0u;
    request.key = find_product(state, read_product(state, true));
    if (refused(state, prefix, want)) return;
    put_record(want, POS_REQUEST_CHANGE, &request, sizeof request);
}

static void list_categories(model_state *state, const call_request *prefix, model_expect *want) {
    pos_answered_categories answered = {.call = *prefix, .outcome = POS_OUTCOME_READ};
    if (refused(state, prefix, want)) return;
    put_categories(want, &answered, NULL);
}

static uint64_t read_order(model_state *state) {
    const model_pick *pick = state->call->order;
    if (pick->shape == MODEL_WRONG || (pick->shape == MODEL_GOOD && pick->number > 9999u)) {
        fail(state, "order must be a whole number from 0 to 9999");
    }
    return pick->shape == MODEL_GOOD ? pick->number : 0u;
}

static void add_category(model_state *state, const call_request *prefix, model_expect *want) {
    pos_request_category_add request = {.call = *prefix, .mask = POS_CATEGORY_FIELD_NAME};
    model_values values = {.name = NULL};
    read_name(state, true, &values);
    request.order = (uint32_t)read_order(state);
    if (refused(state, prefix, want)) return;
    if (state->call->order->shape == MODEL_GOOD) request.mask |= POS_CATEGORY_FIELD_ORDER;
    copy_name(request.name, &values);
    put_record(want, POS_REQUEST_CATEGORY_ADD, &request, sizeof request);
}

static void update_category(model_state *state, const call_request *prefix, model_expect *want) {
    pos_request_category_change request = {.call = *prefix};
    model_values values = {.name = NULL};
    read_category(state, true, &values);
    read_name(state, false, &values);
    uint64_t order = read_order(state);
    bool ordered = state->call->order->shape == MODEL_GOOD;
    if (!failed(state) && !values.named && !ordered) fail(state, "give at least one of name and order");
    request.group = find_category(state, values.category);
    if (refused(state, prefix, want)) return;
    request.mask = (uint8_t)((values.named ? POS_CATEGORY_FIELD_NAME : 0) | (ordered ? POS_CATEGORY_FIELD_ORDER : 0));
    request.order = (uint16_t)order;
    copy_name(request.name, &values);
    put_record(want, POS_REQUEST_CATEGORY_CHANGE, &request, sizeof request);
}

static void remove_category(model_state *state, const call_request *prefix, model_expect *want) {
    pos_answered_categories answered = {.call = *prefix, .outcome = POS_OUTCOME_NOT_REMOVABLE};
    pos_request_category_discard discard = {.call = *prefix};
    model_values values = {.name = NULL};
    read_category(state, true, &values);
    uint32_t group = find_category(state, values.category);
    if (refused(state, prefix, want)) return;
    model_removal removal = pos_ask_model_remove(state->menu, group);
    answered.group = group;
    answered.reason = removal.reason;
    discard.group = group;
    if (removal.reason != 0u) put_categories(want, &answered, NULL);
    if (removal.reason == 0u) put_record(want, POS_REQUEST_CATEGORY_DISCARD, &discard, sizeof discard);
}

typedef void (*model_tool)(model_state *state, const call_request *prefix, model_expect *want);

static const model_tool model_tools[POS_TOOLS] = {list_products, list_categories, add_product, update_product, sales,
                                                  sales,         get_change,      add_category, update_category,
                                                  remove_category};

void pos_ask_model_expect_of(const model_call *call, const call_request *prefix, const items_menu *menu, model_expect *want) {
    model_state state = {.call = call, .menu = menu, .text = NULL};
    memset(want, 0, sizeof *want);
    if (call->unknown) fail(&state, model_unknown_text(call->tool));
    model_tools[call->tool % POS_TOOLS](&state, prefix, want);
}

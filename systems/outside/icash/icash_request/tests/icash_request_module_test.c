#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_request/tests/icash_request_bench.h"

static const uint16_t every_operation[] = {ICASH_OP_LOGIN,  ICASH_OP_ITEMS,  ICASH_OP_COMPLETED, ICASH_OP_DELETED,
                                           ICASH_OP_OPEN,   ICASH_OP_RECEIPT, ICASH_OP_ADD,      ICASH_OP_UPDATE,
                                           ICASH_OP_GROUPS, ICASH_OP_GROUP_ADD, ICASH_OP_GROUP_UPDATE};

static void t_the_module_handles_go_and_folds_its_session(ctest_t *test) {
    const ev_handler *handler = &icash_request_module.handlers[0];
    const ev_selector *selector = &icash_request_module.selectors[0];
    CHECK(test, strcmp(icash_request_module.name, "icash.request") == 0);
    CHECK_EQ_U64(test, icash_request_module.handler_count, 1);
    CHECK_EQ_U64(test, handler->kind, ICASH_OUTCALL_GO);
    CHECK_EQ_U64(test, handler->emit_count, 3);
    CHECK_EQ_U64(test, handler->emits[0].kind, ICASH_OUTCALL_REQUEST);
    CHECK_EQ_U64(test, handler->emits[1].kind, ICASH_OUTCALL_WANT);
    CHECK_EQ_U64(test, handler->emits[2].kind, ICASH_OUTCALL_RESULT);
    CHECK_EQ_U64(test, icash_request_module.selector_count, 1);
    CHECK(test, strcmp(selector->name, "icash.session") == 0);
    CHECK_EQ_U64(test, selector->fold_count, 4);
    CHECK_EQ_U64(test, icash_request_module.read_count, 2);
    CHECK(test, strcmp(icash_request_module.reads[1].selector, "outside.money") == 0);
    CHECK_EQ_U64(test, icash_request_module.state_bytes, sizeof(icash_request_session));
    CHECK(test, icash_request_module.scratch_bytes <= sizeof(icash_request_scratch));
}

static void t_args_are_56_bytes(ctest_t *test) {
    icash_arg arg = icash_request_bench_arg();
    outcall_want want;
    CHECK_EQ_U64(test, sizeof(icash_arg), 56);
    CHECK_EQ_U64(test, sizeof(icash_arg), OUTCALL_ARG_BYTES);
    CHECK_EQ_U64(test, sizeof(icash_done), OUTCALL_DONE_ARG_BYTES);
    CHECK_EQ_U64(test, sizeof(((outcall_go *)0)->arg), 56);
    CHECK(test, icash_request_bench_open() && icash_request_bench_go(ICASH_OP_ITEMS, &arg) == EVTEST_OK);
    CHECK(test, bench_output_of(ICASH_OUTCALL_WANT, &want, sizeof want));
    CHECK_EQ_U64(test, sizeof want.arg, 56);
    memcpy(&arg, want.arg, sizeof arg);
    CHECK_EQ_I64(test, arg.now_utc, BENCH_NOW);
}

static bool prepared(void) {
    return icash_request_bench_open() && fx_add(1, 3, "Мохито", 650) == 1 && fx_item(7, 41) && fx_group(FX_DRINKS, "Напитки", 1, 0) &&
           fx_group(FX_COFFEE, "Кафе", 2, 0);
}

static icash_arg arg_for(uint16_t operation) {
    icash_arg arg = fx_push_arg(1, 1, 0);
    if (operation == ICASH_OP_UPDATE) arg.item_id = 2;
    if (operation == ICASH_OP_GROUP_ADD) arg.item_id = 3;
    if (operation == ICASH_OP_GROUP_UPDATE) arg = fx_push_arg(4, 1, FX_COFFEE);
    return arg;
}

static bool categories(void) {
    pos_category_change_set add = fx_category_of(3, POS_GROUP_LOCAL + 1u, 0, POS_CATEGORY_FIELD_NAME);
    pos_category_change_set rename = fx_category_of(4, FX_COFFEE, 0, POS_CATEGORY_FIELD_NAME);
    pos_change_set price = {.mask = POS_FIELD_PRICE, .price_cents = 120};
    return fx_update(2, 7, &price, NULL) == 2 && fx_category(&add, POS_CHANGE_ADD, "Нова") &&
           fx_category(&rename, POS_CHANGE_UPDATE, "Чай");
}

static const uint8_t listing_of[] = {0, 1, 1, 1, 1, 0, 0, 0, 1, 0, 0};

_Static_assert(sizeof listing_of == sizeof every_operation / sizeof every_operation[0], "one mark per operation");

static bool built_open(uint16_t operation, bench_sent *sent) {
    icash_arg arg = arg_for(operation);
    return bench_session_open() && bench_built(operation, &arg, sent);
}

static void t_listings_set_to_blob(ctest_t *test) {
    bench_sent sent;
    CHECK(test, prepared() && categories());
    for (size_t index = 0; index < sizeof every_operation / sizeof every_operation[0]; index++) {
        CHECK(test, built_open(every_operation[index], &sent));
        CHECK_EQ_U64(test, sent.fixed.to_blob, listing_of[index]);
        CHECK_EQ_U64(test, sent.fixed.capture_bytes > 0, every_operation[index] == ICASH_OP_LOGIN);
    }
}

static bool holds(const void *bytes, size_t count, const char *needle) {
    size_t len = strlen(needle);
    for (size_t place = 0; place + len <= count; place++) {
        if (memcmp((const char *)bytes + place, needle, len) == 0) return true;
    }
    return false;
}

static bool no_secret_in(const void *bytes, size_t count) {
    const bench_secrets *secrets = icash_request_bench_default_secrets();
    for (size_t index = 0; index < BENCH_SECRETS; index++) {
        if (holds(bytes, count, secrets->value[index])) return false;
    }
    return true;
}

static bool outputs_clean(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < icash_request_bench_outputs(); index++) {
        if (!icash_request_bench_output(index, &head, &payload) || !no_secret_in(payload, head.len)) return false;
    }
    return no_secret_in(bench_session(), sizeof(icash_request_session));
}

static void t_no_secret_in_any_event(ctest_t *test) {
    bench_sent sent;
    icash_arg arg = icash_request_bench_arg();
    CHECK(test, prepared() && categories());
    CHECK(test, icash_request_bench_go(ICASH_OP_ITEMS, &arg) == EVTEST_OK);
    CHECK(test, outputs_clean());
    for (size_t index = 0; index < sizeof every_operation / sizeof every_operation[0]; index++) {
        CHECK(test, built_open(every_operation[index], &sent));
        CHECK(test, outputs_clean());
        CHECK(test, holds(sent.body.ptr, sent.body.len, "k3y"));
        CHECK(test, holds(sent.parts.body.ptr, sent.parts.body.len, "ICASH_SECRET"));
    }
}

static void t_the_request_has_the_old_host_type_and_no_authorization(ctest_t *test) {
    bench_sent sent;
    icash_arg arg = icash_request_bench_arg();
    outcall_go outgoing = bench_go_of(ICASH_OP_ITEMS, &arg);
    outgoing.budget_ms = 12345;
    CHECK(test, icash_request_bench_open() && bench_session_open());
    CHECK(test, icash_request_bench_step_go(&outgoing) == EVTEST_OK && icash_request_bench_sent_of(&sent));
    CHECK(test, icash_request_bench_is(sent.parts.method, "POST"));
    CHECK(test, icash_request_bench_is(sent.parts.host, "v5.icash.bg"));
    CHECK(test, icash_request_bench_is(sent.parts.type, "application/x-www-form-urlencoded"));
    CHECK_EQ_U64(test, sent.fixed.auth_bytes, 0);
    CHECK_EQ_U64(test, sent.fixed.budget_ms, 12345);
    CHECK_EQ_U64(test, sent.fixed.answer_max, OUTCALL_ANSWER_MAX);
    CHECK_EQ_U64(test, sent.fixed.starts, outgoing.starts);
    CHECK_EQ_I64(test, sent.fixed.start_by_us, outgoing.start_by_us);
    CHECK_EQ_I64(test, sent.fixed.deadline_us, outgoing.deadline_us);
}

static void t_constants_are_the_contract_values(ctest_t *test) {
    CHECK_EQ_U64(test, ICASH_REQUEST_SERVICE, 1);
    CHECK_EQ_U64(test, ICASH_REQUEST_PAGE_ROWS, 100);
    CHECK_EQ_U64(test, ICASH_REQUEST_NONCE_BUMP_S, 3600);
    CHECK_EQ_U64(test, ICASH_REQUEST_DELETED_WINDOW_S, 86400);
    CHECK_EQ_U64(test, ICASH_REQUEST_DEFAULT_HISTORY_S, 604800);
    CHECK_EQ_U64(test, ICASH_REQUEST_LOGIN_BUDGET_MS, 10000);
    CHECK_EQ_U64(test, ICASH_OP_LOGIN, 0);
}

CTEST_SUITE("icash_request_module",
            {"the_module_handles_go_and_folds_its_session", t_the_module_handles_go_and_folds_its_session},
            {"args_are_56_bytes", t_args_are_56_bytes},
            {"listings_set_to_blob", t_listings_set_to_blob},
            {"no_secret_in_any_event", t_no_secret_in_any_event},
            {"the_request_has_the_old_host_type_and_no_authorization",
             t_the_request_has_the_old_host_type_and_no_authorization},
            {"constants_are_the_contract_values", t_constants_are_the_contract_values})

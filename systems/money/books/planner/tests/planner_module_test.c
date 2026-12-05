#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/money/books/planner/src/planner_part.h"
#include "systems/money/books/planner/tests/planner_world.h"

enum { KIT_SCRATCH_BYTES = 131072, KIT_AREA_BYTES = 262144, KIT_STEP_BYTES = 262144, KIT_JOURNAL_BYTES = 16777216, KIT_VOID_ROW = 3 };

static _Alignas(8) unsigned char area[KIT_AREA_BYTES];
static _Alignas(8) unsigned char journal[KIT_JOURNAL_BYTES];
static _Alignas(8) unsigned char kit_scratch[KIT_SCRATCH_BYTES];
static bankbook_state book_state;
static recon_state matches_state;
static monthend_state months_state;
static money_ledger_shared_state ledger_state;
static money_invoices_state invoices_state;
static money_bank_state bank_state;
static evtest_kit kit;

static const ev_selector book_selectors[] = {{.name = "books.book", .bytes = sizeof(bankbook_book)}};
static const ev_selector matches_selectors[] = {{.name = "books.matches", .bytes = sizeof(recon_matches)}};
static const ev_selector months_selectors[] = {{.name = "books.months", .bytes = sizeof(monthend_months)}};
static const ev_selector ledger_selectors[] = {
    {.name = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)}};
static const ev_selector invoices_selectors[] = {{.name = "money.invoices", .bytes = sizeof(money_invoices_slice)}};
static const ev_selector bank_selectors[] = {{.name = "money.bank", .bytes = sizeof(money_bank_bank)}};

static ev_module voiding_module;

static const ev_module standins[] = {
    {.name = "books.bankbook", .selectors = book_selectors, .selector_count = 1, .state_bytes = sizeof(bankbook_state)},
    {.name = "books.recon", .selectors = matches_selectors, .selector_count = 1, .state_bytes = sizeof(recon_state)},
    {.name = "books.monthend", .selectors = months_selectors, .selector_count = 1,
     .state_bytes = sizeof(monthend_state)},
    {.name = "money.ledger_shared", .selectors = ledger_selectors, .selector_count = 1,
     .state_bytes = sizeof(money_ledger_shared_state)},
    {.name = "money.invoices", .selectors = invoices_selectors, .selector_count = 1,
     .state_bytes = sizeof(money_invoices_state)},
    {.name = "money.bank", .selectors = bank_selectors, .selector_count = 1, .state_bytes = sizeof(money_bank_state)},
};

static const ev_instance instances[] = {
    {.module = &voiding_module},
    {.module = &standins[0], .state = &book_state, .state_bytes = sizeof book_state},
    {.module = &standins[1], .state = &matches_state, .state_bytes = sizeof matches_state},
    {.module = &standins[2], .state = &months_state, .state_bytes = sizeof months_state},
};

static const ev_instance shared[] = {
    {.module = &standins[3], .state = &ledger_state, .state_bytes = sizeof ledger_state},
    {.module = &standins[4], .state = &invoices_state, .state_bytes = sizeof invoices_state},
    {.module = &standins[5], .state = &bank_state, .state_bytes = sizeof bank_state},
};

static const ev_subsystem subsystem = {.name = "books", .catalog = &books_catalog, .instances = instances,
                                       .instance_count = 4};

static const ev_kind_ref inputs[] = {{BOOKS_VOID, &books_void_entry}};

static bool kit_preset(void) {
    if (evtest_kit_preset(&kit, "books.book", scene_book(), sizeof(bankbook_book)) != EVTEST_OK) return false;
    if (evtest_kit_preset(&kit, "books.matches", scene_matches(), sizeof(recon_matches)) != EVTEST_OK) return false;
    return evtest_kit_preset(&kit, "books.months", scene_months(), sizeof(monthend_months)) == EVTEST_OK;
}

static evtest_rc kit_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .shared = shared, .shared_count = 3,
                            .module = "books.planner", .area = area, .area_bytes = sizeof area,
                            .scratch = kit_scratch, .scratch_bytes = sizeof kit_scratch, .system_number = SCENE_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = KIT_STEP_BYTES,
                               .inputs = inputs, .input_count = 1};
    memset(&voiding_module, 0, sizeof voiding_module);
    voiding_module.name = planner_module.name;
    voiding_module.handlers = &planner_module.handlers[KIT_VOID_ROW];
    voiding_module.handler_count = 1;
    voiding_module.reads = planner_module.reads;
    voiding_module.read_count = planner_module.read_count;
    voiding_module.scratch_bytes = planner_module.scratch_bytes;
    return evtest_kit_open(&kit, &config, &extra, NULL);
}

static void t_the_money_system_with_the_planner_is_wired(ctest_t *test) {
    evwire_report report;
    evplan_rc built;
    (void)scene_open();
    built = scene_built(&report);
    CHECK_EQ_STR(test, evwire_finding_name(report.finding), evwire_finding_name(EVWIRE_OK));
    CHECK_EQ_STR(test, evplan_result_name(built), "ok");
}

static bool emits_within_the_cap(const ev_handler *row) {
    for (uint16_t emit = 0; emit < row->emit_count; emit++) {
        if (row->emits[emit].most < 1 || row->emits[emit].most > EV_MAX_MOST) return false;
    }
    return row->emits[row->emit_count - 1u].kind == BOOKS_ANSWERED_MATCH;
}

static void t_the_descriptor_names_four_requests_and_six_reads(ctest_t *test) {
    static const uint16_t kinds[] = {BOOKS_APPLY_SUGGESTIONS, BOOKS_MATCH, BOOKS_UNMATCH, BOOKS_VOID};
    static const char *const reads[] = {"books.book", "books.matches", "books.months", "money.ledger_shared",
                                        "money.invoices", "money.bank"};
    CHECK_EQ_STR(test, planner_module.name, "books.planner");
    CHECK(test, planner_module.handler_count == 4 && planner_module.read_count == 6);
    CHECK(test, planner_module.state_bytes == 0 && planner_module.selector_count == 0);
    CHECK(test, planner_module.scratch_bytes == sizeof(planner_scratch));
    CHECK(test, planner_module.scratch_bytes <= EV_MAX_SCRATCH_BYTES);
    for (uint32_t row = 0; row < 4; row++) {
        CHECK_EQ_U64(test, planner_module.handlers[row].kind, kinds[row]);
        CHECK(test, emits_within_the_cap(&planner_module.handlers[row]));
    }
    for (uint32_t read = 0; read < 6; read++) CHECK_EQ_STR(test, planner_module.reads[read].selector, reads[read]);
}

static void t_a_void_runs_through_the_kit(ctest_t *test) {
    books_void event;
    evtest_event input = {.kind = BOOKS_VOID, .len = sizeof event, .payload = &event, .time_us = SCENE_TIME_US,
                          .stored = true};
    ev_head head;
    const unsigned char *payload = NULL;
    books_answered answered;
    CHECK_EQ_U64(test, scene_open(), true);
    CHECK_EQ_U64(test, scene_match_world(), true);
    CHECK_EQ_U64(test, scene_line(1, "2026-11-04", 3000, SCENE_KIND_TRANSFER_IN), 1);
    CHECK_EQ_U64(test, kit_open(), EVTEST_OK);
    CHECK(test, kit_preset());
    memset(&event, 0, sizeof event);
    event.call = direct_call();
    event.what = BOOKS_VOID_LINE;
    event.target = 1;
    event.reason = BOOKS_VOID_OTHER;
    CHECK_EQ_U64(test, evtest_kit_step(&kit, &input), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_kit_refusal(&kit).reason, EV_REFUSED_NONE);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 2);
    CHECK_EQ_U64(test, evtest_output(&kit.bench, 0, &head, &payload), true);
    CHECK_EQ_I64(test, head.kind, BOOKS_BANKBOOK_VOIDED);
    CHECK_EQ_U64(test, evtest_output(&kit.bench, 1, &head, &payload), true);
    CHECK_EQ_I64(test, head.kind, BOOKS_ANSWERED_MATCH);
    memset(&answered, 0, sizeof answered);
    if (payload != NULL) memcpy(&answered, payload, sizeof answered);
    CHECK_EQ_I64(test, answered.outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_I64(test, answered.subject, 1);
    CHECK_EQ_I64(test, memcmp(&answered.call, &event.call, sizeof event.call), 0);
}

static bool dropped(uint16_t kind, const void *payload, uint32_t bytes) {
    return direct_handle(kind, payload, bytes) && direct_total() == 0;
}

static void t_a_request_with_a_bad_call_is_dropped(ctest_t *test) {
    books_void event;
    CHECK(test, scene_open() && scene_match_world());
    memset(&event, 0, sizeof event);
    event.call = direct_call();
    event.call.ticket.caller = 0;
    CHECK(test, dropped(BOOKS_VOID, &event, sizeof event));
    event.call = direct_call();
    event.call.ticket.reserved = 1;
    CHECK(test, dropped(BOOKS_VOID, &event, sizeof event));
    event.call = direct_call();
    event.call.address.slot = 0;
    CHECK(test, dropped(BOOKS_VOID, &event, sizeof event));
    event.call = direct_call();
    event.reserved = 1;
    CHECK(test, dropped(BOOKS_VOID, &event, sizeof event));
    event.reserved = 0;
    CHECK(test, !dropped(BOOKS_VOID, &event, sizeof event));
}

static void t_a_malformed_match_or_unmatch_is_dropped(ctest_t *test) {
    books_match match;
    books_unmatch unmatch;
    books_apply_suggestions apply;
    CHECK(test, scene_open() && scene_match_world());
    memset(&match, 0, sizeof match);
    match.call = direct_call();
    CHECK(test, dropped(BOOKS_MATCH, &match, sizeof match));
    match.member_count = 1;
    CHECK(test, dropped(BOOKS_MATCH, &match, sizeof match));
    match.member_count = 32;
    match.reason = BOOKS_REASON_FEE;
    CHECK(test, dropped(BOOKS_MATCH, &match, sizeof match));
    memset(&unmatch, 0, sizeof unmatch);
    unmatch.call = direct_call();
    unmatch.match = 1;
    unmatch.why_len = 4;
    CHECK(test, dropped(BOOKS_UNMATCH, &unmatch, sizeof unmatch));
    memset(&apply, 0, sizeof apply);
    apply.call = direct_call();
    apply.month_day = scene_day("2026-11-01");
    apply.reserved[1] = 1;
    CHECK(test, dropped(BOOKS_APPLY_SUGGESTIONS, &apply, sizeof apply));
}

CTEST_SUITE("planner_module", {"the_money_system_with_the_planner_is_wired", t_the_money_system_with_the_planner_is_wired},
            {"the_descriptor_names_four_requests_and_six_reads", t_the_descriptor_names_four_requests_and_six_reads},
            {"a_void_runs_through_the_kit", t_a_void_runs_through_the_kit},
            {"a_request_with_a_bad_call_is_dropped", t_a_request_with_a_bad_call_is_dropped},
            {"a_malformed_match_or_unmatch_is_dropped", t_a_malformed_match_or_unmatch_is_dropped})

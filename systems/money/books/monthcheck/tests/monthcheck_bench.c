#include <stddef.h>
#include <string.h>

#include "systems/money/books/monthcheck/tests/monthcheck_bench.h"
#include "systems/money/books/monthcheck/tests/monthcheck_foreign.h"

enum {
    AREA_BYTES = 65536,
    SCRATCH_BYTES = 65536,
    STEP_BYTES = 32768,
    JOURNAL_BYTES = 33554432,
    MICROS = 1000000,
    CROSS_COUNT = 7,
    INPUT_EVENT_REMOVED = 3,
    INPUT_TAKEN_UP_TO = 4
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[SCRATCH_BYTES];
static monthcheck_state mine_state;
static recon_state recon_kept;
static fiscal_state fiscal_kept;
static money_ledger_shared_state ledger_kept;
static money_invoices_state invoices_kept;
static money_sales_shared_state sales_kept;
static money_venue_state venue_kept;
static bankbook_state bankbook_kept;
static monthend_state monthend_kept;
static evtest_kit kit;
static bool refusing;
static monthcheck_foreign bench_foreign;
static int64_t step_time_us;
static uint16_t cross_kinds[CROSS_COUNT];
static const uint16_t cross_binds[CROSS_COUNT] = {
    MONTHCHECK_BIND_LEDGER_ADDED, MONTHCHECK_BIND_LEDGER_VOIDED,         MONTHCHECK_BIND_LEDGER_COUNTED,
    MONTHCHECK_BIND_RECEIPT_SET,  MONTHCHECK_BIND_NIGHT_TOTALS_SET,      MONTHCHECK_BIND_NIGHT_TOTALS_DROPPED,
    MONTHCHECK_BIND_TAKEN_UP_TO};

static const void *state_of(const char *selector) {
    return evtest_state(&kit.bench, selector, NULL);
}

monthcheck_world monthcheck_bench_world(void) {
    monthcheck_world world = {
        .raises = state_of("books.monthcheck_raises"),
        .inputs = {.bank = state_of("books.book"), .months = state_of("books.months"),
                   .recon = state_of("books.matches"), .fiscal = state_of("books.fiscal"),
                   .ledger = state_of("money.ledger_shared"), .invoices = state_of("money.invoices"),
                   .sales = state_of("money.sales_shared"), .venue = state_of("money.venue")}};
    return world;
}

clockwake_need monthcheck_bench_need(int64_t time_us) {
    monthcheck_world world = monthcheck_bench_world();
    return monthcheck_need(&world, time_us);
}

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const int64_t *step_time = context;
    clockwake_need need = monthcheck_bench_need(time_known ? *step_time : INT64_MIN);
    evtest_need judged = {.seconds = need.seconds, .data_time = need.data_time};
    (void)bench;
    return judged;
}

static const evtest_need_config need_config = {
    .need = bench_need, .context = &step_time_us, .wake_selector = "books.monthcheck_raises",
    .wake_offset = offsetof(monthcheck_raises, wake_s), .tick_kind = BOOKS_CLOCK_TICK, .wake_kind = BOOKS_CLOCK_WAKE,
    .cross_kinds = cross_kinds, .cross_count = CROSS_COUNT};

static void refuser_on_raise(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, BOOKS_MONTHEND_CLOSED, 8);
}

static const ev_entry *const refuser_slots[] = {&notify_raise_entry};

static const ev_handler refuser_handlers[] = {
    {.kind = EV_SCOPE_SLOT * EV_SCOPE_KINDS, .least = sizeof(notify_raise), .entry = &notify_raise_entry,
     .handle = refuser_on_raise},
};

static const ev_module refuser_module = {.name = "books.refuser", .handlers = refuser_handlers, .handler_count = 1,
                                         .slots = refuser_slots, .slot_count = 1};

static const ev_selector ledger_selectors[] = {
    {.name = "money.ledger_shared", .bytes = sizeof(money_ledger_shared_ledger)}};
static const ev_selector invoices_selectors[] = {{.name = "money.invoices", .bytes = sizeof(money_invoices_slice)}};
static const ev_selector sales_selectors[] = {{.name = "money.sales_shared", .bytes = sizeof(money_sales_shared_sales)}};
static const ev_selector venue_selectors[] = {{.name = "money.venue", .bytes = sizeof(money_venue_venue)}};

static const ev_module ledger_standin = {.name = "money.ledger_shared", .selectors = ledger_selectors,
                                         .selector_count = 1, .state_bytes = sizeof(money_ledger_shared_state)};
static const ev_module invoices_standin = {.name = "money.invoices", .selectors = invoices_selectors,
                                           .selector_count = 1, .state_bytes = sizeof(money_invoices_state)};
static const ev_module sales_standin = {.name = "money.sales_shared", .selectors = sales_selectors,
                                        .selector_count = 1, .state_bytes = sizeof(money_sales_shared_state)};
static const ev_module venue_standin = {.name = "money.venue", .selectors = venue_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(money_venue_state)};

static const ev_instance instances[] = {
    {.module = &monthcheck_module, .state = &mine_state, .state_bytes = sizeof mine_state},
    {.module = &recon_module, .state = &recon_kept, .state_bytes = sizeof recon_kept},
    {.module = &fiscal_module, .state = &fiscal_kept, .state_bytes = sizeof fiscal_kept},
    {.module = &bankbook_module, .state = &bankbook_kept, .state_bytes = sizeof bankbook_kept},
    {.module = &monthend_module, .state = &monthend_kept, .state_bytes = sizeof monthend_kept},
    {.module = &refuser_module},
};

static const ev_instance shared[] = {
    {.module = &ledger_standin, .state = &ledger_kept, .state_bytes = sizeof ledger_kept},
    {.module = &invoices_standin, .state = &invoices_kept, .state_bytes = sizeof invoices_kept},
    {.module = &sales_standin, .state = &sales_kept, .state_bytes = sizeof sales_kept},
    {.module = &venue_standin, .state = &venue_kept, .state_bytes = sizeof venue_kept},
};

static const ev_subsystem subsystem = {.name = "books", .catalog = &books_catalog, .instances = instances,
                                       .instance_count = 6};

static ev_kind_ref inputs[] = {
    {BOOKS_CLOCK_TICK, &clock_tick_entry},
    {MONEY_FOREIGN_NOTIFY_OPENED, &notify_opened_entry},
    {MONEY_FOREIGN_NOTIFY_REJECTED, &notify_rejected_entry},
    {MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, &calendar_event_removed_entry},
    {0, &money_sales_taken_up_to_entry},
};

static bool foreign_open(void) {
    if (!monthcheck_foreign_open(&bench_foreign, &money_foreign)) return false;
    for (uint16_t index = 0; index < CROSS_COUNT; index++) {
        cross_kinds[index] = monthcheck_foreign_kind(&bench_foreign, cross_binds[index]);
    }
    inputs[INPUT_TAKEN_UP_TO].kind = monthcheck_foreign_kind(&bench_foreign, MONTHCHECK_BIND_TAKEN_UP_TO);
    return true;
}

uint16_t monthcheck_bench_bound_kind(uint16_t bind) {
    return monthcheck_foreign_kind(&bench_foreign, bind);
}

bool monthcheck_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .foreign = &bench_foreign.catalog,
                            .shared = shared, .shared_count = 4, .module = "books.monthcheck", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0], .need = &need_config};
    if (!foreign_open()) return false;
    refusing = false;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *monthcheck_bench_kit(void) {
    return &kit;
}

void monthcheck_bench_refusing(bool value) {
    refusing = value;
}

const bankbook_book *monthcheck_bench_bank(void) {
    return evtest_state(&kit.bench, "books.book", NULL);
}

const monthend_months *monthcheck_bench_months(void) {
    return evtest_state(&kit.bench, "books.months", NULL);
}

const monthcheck_raises *monthcheck_bench_raises(void) {
    return evtest_state(&kit.bench, "books.monthcheck_raises", NULL);
}

evtest_rc monthcheck_bench_preset(const char *selector, const void *bytes, uint32_t length) {
    return evtest_kit_preset(&kit, selector, bytes, length);
}

evtest_rc bench_preset_world(void) {
    const world_states *world = world_now();
    const char *names[] = {"books.monthcheck_raises", "books.book", "books.months",
                           "books.matches", "books.fiscal", "money.ledger_shared", "money.invoices",
                           "money.sales_shared", "money.venue"};
    const void *states[] = {&world->mine.raises, &world->bankbook.book, &world->monthend.months, &world->recon.matches,
                            &world->fiscal.book, &world->ledger.ledger, &world->invoices.invoices,
                            &world->sales.sales, &world->venue.venue};
    for (uint32_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        evtest_rc preset = monthcheck_bench_preset(names[index], states[index], monthcheck_module.reads[index].bytes);
        if (preset != EVTEST_OK) return preset;
    }
    return EVTEST_OK;
}

int64_t monthcheck_bench_at(const char *day) {
    return world_utc(day, WORLD_NOON);
}

evtest_rc monthcheck_bench_tick(int64_t now_s) {
    clock_tick tick = {.missed = 0, .reserved = 0};
    evtest_event event = {.kind = BOOKS_CLOCK_TICK, .len = sizeof tick, .payload = &tick, .time_us = now_s * MICROS,
                          .stored = false};
    step_time_us = event.time_us;
    return evtest_kit_step(&kit, &event);
}

evtest_rc monthcheck_bench_step(const evtest_event *event) {
    step_time_us = event->time_us;
    return evtest_kit_step(&kit, event);
}

evtest_rc monthcheck_bench_start(int64_t time_us) {
    step_time_us = time_us;
    return evtest_kit_start(&kit, 1, time_us);
}

evtest_rc monthcheck_bench_fold(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload,
                          .time_us = monthcheck_bench_at("2026-12-01") * MICROS, .stored = true};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc monthcheck_bench_refusal(uint64_t origin_seq, uint16_t origin_system) {
    ev_step_refused refusal = {.at_seq = 40, .origin_seq = origin_seq, .reason = EV_REFUSED_UNDECLARED_EMIT,
                               .kind = 9, .emit_kind = 9, .origin_system = origin_system};
    evtest_event event = {.kind = EV_KIND_STEP_REFUSED, .len = sizeof refusal, .payload = &refusal,
                          .time_us = monthcheck_bench_at("2026-12-20") * MICROS, .stored = true};
    evtest_rc delivered = evtest_kit_deliver(&kit, &event);
    if (delivered != EVTEST_OK) return delivered;
    return evtest_kit_fold_delivery(&kit, &event);
}

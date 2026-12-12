#include <stddef.h>
#include <string.h>

#include "systems/money/books/monthchange/tests/monthchange_bench.h"

enum {
    AREA_BYTES = 65536,
    SCRATCH_BYTES = 65536,
    STEP_BYTES = 32768,
    JOURNAL_BYTES = 33554432,
    MICROS = 1000000,
    BASE_CAP = 128,
    CROSS_COUNT = 19
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[SCRATCH_BYTES];
static monthchange_state mine_state;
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
static int64_t step_time_us;
static const ev_entry *foreign_entries[BASE_CAP + MONTHCHANGE_BIND_COUNT];
static ev_catalog foreign_catalog;
static uint16_t first_bound;
static uint16_t cross_kinds[CROSS_COUNT];
static const uint16_t foreign_cross[] = {
    MONEY_FOREIGN_CALENDAR_EVENT_SET,          MONEY_FOREIGN_CALENDAR_EVENT_REMOVED,
    MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET,   MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET,
    MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET,   MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET,
    MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED,    MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN};
static const ev_entry *const bound_entries[MONTHCHANGE_BIND_COUNT] = {
    &money_ledger_entry_added_entry,     &money_ledger_entry_voided_entry,        &invoices_file_added_entry,
    &invoices_reading_set_entry,         &invoices_corrected_entry,               &invoices_marked_entry,
    &invoices_payment_set_entry,         &money_sales_receipt_set_entry,          &money_sales_night_totals_set_entry,
    &money_sales_night_totals_dropped_entry, &money_sales_taken_up_to_entry};

static const void *state_of(const char *selector) {
    return evtest_state(&kit.bench, selector, NULL);
}

monthchange_world monthchange_bench_world(void) {
    monthchange_world world = {
        .raises = state_of("books.monthchange_raises"),
        .inputs = {.bank = state_of("books.book"), .months = state_of("books.months"),
                   .recon = state_of("books.matches"), .fiscal = state_of("books.fiscal"),
                   .ledger = state_of("money.ledger_shared"), .invoices = state_of("money.invoices"),
                   .sales = state_of("money.sales_shared"), .venue = state_of("money.venue")}};
    return world;
}

clockwake_need monthchange_bench_need(int64_t time_us) {
    monthchange_world world = monthchange_bench_world();
    return monthchange_need(&world, time_us);
}

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    const int64_t *step_time = context;
    clockwake_need need = monthchange_bench_need(time_known ? *step_time : INT64_MIN);
    evtest_need judged = {.seconds = need.seconds, .data_time = need.data_time};
    (void)bench;
    return judged;
}

static const evtest_need_config need_config = {
    .need = bench_need, .context = &step_time_us, .wake_selector = "books.monthchange_raises",
    .wake_offset = offsetof(monthchange_raises, wake_s), .tick_kind = BOOKS_CLOCK_TICK, .wake_kind = BOOKS_CLOCK_WAKE,
    .cross_kinds = cross_kinds, .cross_count = 0};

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
    {.module = &monthchange_module, .state = &mine_state, .state_bytes = sizeof mine_state},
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
    {BOOKS_ANSWERED_STATUS, &books_answered_status_entry},
    {0, &money_sales_taken_up_to_entry},
};

static bool foreign_open(void) {
    uint16_t count = money_foreign.entry_count;
    if (count > BASE_CAP) return false;
    memcpy(foreign_entries, money_foreign.entries, count * sizeof foreign_entries[0]);
    memcpy(foreign_entries + count, bound_entries, sizeof bound_entries);
    foreign_catalog = (ev_catalog){.name = money_foreign.name, .scope = EV_SCOPE_FOREIGN, .entries = foreign_entries,
                                   .entry_count = count, .libraries = money_foreign.libraries,
                                   .library_count = money_foreign.library_count};
    foreign_catalog.entry_count += MONTHCHANGE_BIND_COUNT;
    first_bound = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS;
    first_bound += count;
    for (uint16_t bind = 0; bind < MONTHCHANGE_BIND_COUNT; bind++) cross_kinds[bind] = first_bound + bind;
    memcpy(cross_kinds + MONTHCHANGE_BIND_COUNT, foreign_cross, sizeof foreign_cross);
    inputs[sizeof inputs / sizeof inputs[0] - 1].kind = monthchange_bench_bound_kind(MONTHCHANGE_BIND_TAKEN_UP_TO);
    return true;
}

_Static_assert(MONTHCHANGE_BIND_COUNT + sizeof foreign_cross / sizeof foreign_cross[0] == CROSS_COUNT, "the lifts");

uint16_t monthchange_bench_bound_kind(uint16_t bind) {
    uint16_t kind = first_bound;
    kind += bind;
    kind -= MONTHCHANGE_BIND_LEDGER_ADDED;
    return kind;
}

bool monthchange_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .foreign = &foreign_catalog,
                            .shared = shared, .shared_count = 4, .module = "books.monthchange", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0], .need = &need_config};
    if (!foreign_open()) return false;
    refusing = false;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *monthchange_bench_kit(void) {
    return &kit;
}

void monthchange_bench_refusing(bool value) {
    refusing = value;
}

void monthchange_bench_window(bool closed) {
    kit.bench.need.cross_count = closed ? CROSS_COUNT : 0;
}

const monthchange_raises *monthchange_bench_raises(void) {
    return state_of("books.monthchange_raises");
}

evtest_rc monthchange_bench_preset_world(void) {
    const world_states *world = world_now();
    const char *names[] = {"books.book", "books.months", "books.matches", "books.fiscal", "money.ledger_shared",
                           "money.invoices", "money.sales_shared", "money.venue"};
    const void *states[] = {&world->bankbook.book, &world->monthend.months, &world->recon.matches,
                            &world->fiscal.book, &world->ledger.ledger, &world->invoices.invoices,
                            &world->sales.sales, &world->venue.venue};
    for (uint32_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        evtest_rc preset = evtest_kit_preset(&kit, names[index], states[index], monthchange_module.reads[index + 1].bytes);
        if (preset != EVTEST_OK) return preset;
    }
    return EVTEST_OK;
}

int64_t monthchange_bench_at(const char *day) {
    return world_utc(day, WORLD_NOON);
}

evtest_rc monthchange_bench_tick(int64_t now_s) {
    clock_tick tick = {.missed = 0, .reserved = 0};
    return monthchange_bench_step(BOOKS_CLOCK_TICK, &tick, sizeof tick, now_s * MICROS);
}

evtest_rc monthchange_bench_step(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = time_us, .stored = false};
    step_time_us = event.time_us;
    return evtest_kit_step(&kit, &event);
}

evtest_rc monthchange_bench_start(int64_t time_us) {
    step_time_us = time_us;
    return evtest_kit_start(&kit, 1, time_us);
}

evtest_rc monthchange_bench_fold(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload,
                          .time_us = monthchange_bench_at("2026-12-01") * MICROS, .stored = true};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc monthchange_bench_refusal(uint64_t origin_seq, uint16_t origin_system) {
    ev_step_refused refusal = {.at_seq = 40, .origin_seq = origin_seq, .reason = EV_REFUSED_UNDECLARED_EMIT,
                               .kind = 9, .emit_kind = 9, .origin_system = origin_system};
    evtest_event event = {.kind = EV_KIND_STEP_REFUSED, .len = sizeof refusal, .payload = &refusal,
                          .time_us = monthchange_bench_at("2026-12-20") * MICROS, .stored = true};
    evtest_rc delivered = evtest_kit_deliver(&kit, &event);
    if (delivered != EVTEST_OK) return delivered;
    return evtest_kit_fold_delivery(&kit, &event);
}

#include "apps/club/app/club_app.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"

enum { PLACEHOLDER_STEP_BYTES = 4096 };

static const ev_catalog *const placeholder_libraries[] = {&clock_library};
static const ev_entry *const placeholder_entries[] = {&clock_tick_entry, &clock_wake_entry};
static const ev_catalog placeholder_catalogs[1] = {{.name = "placeholder.idle", .scope = 1,
                                               .entries = placeholder_entries, .entry_count = 2,
                                               .libraries = placeholder_libraries, .library_count = 1}};
static const ev_subsystem placeholder_subsystems[] = {{.name = "idle", .catalog = &placeholder_catalogs[0]}};

static void emit_nothing(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static const ev_emit money_emits[] = {{.kind = MONEY_SALES_NIGHT_FIGURES, .most = 1, .entry = &money_sales_night_figures_entry}};
static const ev_emit books_emits[] = {{.kind = BOOKS_FISCAL_DEVICE_SET, .most = 1, .entry = &books_fiscal_device_set_entry}};

static const ev_handler money_handlers[] = {{.kind = EV_KIND_STARTED, .least = sizeof(ev_started),
                                             .entry = &ev_rt_started_entry, .handle = emit_nothing,
                                             .emits = money_emits, .emit_count = 1}};
static const ev_handler books_handlers[] = {{.kind = EV_KIND_STARTED, .least = sizeof(ev_started),
                                             .entry = &ev_rt_started_entry, .handle = emit_nothing,
                                             .emits = books_emits, .emit_count = 1}};

static const ev_module money_source = {.name = "money.source", .handlers = money_handlers, .handler_count = 1};
static const ev_module books_source = {.name = "books.source", .handlers = books_handlers, .handler_count = 1};
static const ev_instance money_instances[] = {{.module = &money_source}};
static const ev_instance books_instances[] = {{.module = &books_source}};

static const ev_subsystem money_subsystems[] = {
    {.name = "money", .catalog = &money_catalog, .instances = money_instances, .instance_count = 1},
    {.name = "books", .catalog = &books_catalog, .instances = books_instances, .instance_count = 1}};

const ev_system club_money_placeholder = {.name = "money", .subsystems = money_subsystems,
                                          .subsystem_count = 2, .step_bytes = PLACEHOLDER_STEP_BYTES};
const ev_system club_outside_placeholder = {.name = "outside", .subsystems = placeholder_subsystems,
                                            .subsystem_count = 1, .step_bytes = PLACEHOLDER_STEP_BYTES};

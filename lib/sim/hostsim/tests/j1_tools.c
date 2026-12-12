#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/call/call.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/sim/hostsim/tests/j1.h"
#include "lib/view/rows/rows.h"

enum { ECHO_KEY_SYSTEM = 1, ECHO_KEY_SLOT = 2, ECHO_KEY_TOOL = 3, TOOL_STEP_BYTES = 524288 };

typedef struct echo_subject {
    uint16_t system;
    uint16_t slot;
    uint16_t tool;
} echo_subject;

static const ev_entry *const tool_entries[] = {&clock_tick_entry, &call_asked_entry, &call_reply_entry,
                                               &declare_row_entry, &clock_wake_entry};
static const ev_catalog *const tool_libraries[] = {&clock_library, &call_library, &declare_library};

static const ev_catalog alpha_catalog = {.name = "alpha.tools", .scope = J1_TOOL_SLOT, .entries = tool_entries,
                                         .entry_count = sizeof tool_entries / sizeof tool_entries[0],
                                         .libraries = tool_libraries,
                                         .library_count = sizeof tool_libraries / sizeof tool_libraries[0]};
static const ev_catalog beta_catalog = {.name = "beta.tools", .scope = J1_TOOL_SLOT, .entries = tool_entries,
                                        .entry_count = sizeof tool_entries / sizeof tool_entries[0],
                                        .libraries = tool_libraries,
                                        .library_count = sizeof tool_libraries / sizeof tool_libraries[0]};

static const ev_entry *const alpha_foreign_entries[] = {&call_request_1_entry, &endpoints_verdict_entry};
static const ev_entry *const beta_foreign_entries[] = {&call_request_2_entry, &endpoints_verdict_entry};
static const ev_catalog alpha_foreign = {.name = "alpha.foreign", .scope = EV_SCOPE_FOREIGN,
                                         .entries = alpha_foreign_entries, .entry_count = 2};
static const ev_catalog beta_foreign = {.name = "beta.foreign", .scope = EV_SCOPE_FOREIGN,
                                        .entries = beta_foreign_entries, .entry_count = 2};

static void echo_fill(rows *builder, const void *subject) {
    const echo_subject *echo = subject;
    rows_begin(builder, 0);
    rows_literal(builder, "answered by system ");
    rows_unsigned(builder, ECHO_KEY_SYSTEM, echo->system);
    rows_literal(builder, " slot ");
    rows_unsigned(builder, ECHO_KEY_SLOT, echo->slot);
    rows_literal(builder, " tool ");
    rows_unsigned(builder, ECHO_KEY_TOOL, echo->tool);
}

static void echo_on_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request asked;
    echo_subject subject;
    rows_reply reply = {.fill = echo_fill, .subject = &subject};
    call_reply fixed;
    uint32_t bytes;
    unsigned char *place;
    (void)head;
    memcpy(&asked, payload, sizeof asked);
    subject = (echo_subject){.system = ev_view_system(view), .slot = (uint16_t)(ev_view_base(view) / EV_SCOPE_KINDS),
                             .tool = asked.ticket.tool};
    memset(&fixed, 0, sizeof fixed);
    bytes = rows_prepare(&reply, asked.ticket.conn, &fixed);
    place = ev_reserve(out, J1_TOOL_REPLY, (uint32_t)sizeof fixed + bytes);
    if (place == NULL) return;
    memcpy(place, &fixed, sizeof fixed);
    if (bytes > 0u) rows_fill(&reply, place + sizeof fixed, bytes);
    ev_commit(out);
}

static void echo_fold(void *state, const ev_head *head, const unsigned char *payload) {
    j1_echo_book *book = state;
    call_request asked;
    memcpy(&asked, payload, sizeof asked);
    (void)head;
    book->asked++;
    book->last_system = asked.address.system;
    book->last_slot = asked.address.slot;
    book->last_tool = asked.ticket.tool;
}

static const ev_emit echo_emits[] = {{.kind = J1_TOOL_REPLY, .most = 1, .entry = &call_reply_entry}};

static const ev_handler echo_handlers[] = {{.kind = J1_TOOL_ASKED, .least = sizeof(call_request),
                                            .entry = &call_asked_entry, .handle = echo_on_asked,
                                            .emits = echo_emits, .emit_count = 1}};

static const ev_fold echo_folds[] = {
    {.kind = J1_TOOL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry, .fold = echo_fold},
};

static const ev_selector echo_selectors[] = {{.name = "tools.book", .offset = 0, .bytes = sizeof(j1_echo_book),
                                              .folds = echo_folds, .fold_count = 1}};

static const ev_module echo_module = {.name = "tools.echo", .handlers = echo_handlers, .handler_count = 1,
                                      .selectors = echo_selectors, .selector_count = 1,
                                      .state_bytes = sizeof(j1_echo_book)};

static const declare_tool alpha_tools[] = {
    {.name = "alpha_echo", .title = "Alpha echo", .description = "Answers which system took the call.",
     .schema = "{\"type\":\"object\"}"}};
static const declare_tool beta_tools[] = {
    {.name = "beta_echo", .title = "Beta echo", .description = "Answers which system took the call.",
     .schema = "{\"type\":\"object\"}"}};

static call_state alpha_call_state;
static call_state beta_call_state;
static declare_state alpha_declare_state;
static declare_state beta_declare_state;
static j1_echo_book alpha_book;
static j1_echo_book beta_book;

static const declare_state alpha_declare_initial = {.table = {.tools = alpha_tools, .tool_count = 1},
                                                    .progress = {.own = {.system = J1_ALPHA + 1, .slot = J1_TOOL_SLOT}}};
static const declare_state beta_declare_initial = {.table = {.tools = beta_tools, .tool_count = 1},
                                                   .progress = {.own = {.system = J1_BETA + 1, .slot = J1_TOOL_SLOT}}};

static const ev_instance alpha_instances[] = {
    {.module = &call_module, .state = &alpha_call_state, .state_bytes = sizeof alpha_call_state},
    {.module = &declare_module, .state = &alpha_declare_state, .initial = &alpha_declare_initial,
     .state_bytes = sizeof alpha_declare_state},
    {.module = &echo_module, .state = &alpha_book, .state_bytes = sizeof alpha_book},
};
static const ev_instance beta_instances[] = {
    {.module = &call_2_module, .state = &beta_call_state, .state_bytes = sizeof beta_call_state},
    {.module = &declare_module, .state = &beta_declare_state, .initial = &beta_declare_initial,
     .state_bytes = sizeof beta_declare_state},
    {.module = &echo_module, .state = &beta_book, .state_bytes = sizeof beta_book},
};

static const ev_subsystem alpha_subsystems[] = {{.name = "tools", .catalog = &alpha_catalog, .instances = alpha_instances,
                                                 .instance_count = sizeof alpha_instances / sizeof alpha_instances[0]}};
static const ev_subsystem beta_subsystems[] = {{.name = "tools", .catalog = &beta_catalog, .instances = beta_instances,
                                                .instance_count = sizeof beta_instances / sizeof beta_instances[0]}};

static const ev_kind_ref tool_inputs[] = {{J1_TOOL_TICK, &clock_tick_entry}};

const ev_system j1_alpha_system = {.name = "alpha", .subsystems = alpha_subsystems, .subsystem_count = 1,
                                   .foreign = &alpha_foreign, .inputs = tool_inputs, .input_count = 1,
                                   .step_bytes = TOOL_STEP_BYTES, .inbox_bytes = 4096, .inbox_inputs = 2};
const ev_system j1_beta_system = {.name = "beta", .subsystems = beta_subsystems, .subsystem_count = 1,
                                  .foreign = &beta_foreign, .inputs = tool_inputs, .input_count = 1,
                                  .step_bytes = TOOL_STEP_BYTES, .inbox_bytes = 4096, .inbox_inputs = 2};

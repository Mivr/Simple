#include <stdbool.h>
#include <string.h>

#include "lib/mod/call/call.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/front/system/tests/front_rig.h"
#include "systems/front/system/tests/front_standin.h"

const char rig_standin_text[] = "The stand-in answers.\n";
static const char refuse_word[] = "refuse";
static const char member_email[] = "member@example.test";

static const char standin_schema[] = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":true}";

static const declare_tool standin_tools[RIG_TOOLS] = {
    {.name = "list_people", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "add_person", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "update_person", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "remove_person", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_reservations", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_reservation", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = DECLARE_READ_ONLY},
    {.name = "update_reservation", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "cancel_reservation", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "reinstate_reservation", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "book_reservation", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "add_shift", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "approve_schedule", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "assign_shift", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "comment_on_request", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "edit_request", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "export_schedule", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "find_events", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "get_labour_report", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "get_request", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "get_staff_coverage", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_contracts", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_default_shifts", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_positions", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_requests", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_series", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_shifts", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_upcoming_events", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "my_shifts", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "remove_shift", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "report_bug", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "request_feature", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "set_contract", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "set_default_shifts", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "set_position", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "set_request_status", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "set_role", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "unassign_shift", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "withdraw_request", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "get_sync_status", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "sync_now", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "get_night_income", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_income", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "set_night_forecast", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_products", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_categories", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "add_product", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "update_product", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "remove_product", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "restore_product", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "get_product_change", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "add_category", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "update_category", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "remove_category", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_cash_ledger", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "get_cash_balance", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "get_cash_summary", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_cash_counts", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "add_cash_entry", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "void_cash_entry", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "record_cash_count", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "book_till_cash", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "get_card_income", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "get_wallet", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "request_payment", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_payment_requests", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "mark_payment_paid", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "cancel_payment_request", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "submit_invoice_file", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_invoice_files_to_read", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "submit_invoice_reading", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_invoices", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "get_invoice", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "correct_invoice", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "link_invoice_payment", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "unlink_invoice_payment", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "mark_not_an_invoice", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_bank_accounts", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "set_bank_account", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "submit_bank_statement", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "submit_bank_lines", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_bank_lines", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "suggest_matches", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "apply_certain_matches", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "match_money", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "dissolve_match", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "void_bank_entry", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "get_month_status", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "confirm_month_item", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "list_fiscal_devices", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "set_fiscal_device", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "submit_fiscal_report", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "get_fiscal_month", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "set_supplier_class", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "get_month_pnl", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "export_month", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "close_month", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
    {.name = "reopen_month", .title = "Stand-in tool", .description = "Answers for the stand-in.", .schema = standin_schema,
     .annotations = 0},
};

const declare_table rig_standin_table = {.tools = standin_tools, .tool_count = RIG_TOOLS};

static const declare_state standin_declare_initial = {
    .table = {.tools = standin_tools, .tool_count = RIG_TOOLS},
    .progress = {.own = {.system = RIG_STANDIN + 1, .slot = 1}}};

static void fill_text(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, 1);
    rows_literal(builder, rig_standin_text);
}

static bool has_word(const unsigned char *tail, uint32_t bytes) {
    for (uint32_t index = 0; index + sizeof refuse_word - 1u <= bytes; index++) {
        if (memcmp(tail + index, refuse_word, sizeof refuse_word - 1u) == 0) return true;
    }
    return false;
}

static void send_reply(uint64_t conn, ev_out *out) {
    rows_reply reply = {.fill = fill_text, .subject = NULL, .is_error = 0};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, conn, &fixed);
    unsigned char *place = ev_reserve(out, STANDIN_REPLY_SLOT, CALL_REPLY_BYTES + bytes);
    if (place == NULL) return;
    memcpy(place, &fixed, sizeof fixed);
    rows_fill(&reply, place + sizeof fixed, bytes);
    ev_commit(out);
}

static void on_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request request;
    uint32_t bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &bytes);
    (void)head;
    memcpy(&request, payload, sizeof request);
    send_reply(request.ticket.conn, out);
    if (tail != NULL && has_word(tail, bytes)) send_reply(request.ticket.conn, out);
}

static void on_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    caller_known known = {.conn = 0, .person = 1, .email_bytes = sizeof member_email - 1u};
    unsigned char *place = ev_reserve(out, STANDIN_KNOWN_SLOT, (uint32_t)sizeof known + known.email_bytes);
    (void)view;
    (void)head;
    (void)payload;
    if (place == NULL) return;
    memcpy(place, &known, sizeof known);
    memcpy(place + sizeof known, member_email, known.email_bytes);
    ev_commit(out);
}

static const ev_entry *const answer_slots[] = {&call_asked_entry, &call_reply_entry, &caller_known_entry};
static const ev_emit asked_emits[] = {{.kind = STANDIN_REPLY_SLOT, .most = 1, .entry = &call_reply_entry}};
static const ev_emit started_emits[] = {{.kind = STANDIN_KNOWN_SLOT, .most = 1, .entry = &caller_known_entry}};

static const ev_handler answer_handlers[] = {
    {.kind = STANDIN_ASKED_SLOT, .least = sizeof(call_request), .entry = &call_asked_entry, .handle = on_asked,
     .emits = asked_emits, .emit_count = 1},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = on_started,
     .emits = started_emits, .emit_count = 1},
};

static const ev_module answer_module = {.name = "tools.answer", .handlers = answer_handlers, .handler_count = 2,
                                        .slots = answer_slots, .slot_count = 3};

static call_state standin_unwrap_state;
static declare_state standin_declare_state;

static const ev_instance standin_instances[] = {
    {.module = &call_module, .state = &standin_unwrap_state, .state_bytes = sizeof standin_unwrap_state},
    {.module = &declare_module, .state = &standin_declare_state, .initial = &standin_declare_initial,
     .state_bytes = sizeof standin_declare_state},
    {.module = &answer_module},
};

static const ev_catalog *const standin_libraries[] = {&clock_library, &call_library, &declare_library, &caller_library};

static const ev_entry *const standin_entries[] = {&clock_tick_entry, &call_asked_entry, &call_reply_entry,
                                                  &declare_row_entry, &caller_known_entry, &clock_wake_entry};

static const ev_catalog standin_catalog = {.name = "standin.tools", .scope = 1, .entries = standin_entries,
                                           .entry_count = sizeof standin_entries / sizeof standin_entries[0],
                                           .libraries = standin_libraries,
                                           .library_count = sizeof standin_libraries / sizeof standin_libraries[0]};

static const ev_subsystem standin_subsystems[] = {
    {.name = "tools", .catalog = &standin_catalog, .instances = standin_instances,
     .instance_count = sizeof standin_instances / sizeof standin_instances[0]}};

static const ev_entry *const foreign_entries[] = {&call_request_1_entry, &endpoints_verdict_entry};

static const ev_catalog standin_foreign = {.name = "standin.foreign", .scope = EV_SCOPE_FOREIGN,
                                           .entries = foreign_entries, .entry_count = 2};

static const ev_kind_ref standin_inputs[] = {{STANDIN_CLOCK_TICK, &clock_tick_entry}};

const ev_system rig_standin_system = {.name = "standin", .subsystems = standin_subsystems, .subsystem_count = 1,
                                      .foreign = &standin_foreign, .inputs = standin_inputs, .input_count = 1,
                                      .step_bytes = 524288, .inbox_bytes = 4096, .inbox_inputs = 1};

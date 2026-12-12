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
#include "systems/demo_front/system/tests/front_rig.h"
#include "systems/demo_front/system/tests/front_standin.h"

const char demo_front_rig_standin_text[] = "The stand-in answers.\n";
static const char refuse_word[] = "refuse";
static const char member_email[] = "member@example.test";

static const declare_tool standin_tools[RIG_TOOLS] = {
    {.name = "counter_add", .title = "Add to a counter",
     .description = "Adds an amount to one of the sample's 64 counters and answers the new total. A counter stays from "
                    "-5000 to 5000; an addition that would leave that range is refused and changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"counter\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":64,"
               "\"description\":\"Which counter, 1 to 64.\"},\"amount\":{\"type\":\"integer\",\"minimum\":-1000,"
               "\"maximum\":1000,\"description\":\"What to add, -1000 to 1000.\"}},\"required\":[\"counter\","
               "\"amount\"],\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "counter_show", .title = "Show a counter", .description = "Answers the total of one of the sample's 64 counters.",
     .schema = "{\"type\":\"object\",\"properties\":{\"counter\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":64,"
               "\"description\":\"Which counter, 1 to 64.\"}},\"required\":[\"counter\"],"
               "\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
};

const declare_table demo_front_rig_standin_table = {.tools = standin_tools, .tool_count = RIG_TOOLS};

static const declare_state standin_declare_initial = {
    .table = {.tools = standin_tools, .tool_count = RIG_TOOLS},
    .progress = {.own = {.system = RIG_STANDIN + 1, .slot = 1}}};

static void fill_text(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, 1);
    rows_literal(builder, demo_front_rig_standin_text);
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
    {.module = &call_2_module, .state = &standin_unwrap_state, .state_bytes = sizeof standin_unwrap_state},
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

static const ev_entry *const foreign_entries[] = {&call_request_2_entry, &endpoints_verdict_entry};

static const ev_catalog standin_foreign = {.name = "standin.foreign", .scope = EV_SCOPE_FOREIGN,
                                           .entries = foreign_entries, .entry_count = 2};

const ev_system demo_front_rig_standin_system = {.name = "standin", .subsystems = standin_subsystems, .subsystem_count = 1,
                                      .foreign = &standin_foreign, .step_bytes = 524288};

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/mcpserve/src/mcpserve_internal.h"
#include "lib/view/caller/caller.h"

enum { MODE_LOG = 2 };

static const char empty_text[] = "";

static void identify(mcpserve_work *work, mcpserve_taking *call, const caller_admission *admission) {
    uint32_t person = 0;
    bool service = admission->kind == CALLER_ADMIT_SERVICE;
    call->reader = service ? 1u : 0u;
    call->caller = service ? CALL_CALLER_READER : CALL_CALLER_PERSON;
    if (!service && call->event->check.mode == MODE_LOG) call->caller = CALL_CALLER_LOGGED;
    call->email = admission->email;
    if (work->table->menu.server.has_directory != 1u) {
        if (service) mcpserve_send_now(work, call, 0);
        if (!service) mcpserve_answer_taking(work, call, 0, core_str_from_cstr(caller_refusal_text(0)));
        return;
    }
    person = mcpserve_person_of(mcpserve_read_emails(work->view), call->email);
    if (person != 0u) mcpserve_send_now(work, call, person);
    if (person == 0u) mcpserve_park(work, call);
}

static core_str_t service_email(const mcpserve_work *work) {
    core_str_t email = {NULL, 1};
    if (!mcpserve_text_of(work->table, work->table->menu.server.service_email, &email)) return (core_str_t){NULL, 1};
    return email;
}

void mcpserve_take_call(mcpserve_work *work, const http_received *event, const mcpserve_parts *parts,
                        const mcp_in_t *request) {
    mcpserve_taking call = {event, parts, request, mcpserve_tool_slot(work), mcpserve_family_slot(work), 0, 0, 0, {NULL, 0}};
    caller_parts who = {parts->kid, parts->email, parts->claim};
    caller_admission admission;
    call.action = mcpserve_action_slot(work, call.family);
    if (call.tool == MCPSERVE_NO_SLOT || call.family == MCPSERVE_NO_SLOT || call.action == MCPSERVE_NO_SLOT) {
        mcpserve_answer_taking(work, &call, 1u, (core_str_t){empty_text, 0});
        return;
    }
    admission = caller_admit(&event->check, &who, service_email(work));
    if (admission.kind == CALLER_ADMIT_FORGED) {
        (void)mcpserve_send_bare(work, MCPSERVE_STATUS_FORBIDDEN);
        return;
    }
    if (admission.kind == CALLER_ADMIT_EMAIL || admission.kind == CALLER_ADMIT_SERVICE) {
        identify(work, &call, &admission);
        return;
    }
    mcpserve_answer_taking(work, &call, 0, admission.refusal);
}

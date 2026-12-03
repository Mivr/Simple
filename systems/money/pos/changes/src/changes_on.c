#include "systems/money/pos/changes/src/changes_glue.h"

static bool ticket_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool envelope_holds(const call_request *call) {
    if (!ticket_holds(call) || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

static bool request_menu(const ev_view *view, changes_reply *reply) {
    bool products = reply->command == POS_COMMAND_REQUEST_ADD || reply->command == POS_COMMAND_REQUEST_CHANGE;
    if (!envelope_holds(reply->call)) return false;
    reply->menu = changes_read_menu(view);
    if (reply->menu != NULL) return true;
    changes_answer_broken(reply->call, products, reply->out);
    return false;
}

static bool result_menu(const ev_view *view, changes_reply *reply) {
    reply->menu = changes_read_menu(view);
    return reply->menu != NULL;
}

void changes_on_request_add(const ev_view *view, const ev_head *head, const pos_request_add *event, ev_out *out) {
    changes_reply reply = {.call = &event->call, .command = POS_COMMAND_REQUEST_ADD, .out = out};
    (void)head;
    if (request_menu(view, &reply)) changes_request_add(&reply, event);
}

void changes_on_request_change(const ev_view *view, const ev_head *head, const pos_request_change *event, ev_out *out) {
    changes_reply reply = {.call = &event->call, .command = POS_COMMAND_REQUEST_CHANGE, .out = out};
    (void)head;
    if (request_menu(view, &reply)) changes_request_change(&reply, event);
}

void changes_on_request_category_add(const ev_view *view, const ev_head *head, const pos_request_category_add *event, ev_out *out) {
    changes_reply reply = {.call = &event->call, .command = POS_COMMAND_REQUEST_CATEGORY_ADD, .out = out};
    (void)head;
    if (request_menu(view, &reply)) changes_request_category_add(&reply, event);
}

void changes_on_request_category_change(const ev_view *view, const ev_head *head, const pos_request_category_change *event,
                                        ev_out *out) {
    changes_reply reply = {.call = &event->call, .command = POS_COMMAND_REQUEST_CATEGORY_CHANGE, .out = out};
    (void)head;
    if (request_menu(view, &reply)) changes_request_category_change(&reply, event);
}

void changes_on_request_category_discard(const ev_view *view, const ev_head *head, const pos_request_category_discard *event,
                                         ev_out *out) {
    changes_reply reply = {.call = &event->call, .command = POS_COMMAND_REQUEST_CATEGORY_DISCARD, .out = out};
    (void)head;
    if (request_menu(view, &reply)) changes_request_category_discard(&reply, event);
}

void changes_on_change_done(const ev_view *view, const ev_head *head, const pos_change_done *event, ev_out *out) {
    changes_reply reply = {.command = POS_COMMAND_CHANGE_DONE, .out = out};
    (void)head;
    if (result_menu(view, &reply)) changes_change_done(&reply, event);
}

void changes_on_change_refused(const ev_view *view, const ev_head *head, const pos_failure *event, ev_out *out) {
    changes_reply reply = {.command = POS_COMMAND_CHANGE_REFUSED, .out = out};
    (void)head;
    if (result_menu(view, &reply)) changes_change_refused(&reply, event);
}

void changes_on_category_done(const ev_view *view, const ev_head *head, const pos_category_done *event, ev_out *out) {
    changes_reply reply = {.command = POS_COMMAND_CATEGORY_DONE, .out = out};
    (void)head;
    if (result_menu(view, &reply)) changes_category_done(&reply, event);
}

void changes_on_category_refused(const ev_view *view, const ev_head *head, const pos_failure *event, ev_out *out) {
    changes_reply reply = {.command = POS_COMMAND_CATEGORY_REFUSED, .out = out};
    (void)head;
    if (result_menu(view, &reply)) changes_category_refused(&reply, event);
}

void changes_on_put_category(const ev_view *view, const ev_head *head, const pos_put_category *event, ev_out *out) {
    changes_reply reply = {.command = POS_COMMAND_PUT_CATEGORY, .out = out};
    (void)head;
    if (result_menu(view, &reply)) changes_list_category(&reply, event);
}

void changes_on_put_category_name(const ev_view *view, const ev_head *head, const pos_group *event, ev_out *out) {
    changes_reply reply = {.command = POS_COMMAND_PUT_CATEGORY_NAME, .out = out};
    (void)head;
    if (result_menu(view, &reply)) changes_name_category(&reply, event);
}

void changes_on_categories_complete(const ev_view *view, const ev_head *head, const pos_categories_complete *event, ev_out *out) {
    changes_reply reply = {.command = POS_COMMAND_CATEGORIES_COMPLETE, .out = out};
    (void)head;
    if (result_menu(view, &reply)) changes_categories_complete(&reply, event);
}

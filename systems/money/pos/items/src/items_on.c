#include "systems/money/pos/items/src/items_glue.h"

static bool reply_of(const ev_view *view, uint16_t command, ev_out *out, items_reply *reply) {
    reply->menu = items_read_menu(view);
    reply->command = command;
    reply->out = out;
    return reply->menu != NULL;
}

void items_on_put_item(const ev_view *view, const ev_head *head, const pos_put_item *event, ev_out *out) {
    items_reply reply;
    (void)head;
    if (reply_of(view, POS_COMMAND_PUT_ITEM, out, &reply)) items_put_item(&reply, event);
}

void items_on_put_item_name(const ev_view *view, const ev_head *head, const pos_put_name *event, ev_out *out) {
    items_reply reply;
    (void)head;
    if (reply_of(view, POS_COMMAND_PUT_ITEM_NAME, out, &reply)) items_put_name(&reply, event);
}

void items_on_put_group(const ev_view *view, const ev_head *head, const pos_group *event, ev_out *out) {
    items_reply reply;
    (void)head;
    if (reply_of(view, POS_COMMAND_PUT_GROUP, out, &reply)) items_put_group(&reply, event);
}

void items_on_pull_complete(const ev_view *view, const ev_head *head, const pos_pull_complete *event, ev_out *out) {
    items_reply reply;
    (void)head;
    if (reply_of(view, POS_COMMAND_PULL_COMPLETE, out, &reply)) items_pull_complete(&reply, event);
}

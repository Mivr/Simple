#include <string.h>

#include "systems/money/pos/changes/src/changes_part.h"

const char changes_reason_unknown_value[POS_REASON_BYTES] = "the POS answer carried a value this server does not know";

void changes_put_change_set(const changes_reply *reply, const pos_change_set *event) {
    (void)changes_emit_change_set(reply->out, event);
}

void changes_put_change_named(const changes_reply *reply, const pos_change_named *event) {
    (void)changes_emit_change_named(reply->out, event);
}

void changes_put_item_dropped(const changes_reply *reply, uint32_t key) {
    pos_key event = {.key = key};
    (void)changes_emit_item_dropped(reply->out, &event);
}

void changes_put_group_dropped(const changes_reply *reply, uint32_t group) {
    pos_group_id event = {.group = group};
    (void)changes_emit_group_dropped(reply->out, &event);
}

void changes_put_category_change_set(const changes_reply *reply, const pos_category_change_set *event) {
    (void)changes_emit_category_change_set(reply->out, event);
}

void changes_put_category_dropped(const changes_reply *reply, uint32_t group) {
    pos_group_id event = {.group = group};
    (void)changes_emit_category_dropped(reply->out, &event);
}

void changes_put_category_failure(const changes_reply *reply, const pos_failure *event) {
    (void)changes_emit_category_failed(reply->out, event);
}

void changes_put_category_failed(const changes_reply *reply, uint32_t change, uint32_t rev, const char *reason) {
    pos_failure event;
    size_t length = strlen(reason);
    memset(&event, 0, sizeof event);
    event.change = change;
    event.rev = rev;
    memcpy(event.reason, reason, length < sizeof event.reason ? length : sizeof event.reason);
    changes_put_category_failure(reply, &event);
}

void changes_put_change_failed(const changes_reply *reply, const pos_failure *event) {
    (void)changes_emit_change_failed(reply->out, event);
}

void changes_put_change_applied(const changes_reply *reply, const pos_change_applied *event) {
    (void)changes_emit_change_applied(reply->out, event);
}

void changes_put_category_applied(const changes_reply *reply, const pos_category_applied *event) {
    (void)changes_emit_category_applied(reply->out, event);
}

void changes_put_category_gone(const changes_reply *reply, uint32_t group) {
    pos_group_id event = {.group = group};
    (void)changes_emit_category_gone(reply->out, &event);
}

void changes_put_category_set(const changes_reply *reply, const pos_category_set *event) {
    (void)changes_emit_category_set(reply->out, event);
}

void changes_put_group_set(const changes_reply *reply, const pos_group *event) {
    (void)changes_emit_group_set(reply->out, event);
}

pos_rejected changes_refusal(const changes_reply *reply, uint8_t reason) {
    pos_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.command = reply->command;
    rejected.reason = reason;
    return rejected;
}

void changes_refuse(const changes_reply *reply, const pos_rejected *rejected) {
    (void)changes_emit_rejected(reply->out, rejected);
}

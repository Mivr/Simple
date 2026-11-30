#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/icash/icashsync/tests/synchub.h"

typedef struct {
    uint8_t outcome;
    uint16_t http;
    uint16_t retry_after_s;
    uint32_t commands;
    icash_done_t done;
} reply_t;

static void command(reply_t *reply, uint16_t type, const void *payload, size_t bytes) {
    (void)shub_command(type, payload, bytes);
    reply->commands++;
}

static void record(uint16_t op, bool login, int64_t now, const icash_arg_t *arg) {
    shub_call_t *call;
    if (shub_pos.n_calls >= SHUB_CALLS_CAP) return;
    call = &shub_pos.calls[shub_pos.n_calls++];
    call->op = op;
    call->login = login;
    call->at_utc = now;
    call->arg = *arg;
}

static void send_done(const club_net_wanted_t *wanted, const reply_t *reply, int64_t now) {
    club_net_done_t done;
    memset(&done, 0, sizeof done);
    done.call = wanted->call;
    done.op = wanted->op;
    done.adapter = CLUB_ADAPTER_ICASH;
    done.outcome = reply->outcome;
    done.http_status = reply->http;
    done.retry_after_s = reply->retry_after_s;
    done.commands = reply->commands;
    done.now_utc = now;
    memcpy(done.arg, &reply->done, sizeof done.arg);
    (void)shub_command(CLUB_NET_DONE, &done, sizeof done);
}

static void put_groups(reply_t *reply) {
    pos_group_t group;
    size_t index;
    for (index = 0; index < shub_pos.n_groups; index++) {
        memset(&group, 0, sizeof group);
        group.group = shub_pos.groups[index].id;
        memcpy(group.name, shub_pos.groups[index].name, POS_NAME_BYTES);
        command(reply, POS_PUT_GROUP, &group, sizeof group);
    }
}

static void put_item(reply_t *reply, const shub_item_t *item, uint32_t prev) {
    pos_put_item_t put;
    pos_put_name_t name;
    memset(&put, 0, sizeof put);
    memset(&name, 0, sizeof name);
    put.pos_id = item->pos_id;
    put.prev_pos_id = prev;
    put.price_cents = item->price_cents;
    put.tax_group = SHUB_TAX_GROUP;
    put.unit = SHUB_UNIT;
    put.groups[0] = item->group;
    put.n_groups = 1;
    memcpy(put.inv, item->inv, POS_INV_BYTES);
    name.pos_id = item->pos_id;
    memcpy(name.name, item->name, POS_NAME_BYTES);
    command(reply, POS_PUT_ITEM, &put, sizeof put);
    command(reply, POS_PUT_ITEM_NAME, &name, sizeof name);
}

static void answer_items(const icash_arg_t *arg, reply_t *reply) {
    pos_pull_complete_t complete;
    uint32_t prev = arg->prev_id, rows = 0;
    size_t index;
    put_groups(reply);
    for (index = arg->offset; index < shub_pos.n_items && rows < ICASH_PAGE_ROWS; index++, rows++) {
        put_item(reply, &shub_pos.items[index], prev);
        prev = shub_pos.items[index].pos_id;
    }
    reply->done.answer = ICASH_ANSWER_DATA;
    reply->done.rows = rows;
    reply->done.total = (uint32_t)shub_pos.n_items;
    reply->done.last_id = prev;
    reply->done.put = rows;
    if (rows == ICASH_PAGE_ROWS && arg->offset + rows < shub_pos.n_items) return;
    reply->done.flags = ICASH_DONE_END;
    complete.last_pos_id = prev;
    complete.count = arg->count + rows;
    command(reply, POS_PULL_COMPLETE, &complete, sizeof complete);
}

static void put_category(reply_t *reply, const shub_group_t *row, uint32_t prev) {
    pos_group_t name;
    pos_put_category_t put;
    memset(&name, 0, sizeof name);
    memset(&put, 0, sizeof put);
    name.group = row->id;
    memcpy(name.name, row->name, POS_NAME_BYTES);
    put.group = row->id;
    put.prev_group = prev;
    put.order = row->order;
    command(reply, POS_PUT_CATEGORY_NAME, &name, sizeof name);
    command(reply, POS_PUT_CATEGORY, &put, sizeof put);
}

static void answer_groups(const icash_arg_t *arg, reply_t *reply) {
    pos_categories_complete_t complete;
    uint32_t prev = arg->prev_id, rows = 0;
    size_t index;
    for (index = arg->offset; index < shub_pos.n_groups && rows < ICASH_PAGE_ROWS; index++, rows++) {
        put_category(reply, &shub_pos.groups[index], prev);
        prev = shub_pos.groups[index].id;
    }
    reply->done.answer = ICASH_ANSWER_DATA;
    reply->done.rows = rows;
    reply->done.total = (uint32_t)shub_pos.n_groups;
    reply->done.last_id = prev;
    reply->done.put = rows;
    if (arg->offset + rows < shub_pos.n_groups) return;
    reply->done.flags = ICASH_DONE_END;
    complete.last_group = prev;
    complete.count = arg->count + rows;
    command(reply, POS_CATEGORIES_COMPLETE, &complete, sizeof complete);
}

static void category_done(const icash_arg_t *arg, reply_t *reply, uint32_t group) {
    pos_category_done_t done;
    memset(&done, 0, sizeof done);
    done.change = arg->id;
    done.rev = arg->rev;
    done.group = group;
    command(reply, POS_CATEGORY_DONE, &done, sizeof done);
    reply->done.answer = ICASH_ANSWER_CHANGE_DONE;
    reply->done.pos_id = group;
}

static shub_group_t *group_row(uint32_t id) {
    size_t index;
    for (index = 0; index < shub_pos.n_groups; index++) {
        if (shub_pos.groups[index].id == id) return &shub_pos.groups[index];
    }
    return NULL;
}

static shub_group_t *new_group_row(void) {
    shub_group_t *row;
    if (shub_pos.n_groups >= SHUB_GROUPS_CAP) return NULL;
    row = &shub_pos.groups[shub_pos.n_groups++];
    memset(row, 0, sizeof *row);
    row->id = shub_pos.next_group_id++;
    return row;
}

static void answer_group_write(uint16_t op, const icash_arg_t *arg, reply_t *reply, bool answer) {
    pos_category_push_t push;
    shub_group_t *row;
    if (!pos_category_push(shub_catalog(), arg->id, &push)) return;
    row = op == ICASH_OP_GROUP_ADD ? new_group_row() : group_row(arg->group);
    if (row == NULL) return;
    memset(row->name, 0, sizeof row->name);
    memcpy(row->name, push.name.ptr, push.name.len < POS_NAME_BYTES ? push.name.len : POS_NAME_BYTES);
    row->order = push.order;
    if (answer) category_done(arg, reply, op == ICASH_OP_GROUP_ADD ? row->id : 0);
}

static void send_listed(reply_t *reply, uint8_t pass, const uint32_t *ids, uint8_t n, uint32_t prev, uint8_t flags) {
    icash_listed_t listed;
    memset(&listed, 0, sizeof listed);
    listed.pass = pass;
    listed.n = n;
    listed.prev_id = prev;
    listed.flags = flags;
    memcpy(listed.ids, ids, n * sizeof ids[0]);
    command(reply, ICASH_LISTED, &listed, sizeof listed);
}

static bool listed_by(const shub_receipt_t *receipt, int64_t from, int64_t now) {
    return receipt->complete_utc >= from && receipt->complete_utc <= now;
}

static uint32_t completed_total(int64_t from, int64_t now) {
    uint32_t total = 0;
    size_t index;
    for (index = 0; index < shub_pos.n_receipts; index++) {
        if (listed_by(&shub_pos.receipts[index], from, now)) total++;
    }
    return total;
}

static void put_taken(reply_t *reply, int64_t mark_utc) {
    sales_taken_up_to_t taken = {mark_utc};
    command(reply, SALES_PUT_TAKEN_UP_TO, &taken, sizeof taken);
}

static void list_page(const icash_arg_t *arg, int64_t from, int64_t now, reply_t *reply) {
    uint32_t ids[ICASH_LISTED_IDS], seen = 0;
    uint8_t n = 0;
    size_t index;
    for (index = 0; index < shub_pos.n_receipts && reply->done.rows < ICASH_PAGE_ROWS; index++) {
        const shub_receipt_t *receipt = &shub_pos.receipts[index];
        if (!listed_by(receipt, from, now) || seen++ < arg->offset) continue;
        reply->done.rows++;
        ids[n++] = receipt->id;
        if (receipt->complete_utc > reply->done.newest_utc) reply->done.newest_utc = receipt->complete_utc;
        if (n == ICASH_LISTED_IDS) {
            send_listed(reply, ICASH_PASS_COMPLETED, ids, n, 0, 0);
            n = 0;
        }
    }
    if (n > 0) send_listed(reply, ICASH_PASS_COMPLETED, ids, n, 0, 0);
}

static void answer_completed(const icash_arg_t *arg, int64_t now, reply_t *reply) {
    int64_t from = arg->from_utc != 0 ? arg->from_utc : now - ICASH_DEFAULT_HISTORY_S;
    if (arg->offset == 0 && arg->mark_utc > 0) put_taken(reply, arg->mark_utc);
    reply->done.answer = ICASH_ANSWER_DATA;
    reply->done.total = completed_total(from, now);
    list_page(arg, from, now, reply);
    if (reply->done.rows < ICASH_PAGE_ROWS || arg->offset + reply->done.rows >= reply->done.total) {
        reply->done.flags = ICASH_DONE_END;
    }
}

static void put_receipt(reply_t *reply, uint32_t id, uint8_t status, int64_t complete_utc, int64_t now) {
    sales_receipt_t put;
    memset(&put, 0, sizeof put);
    put.receipt = id;
    put.night = eutime_night(status == SALES_STATUS_COMPLETE ? complete_utc : now, CLUB_UTC_OFFSET_S);
    put.complete_utc = status == SALES_STATUS_COMPLETE ? complete_utc : 0;
    put.card_cents = status == SALES_STATUS_COMPLETE ? 1500 : 0;
    put.other_cents = status == SALES_STATUS_OPEN ? 900 : 0;
    put.reg = SALES_REG_BAR;
    put.status = status;
    put.kind = SALES_KIND_SALE;
    command(reply, SALES_PUT_RECEIPT, &put, sizeof put);
}

static bool is_open(uint32_t id) {
    size_t index;
    for (index = 0; index < shub_pos.n_open; index++) {
        if (shub_pos.open[index] == id) return true;
    }
    return false;
}

static void answer_receipt(const icash_arg_t *arg, int64_t now, reply_t *reply) {
    size_t index;
    reply->done.answer = ICASH_ANSWER_DATA;
    if (is_open(arg->id)) {
        put_receipt(reply, arg->id, SALES_STATUS_OPEN, 0, now);
        reply->done.status = SALES_STATUS_OPEN;
        return;
    }
    for (index = 0; index < shub_pos.n_receipts; index++) {
        if (shub_pos.receipts[index].id != arg->id || shub_pos.receipts[index].complete_utc > now) continue;
        put_receipt(reply, arg->id, SALES_STATUS_COMPLETE, shub_pos.receipts[index].complete_utc, now);
        reply->done.status = SALES_STATUS_COMPLETE;
        reply->done.put = 1;
        return;
    }
}

static void answer_open(const icash_arg_t *arg, int64_t now, reply_t *reply) {
    uint32_t ids[ICASH_LISTED_IDS];
    uint8_t n = 0;
    size_t index;
    for (index = 0; index < shub_pos.n_open && n < ICASH_LISTED_IDS; index++) {
        ids[n++] = shub_pos.open[index];
        put_receipt(reply, shub_pos.open[index], SALES_STATUS_OPEN, 0, now);
    }
    send_listed(reply, ICASH_PASS_OPEN, ids, n, arg->prev_id, ICASH_LISTED_END);
    reply->done.answer = ICASH_ANSWER_DATA;
    reply->done.rows = n;
    reply->done.total = n;
    reply->done.last_id = n > 0 ? ids[n - 1u] : arg->prev_id;
    reply->done.flags = ICASH_DONE_END;
}

static void copy_str(char *dst, size_t cap, core_str_t text) {
    memcpy(dst, text.ptr, text.len < cap ? text.len : cap);
}

static void answer_add(const icash_arg_t *arg, reply_t *reply, bool answer) {
    pos_change_info_t change;
    pos_change_done_t done;
    shub_item_t *item;
    if (!pos_change_get(shub_catalog(), arg->id, &change) || shub_pos.n_items >= SHUB_ITEMS_CAP) return;
    item = &shub_pos.items[shub_pos.n_items++];
    memset(item, 0, sizeof *item);
    item->pos_id = shub_pos.next_pos_id++;
    item->group = change.group;
    item->price_cents = change.price_cents;
    copy_str(item->inv, POS_INV_BYTES, change.inv);
    copy_str(item->name, POS_NAME_BYTES, change.name);
    if (!answer) return;
    memset(&done, 0, sizeof done);
    done.change = arg->id;
    done.rev = arg->rev;
    done.pos_id = item->pos_id;
    command(reply, POS_CHANGE_DONE, &done, sizeof done);
    reply->done.answer = ICASH_ANSWER_CHANGE_DONE;
    reply->done.pos_id = item->pos_id;
}

static void answer_update(const icash_arg_t *arg, reply_t *reply) {
    pos_change_info_t change;
    pos_change_done_t done;
    size_t index;
    if (!pos_change_get(shub_catalog(), arg->id, &change)) return;
    for (index = 0; index < shub_pos.n_items; index++) {
        if (shub_pos.items[index].pos_id == change.pos_id) shub_pos.items[index].price_cents = change.price_cents;
    }
    memset(&done, 0, sizeof done);
    done.change = arg->id;
    done.rev = arg->rev;
    command(reply, POS_CHANGE_DONE, &done, sizeof done);
    reply->done.answer = ICASH_ANSWER_CHANGE_DONE;
}

static void answer(uint16_t op, const icash_arg_t *arg, int64_t now, reply_t *reply) {
    if (op == ICASH_OP_GROUPS) answer_groups(arg, reply);
    if (op == ICASH_OP_GROUP_ADD || op == ICASH_OP_GROUP_UPDATE) answer_group_write(op, arg, reply, true);
    if (op == ICASH_OP_ITEMS) answer_items(arg, reply);
    if (op == ICASH_OP_COMPLETED) answer_completed(arg, now, reply);
    if (op == ICASH_OP_DELETED) reply->done = (icash_done_t){.answer = ICASH_ANSWER_DATA, .flags = ICASH_DONE_END};
    if (op == ICASH_OP_OPEN) answer_open(arg, now, reply);
    if (op == ICASH_OP_RECEIPT) answer_receipt(arg, now, reply);
    if (op == ICASH_OP_ADD) answer_add(arg, reply, true);
    if (op == ICASH_OP_UPDATE) answer_update(arg, reply);
}

static void refuse_change(const icash_arg_t *arg, reply_t *reply) {
    pos_failure_t failure;
    memset(&failure, 0, sizeof failure);
    failure.change = arg->id;
    failure.rev = arg->rev;
    memcpy(failure.reason, "Invented refusal", 16);
    command(reply, POS_CHANGE_REFUSED, &failure, sizeof failure);
    reply->done.answer = ICASH_ANSWER_CHANGE_REFUSED;
}

static void fail(uint16_t op, const icash_arg_t *arg, reply_t *reply) {
    uint8_t outcome = shub_pos.fail_outcome;
    shub_pos.fail_times--;
    if (shub_pos.fail_lands && op == ICASH_OP_ADD) answer_add(arg, reply, false);
    if (shub_pos.fail_lands && op == ICASH_OP_GROUP_ADD) answer_group_write(op, arg, reply, false);
    memset(&reply->done, 0, sizeof reply->done);
    reply->outcome = outcome;
    reply->http = 0;
    if (outcome == CLUB_NET_LIMITED) {
        reply->http = 429;
        reply->retry_after_s = shub_pos.fail_retry_after_s;
        reply->done.answer = ICASH_ANSWER_HTTP_ERROR;
    }
    if (outcome == CLUB_NET_REFUSED || outcome == CLUB_NET_UNAUTHORIZED || outcome == CLUB_NET_BAD_ANSWER) {
        reply->http = 200;
        reply->done.answer = outcome == CLUB_NET_REFUSED ? ICASH_ANSWER_API_ERROR : ICASH_ANSWER_MALFORMED;
    }
    if (outcome == CLUB_NET_REFUSED && (op == ICASH_OP_ADD || op == ICASH_OP_UPDATE)) refuse_change(arg, reply);
}

static bool lose_session(reply_t *reply) {
    if (!shub_pos.expire_session) return false;
    shub_pos.expire_session = false;
    shub_pos.logged_in = false;
    reply->outcome = CLUB_NET_REFUSED;
    reply->done.answer = ICASH_ANSWER_SESSION_LOST;
    return true;
}

static void exchange(const club_net_wanted_t *wanted, const icash_arg_t *arg, int64_t now, reply_t *reply) {
    record(wanted->op, false, now, arg);
    if (lose_session(reply)) return;
    if (shub_pos.fail_times > 0 && (shub_pos.fail_op == 0 || shub_pos.fail_op == wanted->op)) {
        fail(wanted->op, arg, reply);
        return;
    }
    answer(wanted->op, arg, now, reply);
}

void shub_serve(const club_net_wanted_t *wanted, int64_t now_utc) {
    reply_t reply;
    icash_arg_t arg;
    memset(&reply, 0, sizeof reply);
    memcpy(&arg, wanted->arg, sizeof arg);
    reply.http = 200;
    if (shub_pos.not_configured) {
        reply.outcome = CLUB_NET_REFUSED;
        reply.http = 0;
        shub_pos.n_refused_builds++;
    } else if (!shub_pos.logged_in) {
        record(wanted->op, true, now_utc, &arg);
        shub_pos.logged_in = true;
        reply.done.answer = ICASH_ANSWER_LOGGED_IN;
    } else {
        exchange(wanted, &arg, now_utc, &reply);
    }
    send_done(wanted, &reply, now_utc);
}

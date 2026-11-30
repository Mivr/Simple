#include "systems/club/icash/icashsync/tests/syncfx.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

sfx_world_t sfx_world;
sfx_emitted_t sfx_out;
icash_slice_t sfx_copy;

static const ev_type_t *row_in(const ev_type_t *table, size_t n, uint16_t id) {
    size_t index;
    for (index = 0; index < n; index++) {
        if (table[index].id == id) return &table[index];
    }
    return NULL;
}

static const ev_type_t *row(uint16_t id) {
    if (icash_type(id) != NULL) return icash_type(id);
    if (pos_type(id) != NULL) return pos_type(id);
    if (row_in(club_root_types, club_root_n_types, id) != NULL) return row_in(club_root_types, club_root_n_types, id);
    if (row_in(sales_types, sales_n_types, id) != NULL) return row_in(sales_types, sales_n_types, id);
    return row_in(cal_types, cal_n_types, id);
}

static ev_t make(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, row(type), payload, bytes)) event.h.type = 0;
    return event;
}

void sfx_reset(void) {
    memset(&sfx_world, 0, sizeof sfx_world);
}

uint8_t sfx_react(const ev_t *input) {
    const void *slices[4] = {&sfx_world.sync, &sfx_world.pos, &sfx_world.sales, &sfx_world.cal};
    rx_emit_t out;
    memset(&sfx_out, 0, sizeof sfx_out);
    out.ev = sfx_out.ev;
    out.n = 0;
    out.cap = ICASH_MAX_EMIT;
    icash_react(slices, input, &out);
    sfx_out.n = out.n;
    return out.n;
}

uint8_t sfx_step(const ev_t *input) {
    uint8_t index, n = sfx_react(input);
    for (index = 0; index < n && index < ICASH_MAX_EMIT; index++) icash_fold(&sfx_world.sync, &sfx_out.ev[index]);
    return n;
}

void sfx_fold(const ev_t *event) {
    icash_fold(&sfx_world.sync, event);
}

bool sfx_twice_is_once(const ev_t *event) {
    sfx_fold(event);
    sfx_copy = sfx_world.sync;
    sfx_fold(event);
    return memcmp(&sfx_copy, &sfx_world.sync, sizeof sfx_copy) == 0;
}

bool sfx_emitted_types(const uint16_t *types, size_t n) {
    size_t index;
    if (sfx_out.n != n) return false;
    for (index = 0; index < n; index++) {
        if (sfx_out.ev[index].h.type != types[index]) return false;
    }
    return true;
}

const ev_t *sfx_find(uint16_t type) {
    uint8_t index;
    for (index = 0; index < sfx_out.n && index < ICASH_MAX_EMIT; index++) {
        if (sfx_out.ev[index].h.type == type) return &sfx_out.ev[index];
    }
    return NULL;
}

ev_t sfx_tick(int64_t now_utc) {
    club_tick_t tick = {now_utc, 0};
    return make(CLUB_TICK, &tick, sizeof tick);
}

ev_t sfx_sync_now(uint8_t adapter) {
    club_sync_now_t now;
    memset(&now, 0, sizeof now);
    now.adapter = adapter;
    return make(CLUB_SYNC_NOW, &now, sizeof now);
}

ev_t sfx_net_done(uint32_t call, uint16_t op, uint8_t outcome, uint16_t http, const icash_done_t *done, int64_t now) {
    club_net_done_t net;
    memset(&net, 0, sizeof net);
    net.call = call;
    net.op = op;
    net.adapter = CLUB_ADAPTER_ICASH;
    net.outcome = outcome;
    net.http_status = http;
    net.now_utc = now;
    if (done != NULL) memcpy(net.arg, done, sizeof net.arg);
    return make(CLUB_NET_DONE, &net, sizeof net);
}

ev_t sfx_limited_done(uint32_t call, uint16_t op, uint16_t retry_after_s, int64_t now) {
    icash_done_t done = sfx_done(ICASH_ANSWER_HTTP_ERROR, 0, 0);
    ev_t event = sfx_net_done(call, op, CLUB_NET_LIMITED, 429, &done, now);
    club_net_done_t net;
    memcpy(&net, event.p.b, sizeof net);
    net.retry_after_s = retry_after_s;
    return make(CLUB_NET_DONE, &net, sizeof net);
}

ev_t sfx_listed(uint8_t pass, const uint32_t *ids, uint8_t n, uint32_t prev_id, uint8_t flags) {
    icash_listed_t listed;
    memset(&listed, 0, sizeof listed);
    listed.pass = pass;
    listed.n = n;
    listed.prev_id = prev_id;
    listed.flags = flags;
    if (ids != NULL && n <= ICASH_LISTED_IDS) memcpy(listed.ids, ids, n * sizeof ids[0]);
    return make(ICASH_LISTED, &listed, sizeof listed);
}

ev_t sfx_started(uint32_t call, uint16_t op, const icash_arg_t *arg) {
    icash_started_t started;
    memset(&started, 0, sizeof started);
    started.call = call;
    started.op = op;
    started.arg = *arg;
    return make(ICASH_STARTED, &started, sizeof started);
}

ev_t sfx_ended(uint32_t call, uint8_t note, uint8_t outcome, const icash_done_t *done, int64_t now) {
    icash_ended_t ended;
    memset(&ended, 0, sizeof ended);
    ended.call = call;
    ended.op = sfx_world.sync.op;
    ended.note = note;
    ended.outcome = outcome;
    ended.now_utc = now;
    if (done != NULL) ended.done = *done;
    return make(ICASH_ENDED, &ended, sizeof ended);
}

ev_t sfx_ended_limited(uint32_t call, uint16_t retry_after_s, int64_t now) {
    icash_ended_t ended;
    ev_t event = sfx_ended(call, ICASH_NOTE_NONE, CLUB_NET_LIMITED, NULL, now);
    memcpy(&ended, event.p.b, sizeof ended);
    ended.http_status = 429;
    ended.retry_after_s = retry_after_s;
    return make(ICASH_ENDED, &ended, sizeof ended);
}

ev_t sfx_queued(uint8_t pass, const uint32_t *ids, uint8_t n, uint8_t overflow) {
    icash_queued_t queued;
    memset(&queued, 0, sizeof queued);
    queued.pass = pass;
    queued.n = n;
    queued.overflow = overflow;
    if (ids != NULL && n <= ICASH_LISTED_IDS) memcpy(queued.ids, ids, n * sizeof ids[0]);
    return make(ICASH_QUEUED, &queued, sizeof queued);
}

ev_t sfx_counts(uint32_t waiting, uint32_t failed) {
    icash_counts_t counts = {waiting, failed};
    return make(ICASH_COUNTS, &counts, sizeof counts);
}

ev_t sfx_sync_requested(void) {
    icash_sync_requested_t requested;
    memset(&requested, 0, sizeof requested);
    return make(ICASH_SYNC_REQUESTED, &requested, sizeof requested);
}

ev_t sfx_rejected(void) {
    icash_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.command = ICASH_LISTED;
    rejected.reason = ICASH_REJECT_BAD_COMMAND;
    return make(ICASH_REJECTED, &rejected, sizeof rejected);
}

icash_done_t sfx_done(uint8_t answer, uint8_t flags, uint32_t rows) {
    icash_done_t done;
    memset(&done, 0, sizeof done);
    done.answer = answer;
    done.flags = flags;
    done.rows = rows;
    return done;
}

icash_arg_t sfx_arg(int64_t now_utc, uint32_t offset) {
    icash_arg_t arg;
    memset(&arg, 0, sizeof arg);
    arg.now_utc = now_utc;
    arg.offset = offset;
    return arg;
}

void sfx_in_flight(uint16_t op, const icash_arg_t *arg) {
    ev_t started = sfx_started(sfx_world.sync.call + 1u, op, arg);
    sfx_fold(&started);
}

void sfx_finish(icash_done_t done, uint8_t outcome, int64_t now) {
    ev_t ended = sfx_ended(sfx_world.sync.call, ICASH_NOTE_NONE, outcome, &done, now);
    sfx_fold(&ended);
}

void sfx_quiet(int64_t now_utc) {
    icash_slice_t *s = &sfx_world.sync;
    s->started_utc = now_utc - 1;
    s->pull_started_utc = now_utc - 1;
    s->pull_done_utc = now_utc - 1;
    s->pass_started_utc = now_utc - 1;
    s->deleted_started_utc = now_utc - 1;
    s->open_started_utc = now_utc - 1;
}

static void fold_pos(uint16_t type, const void *payload, size_t bytes) {
    ev_t event = make(type, payload, bytes);
    pos_fold(&sfx_world.pos, &event);
}

void sfx_pos_item(uint32_t key, uint32_t pos_id) {
    pos_item_set_t item;
    memset(&item, 0, sizeof item);
    item.key = key;
    item.pos_id = pos_id;
    item.price_cents = 450;
    item.tax_group = 2;
    item.unit = 1;
    memcpy(item.inv, "INV-0001", 8);
    fold_pos(POS_ITEM_SET, &item, sizeof item);
}

void sfx_pos_change(uint32_t change, uint32_t rev, uint32_t key, uint8_t kind) {
    pos_change_set_t set;
    memset(&set, 0, sizeof set);
    set.change = change;
    set.rev = rev;
    set.key = key;
    set.price_cents = 650;
    set.tax_group = 2;
    set.unit = 1;
    set.kind = kind;
    set.mask = kind == POS_CHANGE_ADD ? (uint8_t)POS_FIELDS_ALL : (uint8_t)POS_FIELD_PRICE;
    fold_pos(POS_CHANGE_SET, &set, sizeof set);
}

void sfx_pos_add_into(uint32_t change, uint32_t key, uint32_t group) {
    pos_change_set_t set;
    memset(&set, 0, sizeof set);
    set.change = change;
    set.rev = 1;
    set.key = key;
    set.price_cents = 650;
    set.group = group;
    set.tax_group = 2;
    set.unit = 1;
    set.kind = POS_CHANGE_ADD;
    set.mask = (uint8_t)POS_FIELDS_ALL;
    fold_pos(POS_CHANGE_SET, &set, sizeof set);
}

void sfx_pos_change_done(uint32_t change, uint32_t key, uint32_t pos_id) {
    pos_change_applied_t applied;
    pos_change_info_t info;
    memset(&applied, 0, sizeof applied);
    applied.change = change;
    applied.rev = pos_change_get(&sfx_world.pos, change, &info) ? info.rev : 0;
    applied.key = key;
    applied.pos_id = pos_id;
    applied.outcome = POS_APPLIED_DONE;
    fold_pos(POS_CHANGE_APPLIED, &applied, sizeof applied);
}

void sfx_pos_change_failed(uint32_t change) {
    pos_failure_t failure;
    pos_change_info_t info;
    memset(&failure, 0, sizeof failure);
    failure.change = change;
    failure.rev = pos_change_get(&sfx_world.pos, change, &info) ? info.rev : 0;
    memcpy(failure.reason, "refused by the till", 19);
    fold_pos(POS_CHANGE_FAILED, &failure, sizeof failure);
}

static void copy_name(char *dst, const char *name) {
    size_t len = strlen(name);
    memcpy(dst, name, len < POS_NAME_BYTES ? len : POS_NAME_BYTES);
}

void sfx_pos_category(uint32_t group, const char *name, uint8_t flags) {
    pos_group_t named;
    pos_category_set_t set;
    memset(&named, 0, sizeof named);
    memset(&set, 0, sizeof set);
    named.group = group;
    copy_name(named.name, name);
    set.group = group;
    set.flags = flags;
    fold_pos(POS_GROUP_SET, &named, sizeof named);
    fold_pos(POS_CATEGORY_SET, &set, sizeof set);
}

static void category_change(uint32_t change, uint32_t rev, uint32_t group, uint8_t kind, const char *name) {
    pos_category_change_set_t set;
    memset(&set, 0, sizeof set);
    set.change = change;
    set.rev = rev;
    set.group = group;
    set.kind = kind;
    set.mask = POS_CATEGORY_FIELD_NAME;
    copy_name(set.name, name);
    fold_pos(POS_CATEGORY_CHANGE_SET, &set, sizeof set);
}

void sfx_pos_category_add(uint32_t change, uint32_t rev, uint32_t key, const char *name) {
    category_change(change, rev, POS_GROUP_LOCAL + key, POS_CHANGE_ADD, name);
}

void sfx_pos_category_update(uint32_t change, uint32_t rev, uint32_t group, const char *name) {
    category_change(change, rev, group, POS_CHANGE_UPDATE, name);
}

void sfx_pos_category_failed(uint32_t change, uint32_t rev) {
    pos_failure_t failure;
    memset(&failure, 0, sizeof failure);
    failure.change = change;
    failure.rev = rev;
    memcpy(failure.reason, "refused by the till", 19);
    fold_pos(POS_CATEGORY_FAILED, &failure, sizeof failure);
}

void sfx_sales_receipt(uint32_t receipt, uint8_t status, int64_t complete_utc) {
    sales_receipt_t set;
    ev_t event;
    memset(&set, 0, sizeof set);
    set.receipt = receipt;
    set.night = eutime_night(complete_utc != 0 ? complete_utc : SFX_EVENING, CLUB_UTC_OFFSET_S);
    set.complete_utc = status == SALES_STATUS_COMPLETE ? complete_utc : 0;
    set.card_cents = status == SALES_STATUS_VOID ? 0 : 1200;
    set.reg = SALES_REG_BAR;
    set.status = status;
    set.kind = SALES_KIND_SALE;
    event = make(SALES_RECEIPT_SET, &set, sizeof set);
    sales_fold(&sfx_world.sales, &event);
}

void sfx_sales_taken(int64_t up_to_utc) {
    sales_taken_up_to_t taken = {up_to_utc};
    ev_t event = make(SALES_TAKEN_UP_TO, &taken, sizeof taken);
    sales_fold(&sfx_world.sales, &event);
}

void sfx_cal_event(uint8_t tag, int64_t start_utc, int64_t end_utc, uint8_t status, uint8_t brand) {
    cal_event_core_t core;
    ev_t event;
    memset(&core, 0, sizeof core);
    core.id[0] = 0x5A;
    core.id[15] = tag;
    core.start_utc = start_utc;
    core.end_utc = end_utc;
    core.status = status;
    core.brand = brand;
    event = make(CAL_EVENT_SET, &core, sizeof core);
    cal_fold(&sfx_world.cal, &event);
}

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { PRICE_CENTS = 650, TAX_GROUP = 2, UNIT = 1, CARD_CENTS = 1200, UTC_OFFSET_S = 7200, EVENT_MARK = 0x5A };

static bool folded(uint16_t kind, const void *bytes, uint32_t length) {
    return bench_fold(kind, bytes, length, false) == EVTEST_OK;
}

static void copy_text(char *place, size_t cap, const char *text) {
    size_t length = strlen(text);
    memset(place, 0, cap);
    memcpy(place, text, length < cap ? length : cap);
}

static uint32_t rev_of(uint32_t change) {
    outside_money_change_info info;
    return outside_money_change_get(bench_money(), change, &info) ? info.rev : 0u;
}

bool bench_pos_group(uint32_t group, const char *name, uint8_t flags) {
    pos_group named;
    pos_category_set set;
    memset(&named, 0, sizeof named);
    memset(&set, 0, sizeof set);
    named.group = group;
    copy_text(named.name, sizeof named.name, name);
    set.group = group;
    set.flags = flags;
    return folded(OUTSIDE_FOREIGN_POS_GROUP_SET, &named, sizeof named) &&
           folded(OUTSIDE_FOREIGN_POS_CATEGORY_SET, &set, sizeof set);
}

bool bench_pos_item(uint32_t key, uint32_t pos_id) {
    pos_item_set item;
    memset(&item, 0, sizeof item);
    item.key = key;
    item.pos_id = pos_id;
    item.price_cents = PRICE_CENTS;
    item.tax_group = TAX_GROUP;
    item.unit = UNIT;
    copy_text(item.inv, sizeof item.inv, "INV-7301");
    return folded(OUTSIDE_FOREIGN_POS_ITEM_SET, &item, sizeof item);
}

static pos_change_set change_of(uint32_t change, uint32_t rev, uint32_t key, uint8_t kind) {
    pos_change_set set;
    memset(&set, 0, sizeof set);
    set.change = change;
    set.rev = rev;
    set.key = key;
    set.price_cents = PRICE_CENTS;
    set.tax_group = TAX_GROUP;
    set.unit = UNIT;
    set.kind = kind;
    set.mask = kind == POS_CHANGE_ADD ? (uint8_t)POS_FIELDS_ALL : (uint8_t)POS_FIELD_PRICE;
    return set;
}

bool bench_pos_change(uint32_t change, uint32_t rev, uint32_t key, uint8_t kind) {
    pos_change_set set = change_of(change, rev, key, kind);
    return folded(OUTSIDE_FOREIGN_POS_CHANGE_SET, &set, sizeof set);
}

evtest_rc bench_pos_change_step(uint32_t change, uint32_t rev, uint32_t key, uint8_t kind) {
    pos_change_set set = change_of(change, rev, key, kind);
    return icash_sync_bench_step(OUTSIDE_FOREIGN_POS_CHANGE_SET, &set, sizeof set, false);
}

bool bench_pos_add_into(uint32_t change, uint32_t key, uint32_t group) {
    pos_change_set set = change_of(change, 1, key, POS_CHANGE_ADD);
    set.group = group;
    return folded(OUTSIDE_FOREIGN_POS_CHANGE_SET, &set, sizeof set);
}

bool bench_pos_change_done(uint32_t change, uint32_t key, uint32_t pos_id) {
    pos_change_applied applied;
    memset(&applied, 0, sizeof applied);
    applied.change = change;
    applied.rev = rev_of(change);
    applied.key = key;
    applied.pos_id = pos_id;
    applied.outcome = POS_APPLIED_DONE;
    return folded(OUTSIDE_FOREIGN_POS_CHANGE_APPLIED, &applied, sizeof applied);
}

bool bench_pos_change_failed(uint32_t change) {
    pos_failure failure;
    memset(&failure, 0, sizeof failure);
    failure.change = change;
    failure.rev = rev_of(change);
    copy_text(failure.reason, sizeof failure.reason, "refused by the till");
    return folded(OUTSIDE_FOREIGN_POS_CHANGE_FAILED, &failure, sizeof failure);
}

static bool category_change(const pos_category_change_set *base, const char *name) {
    pos_category_change_set set = *base;
    set.mask = POS_CATEGORY_FIELD_NAME;
    copy_text(set.name, sizeof set.name, name);
    return folded(OUTSIDE_FOREIGN_POS_CATEGORY_CHANGE_SET, &set, sizeof set);
}

bool bench_pos_category_add(uint32_t change, uint32_t rev, uint32_t key, const char *name) {
    pos_category_change_set set = {.change = change, .rev = rev, .group = POS_GROUP_LOCAL + key, .kind = POS_CHANGE_ADD};
    return category_change(&set, name);
}

bool bench_pos_category_update(uint32_t change, uint32_t rev, uint32_t group, const char *name) {
    pos_category_change_set set = {.change = change, .rev = rev, .group = group, .kind = POS_CHANGE_UPDATE};
    return category_change(&set, name);
}

bool bench_pos_category_failed(uint32_t change, uint32_t rev) {
    pos_failure failure;
    memset(&failure, 0, sizeof failure);
    failure.change = change;
    failure.rev = rev;
    copy_text(failure.reason, sizeof failure.reason, "refused by the till");
    return folded(OUTSIDE_FOREIGN_POS_CATEGORY_FAILED, &failure, sizeof failure);
}

bool bench_pos_category_done(uint32_t change, uint32_t group, uint32_t pos_group) {
    pos_category_applied applied;
    memset(&applied, 0, sizeof applied);
    applied.change = change;
    applied.rev = 1;
    applied.group = group;
    applied.pos_group = pos_group;
    applied.outcome = POS_APPLIED_DONE;
    return folded(OUTSIDE_FOREIGN_POS_CATEGORY_APPLIED, &applied, sizeof applied);
}

bool bench_sales_receipt(uint32_t receipt, uint8_t status, int64_t complete_utc) {
    money_sales_receipt set;
    memset(&set, 0, sizeof set);
    set.receipt = receipt;
    set.night = eutime_night(complete_utc != 0 ? complete_utc : BENCH_EVENING, UTC_OFFSET_S);
    set.complete_utc = status == MONEY_RECEIPT_COMPLETE ? complete_utc : 0;
    set.card_cents = status == MONEY_RECEIPT_VOID ? 0 : CARD_CENTS;
    set.reg = MONEY_REG_BAR;
    set.status = status;
    set.kind = MONEY_RECEIPT_SALE;
    return folded(OUTSIDE_FOREIGN_MONEY_SALES_RECEIPT_SET, &set, sizeof set);
}

bool bench_sales_taken(int64_t up_to_utc) {
    money_sales_mark mark = {.up_to_utc = up_to_utc};
    return folded(OUTSIDE_FOREIGN_MONEY_SALES_TAKEN_UP_TO, &mark, sizeof mark);
}

calendar_event_set bench_cal_core(uint8_t tag, int64_t start_utc, int64_t end_utc, uint8_t status) {
    calendar_event_set core;
    memset(&core, 0, sizeof core);
    core.event_id[0] = EVENT_MARK;
    core.event_id[CALENDAR_ID_BYTES - 1] = tag;
    core.start_utc = start_utc;
    core.end_utc = end_utc;
    core.status = status;
    core.brand = 1;
    return core;
}

bool bench_cal_set(const calendar_event_set *core) {
    return folded(OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, core, sizeof *core);
}

bool icash_sync_bench_cal_event(uint8_t tag, int64_t start_utc, int64_t end_utc, uint8_t status) {
    calendar_event_set core = bench_cal_core(tag, start_utc, end_utc, status);
    return bench_cal_set(&core);
}

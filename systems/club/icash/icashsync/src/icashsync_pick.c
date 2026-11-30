#include <string.h>

#include "systems/club/icash/icashsync/src/icashsync_internal.h"

static bool may_start(const icash_slice_t *s, int64_t now) {
    if (now <= 0 || s->op != ICASH_OP_NONE) return false;
    if (now <= s->started_utc && now >= s->started_utc - ICASH_CLOCK_BACK_S) return false;
    if (now < s->retry_at_utc) return false;
    return !(s->not_configured != 0 && now < s->config_retry_utc);
}

static bool items(icash_started_t *p, uint32_t offset, uint32_t prev, uint32_t count, uint8_t flags) {
    p->op = ICASH_OP_ITEMS;
    p->arg.offset = offset;
    p->arg.prev_id = prev;
    p->arg.count = count;
    p->arg.flags = flags;
    return true;
}

static uint8_t sort_flags(const icash_slice_t *s, bool unsorted) {
    return (uint8_t)((s->sort_off != 0 ? ICASH_ARG_SORT_OFF : 0) | (unsorted ? ICASH_ARG_UNSORTED : 0));
}

static bool items_next_page(const icash_slice_t *s, icash_started_t *p) {
    return items(p, s->pull_offset, s->pull_prev, s->pull_count, sort_flags(s, s->pull_unsorted != 0));
}

static bool groups(icash_started_t *p, uint32_t offset, uint32_t prev, uint32_t count, bool unsorted) {
    p->op = ICASH_OP_GROUPS;
    p->arg.offset = offset;
    p->arg.prev_id = prev;
    p->arg.count = count;
    p->arg.flags = unsorted ? (uint8_t)ICASH_ARG_UNSORTED : 0;
    return true;
}

static bool pull_next_page(const icash_slice_t *s, icash_started_t *p) {
    if (s->pull_phase == ICASH_PHASE_GROUPS) {
        return groups(p, s->pull_offset, s->pull_prev, s->pull_count, s->pull_unsorted != 0);
    }
    return items_next_page(s, p);
}

static bool pull_first_page(icash_started_t *p) {
    return groups(p, 0, 0, 0, false);
}

static bool completed(const icash_slice_t *s, icash_started_t *p, int64_t from_utc, uint32_t offset) {
    p->op = ICASH_OP_COMPLETED;
    p->arg.from_utc = from_utc;
    p->arg.offset = offset;
    p->arg.mark_utc = offset == 0 && s->queue_len == 0 ? s->mark_utc : 0;
    return true;
}

static bool deleted(icash_started_t *p, int64_t from_utc, uint32_t offset) {
    p->op = ICASH_OP_DELETED;
    p->arg.from_utc = from_utc;
    p->arg.offset = offset;
    return true;
}

static bool open_list(icash_started_t *p, uint32_t offset, uint32_t prev, bool unsorted) {
    p->op = ICASH_OP_OPEN;
    p->arg.offset = offset;
    p->arg.prev_id = prev;
    p->arg.flags = unsorted ? (uint8_t)ICASH_ARG_UNSORTED : 0;
    return true;
}

static bool push(const icash_slice_t *s, const pos_slice_t *catalog, icash_started_t *p) {
    pos_change_info_t change;
    uint32_t waiting = pos_next_waiting(catalog, 0);
    if (waiting == 0 || !pos_change_get(catalog, waiting, &change)) return false;
    if (s->pull_before_push != 0 || s->pull_done_utc == 0) return pull_first_page(p);
    p->op = change.pos_id == 0 ? ICASH_OP_ADD : ICASH_OP_UPDATE;
    p->arg.id = waiting;
    p->arg.rev = change.rev;
    return true;
}

static bool push_category(const icash_slice_t *s, const pos_slice_t *catalog, icash_started_t *p) {
    pos_category_push_t push;
    uint32_t waiting;
    if (s->groups_listed == 0 || s->groups_before_push != 0) return false;
    waiting = pos_category_next_waiting(catalog, 0);
    if (waiting == 0 || !pos_category_push(catalog, waiting, &push)) return false;
    p->op = push.kind == POS_CHANGE_ADD ? ICASH_OP_GROUP_ADD : ICASH_OP_GROUP_UPDATE;
    p->arg.id = waiting;
    p->arg.rev = push.rev;
    p->arg.group = push.kind == POS_CHANGE_ADD ? 0 : push.group;
    return true;
}

static bool detail_due(const icash_slice_t *s, int64_t now) {
    if (s->queue_len == 0 || now < s->detail_pause_utc) return false;
    return s->detail_calls < ICASH_DETAIL_BUDGET || now >= s->detail_window_utc + ICASH_DETAIL_WINDOW_S;
}

static bool page_waits_for_details(const icash_slice_t *s, int64_t now) {
    return s->queue_len + (uint32_t)ICASH_PAGE_ROWS > (uint32_t)ICASH_QUEUE_CAP && detail_due(s, now);
}

static bool pick_running(const icash_slice_t *s, const pos_slice_t *catalog, int64_t now, icash_started_t *p) {
    if (s->pull_active != 0) return pull_next_page(s, p);
    if (catalog != NULL && push_category(s, catalog, p)) return true;
    if (catalog != NULL && push(s, catalog, p)) return true;
    if (s->pass_active != 0 && !page_waits_for_details(s, now)) {
        return completed(s, p, s->pass_from_utc, s->pass_offset);
    }
    if (s->pass_active != 0) return false;
    if (s->deleted_active != 0) return deleted(p, s->deleted_from_utc, s->deleted_offset);
    if (s->open_active != 0) return open_list(p, s->open_offset, s->open_prev, s->open_unsorted != 0);
    return false;
}

static int64_t pass_from(const sales_slice_t *sales) {
    int64_t taken = sales_taken_up_to(sales);
    if (taken <= 0) return 0;
    return taken - ICASH_OVERLAP_S > 1 ? taken - ICASH_OVERLAP_S : 1;
}

static int64_t receipts_period(const icash_slice_t *s, const cal_slice_t *cal, int64_t now) {
    return icash_running(s, cal, now) ? ICASH_RECEIPTS_RUNNING_S : ICASH_RECEIPTS_IDLE_S;
}

static bool pick_due(const icash_slice_t *s, const sales_slice_t *sales, const cal_slice_t *cal, int64_t now,
                     icash_started_t *p) {
    if (detail_due(s, now)) {
        p->op = ICASH_OP_RECEIPT;
        p->arg.id = icash_queue_head(s);
        return true;
    }
    if (s->pull_wanted != 0 || now >= s->pull_started_utc + ICASH_CATALOG_S) return pull_first_page(p);
    if (s->pass_wanted != 0 || now >= s->pass_started_utc + receipts_period(s, cal, now)) {
        return completed(s, p, pass_from(sales), 0);
    }
    if (s->deleted_wanted != 0 || now >= s->deleted_started_utc + ICASH_SIDE_PASS_S) {
        return deleted(p, now - ICASH_DELETED_WINDOW_S, 0);
    }
    if (s->open_wanted != 0 || now >= s->open_started_utc + ICASH_SIDE_PASS_S) return open_list(p, 0, 0, false);
    return false;
}

bool icash_pick(const icash_slice_t *sync, const pos_slice_t *catalog, const sales_slice_t *sales,
                const cal_slice_t *cal, int64_t now_utc, icash_started_t *out) {
    icash_started_t pick;
    if (sync == NULL || out == NULL || !may_start(sync, now_utc)) return false;
    memset(&pick, 0, sizeof pick);
    pick.call = sync->call + 1u;
    pick.arg.now_utc = now_utc;
    if (!pick_running(sync, catalog, now_utc, &pick) && !pick_due(sync, sales, cal, now_utc, &pick)) return false;
    *out = pick;
    return true;
}

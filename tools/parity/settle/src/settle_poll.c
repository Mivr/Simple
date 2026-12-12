#include "tools/parity/settle/settle.h"
#include "tools/parity/settle/src/settle_internal.h"

enum { SERVICE_WORD = 1, OPERATION_WORD = 2, VERB_WORD = 4, PLANS = 2, POLLS_AT_LEAST = 2 };

static const uint32_t no_match = UINT32_MAX;

typedef struct plan {
    uint32_t skip_old;
    uint32_t skip_new;
    uint32_t length;
    int32_t sign;
    bool extra_new;
    uint32_t extra_rank;
} plan;

typedef struct series_walk {
    settle_poll *poll;
    core_str_t service;
    int64_t offset_us;
    bool shifted;
} series_walk;

static bool word_at(core_str_t line, uint32_t index, core_str_t *word) {
    core_str_t rest = line;
    core_str_t tail = {NULL, 0};
    *word = (core_str_t){NULL, 0};
    for (uint32_t count = 0; count <= index; count++) {
        if (!core_str_split_once(rest, core_str_from_cstr(" "), word, &tail)) {
            *word = rest;
            tail = (core_str_t){NULL, 0};
        }
        rest = tail;
    }
    return word->len > 0;
}

bool settle_exchange_of(core_str_t text, settle_exchange *item) {
    core_str_t head;
    core_str_t operation;
    core_str_t verb;
    if (!word_at(text, 0, &head) || !core_str_eq(head, core_str_from_cstr("exchange"))) return false;
    if (!word_at(text, SERVICE_WORD, &item->service) || !word_at(text, OPERATION_WORD, &operation)) return false;
    if (!word_at(text, VERB_WORD, &verb)) return false;
    item->call = (core_str_t){item->service.ptr, (size_t)(operation.ptr - item->service.ptr) + operation.len};
    item->text = text;
    item->read = core_str_eq(verb, core_str_from_cstr("GET"));
    return true;
}

static bool collect_one(settle_exchange *items, uint32_t *count, bool present, core_str_t text) {
    if (!present) return true;
    if (!settle_exchange_of(text, &items[*count])) return false;
    *count += 1u;
    return true;
}

static bool collect(settle_poll *poll, uint32_t first, uint32_t count) {
    poll->olds = 0;
    poll->news = 0;
    for (uint32_t index = first; index < first + count && index < SETTLE_PAIRS; index++) {
        const settle_pair *pair = &poll->pair[index];
        if (!collect_one(poll->old_item, &poll->olds, pair->has_old, pair->old_text)) return false;
        if (!collect_one(poll->new_item, &poll->news, pair->has_new, pair->new_text)) return false;
    }
    return true;
}

static bool add_service(settle_poll *poll, core_str_t service) {
    for (uint32_t index = 0; index < poll->services; index++) {
        if (core_str_eq(poll->offset[index].service, service)) return true;
    }
    if (poll->services >= SETTLE_SERVICES) return false;
    poll->offset[poll->services] = (settle_offset_of){service, 0};
    poll->services++;
    return true;
}

static bool gather_services(settle_poll *poll) {
    poll->services = 0;
    for (uint32_t index = 0; index < poll->olds; index++) {
        if (!add_service(poll, poll->old_item[index].service)) return false;
    }
    for (uint32_t index = 0; index < poll->news; index++) {
        if (!add_service(poll, poll->new_item[index].service)) return false;
    }
    return true;
}

static uint32_t count_of(const settle_exchange *items, uint32_t count, core_str_t service) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) found += core_str_eq(items[index].service, service) ? 1u : 0u;
    return found;
}

static uint32_t nth_of(const settle_exchange *items, uint32_t count, core_str_t service, uint32_t rank) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (!core_str_eq(items[index].service, service)) continue;
        if (seen == rank) return index;
        seen++;
    }
    return no_match;
}

static uint32_t plans_of(uint32_t olds, uint32_t news, plan *plans) {
    if (olds == news) {
        plans[0] = (plan){0, 0, olds, 0, false, 0};
        return 1u;
    }
    if (news == olds + 1u) {
        plans[0] = (plan){0, 1u, olds, 1, true, 0};
        plans[1] = (plan){0, 0, olds, -1, true, news - 1u};
        return PLANS;
    }
    if (olds != news + 1u) return 0;
    plans[0] = (plan){1u, 0, news, -1, false, 0};
    plans[1] = (plan){0, 0, news, 1, false, olds - 1u};
    return PLANS;
}

static bool pair_fits(series_walk *walk, uint32_t old_index, uint32_t new_index) {
    const settle_poll *poll = walk->poll;
    int64_t delta_us = 0;
    settle_shift shift;
    if (old_index == no_match || new_index == no_match) return false;
    if (!core_str_eq(poll->old_item[old_index].call, poll->new_item[new_index].call)) return false;
    shift = settle_offset(poll->old_item[old_index].text, poll->new_item[new_index].text, &delta_us);
    if (shift != SETTLE_SHIFTED) return shift == SETTLE_SAME;
    if (walk->shifted && walk->offset_us != delta_us) return false;
    walk->offset_us = delta_us;
    walk->shifted = true;
    return true;
}

static bool polled_again(const settle_exchange *items, uint32_t count, core_str_t service, uint32_t rank) {
    uint32_t extra = nth_of(items, count, service, rank);
    uint32_t same = 0;
    if (extra == no_match) return false;
    for (uint32_t index = 0; index < count; index++) same += core_str_eq(items[index].call, items[extra].call) ? 1u : 0u;
    return same >= POLLS_AT_LEAST;
}

static bool edge_fits(const series_walk *walk, const plan *chosen) {
    const settle_poll *poll = walk->poll;
    if (chosen->sign == 0) return true;
    if (walk->offset_us == 0 || (walk->offset_us > 0) != (chosen->sign > 0)) return false;
    if (chosen->extra_new) return polled_again(poll->new_item, poll->news, walk->service, chosen->extra_rank);
    return polled_again(poll->old_item, poll->olds, walk->service, chosen->extra_rank);
}

static void clear_service(settle_poll *poll, core_str_t service) {
    for (uint32_t index = 0; index < poll->olds; index++) {
        if (core_str_eq(poll->old_item[index].service, service)) poll->matched[index] = no_match;
    }
}

static bool align(series_walk *walk, const plan *chosen) {
    settle_poll *poll = walk->poll;
    clear_service(poll, walk->service);
    for (uint32_t rank = 0; rank < chosen->length; rank++) {
        uint32_t old_index = nth_of(poll->old_item, poll->olds, walk->service, rank + chosen->skip_old);
        uint32_t new_index = nth_of(poll->new_item, poll->news, walk->service, rank + chosen->skip_new);
        if (!pair_fits(walk, old_index, new_index)) return false;
        poll->matched[old_index] = new_index;
    }
    return edge_fits(walk, chosen);
}

static uint64_t magnitude(int64_t value) {
    return value < 0 ? (uint64_t)(-(value + 1)) + 1u : (uint64_t)value;
}

static uint32_t best_plan(settle_poll *poll, core_str_t service, const plan *plans, uint32_t count) {
    uint32_t best = count;
    uint64_t least = UINT64_MAX;
    for (uint32_t index = 0; index < count; index++) {
        series_walk walk = {poll, service, 0, false};
        if (!align(&walk, &plans[index]) || magnitude(walk.offset_us) >= least) continue;
        least = magnitude(walk.offset_us);
        best = index;
    }
    return best;
}

static bool judge_series(settle_poll *poll, settle_offset_of *series) {
    plan plans[PLANS];
    uint32_t olds = count_of(poll->old_item, poll->olds, series->service);
    uint32_t count = plans_of(olds, count_of(poll->new_item, poll->news, series->service), plans);
    uint32_t best = best_plan(poll, series->service, plans, count);
    series_walk walk = {poll, series->service, 0, false};
    if (best >= count || !align(&walk, &plans[best])) {
        clear_service(poll, series->service);
        return false;
    }
    series->offset_us = walk.offset_us;
    return true;
}

static bool crossed_fits(const settle_poll *poll, uint32_t first, uint32_t second) {
    const settle_exchange *old_first = &poll->old_item[first];
    const settle_exchange *old_second = &poll->old_item[second];
    if (poll->matched[first] == no_match || poll->matched[second] == no_match) return true;
    if (core_str_eq(old_first->service, old_second->service) || poll->matched[first] < poll->matched[second]) return true;
    return old_first->read && old_second->read && poll->new_item[poll->matched[first]].read &&
           poll->new_item[poll->matched[second]].read;
}

static bool order_fits(const settle_poll *poll) {
    for (uint32_t first = 0; first < poll->olds; first++) {
        for (uint32_t second = first + 1u; second < poll->olds; second++) {
            if (!crossed_fits(poll, first, second)) return false;
        }
    }
    return true;
}

bool settle_poll_judge(settle_poll *poll, uint32_t first, uint32_t count) {
    if (poll == NULL || count == 0 || !collect(poll, first, count) || !gather_services(poll)) return false;
    for (uint32_t index = 0; index < poll->olds; index++) poll->matched[index] = no_match;
    for (uint32_t index = 0; index < poll->services; index++) {
        if (!judge_series(poll, &poll->offset[index])) return false;
    }
    return order_fits(poll);
}

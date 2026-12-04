#include <string.h>

#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_part.h"

static void extend(icash_parse_menu_menu *state, const ev_head *head) {
    icash_parse_menu_range *range = &state->current;
    if (head->seq == 0) return;
    if (range->used == 0) {
        memset(range, 0, sizeof *range);
        range->low_seq = head->seq;
        range->high_seq = head->seq;
        range->used = 1;
    }
    if (head->seq < range->low_seq) range->low_seq = head->seq;
    if (head->seq > range->high_seq) range->high_seq = head->seq;
    if (state->walk.open != 0 && range->operation == 0) {
        range->operation = state->walk.operation;
        memcpy(range->arg, state->walk.arg, sizeof range->arg);
    }
}

void icash_parse_menu_menu_on_put_group(icash_parse_menu_menu *state, const ev_head *head, const pos_group *event) {
    (void)event;
    extend(state, head);
}

void icash_parse_menu_menu_on_put_item(icash_parse_menu_menu *state, const ev_head *head, const pos_put_item *event) {
    (void)event;
    extend(state, head);
}

void icash_parse_menu_menu_on_put_item_name(icash_parse_menu_menu *state, const ev_head *head,
                                            const pos_put_name *event) {
    (void)event;
    extend(state, head);
}

void icash_parse_menu_menu_on_pull_complete(icash_parse_menu_menu *state, const ev_head *head,
                                            const pos_pull_complete *event) {
    (void)event;
    extend(state, head);
}

void icash_parse_menu_menu_on_put_category_name(icash_parse_menu_menu *state, const ev_head *head,
                                                const pos_group *event) {
    (void)event;
    extend(state, head);
}

void icash_parse_menu_menu_on_put_category(icash_parse_menu_menu *state, const ev_head *head,
                                           const pos_put_category *event) {
    (void)event;
    extend(state, head);
}

void icash_parse_menu_menu_on_categories_complete(icash_parse_menu_menu *state, const ev_head *head,
                                                  const pos_categories_complete *event) {
    (void)event;
    extend(state, head);
}

static bool holds(const icash_parse_menu_range *range, uint64_t seq) {
    return range->used != 0 && range->low_seq <= seq && seq <= range->high_seq;
}

static const icash_parse_menu_range *range_of(const icash_parse_menu_menu *menu, uint64_t seq) {
    if (holds(&menu->current, seq)) return &menu->current;
    if (holds(&menu->last, seq)) return &menu->last;
    return NULL;
}

void icash_parse_menu_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event,
                                      ev_out *out) {
    const icash_parse_menu_menu *menu = icash_parse_menu_read_menu(view);
    const icash_parse_menu_range *range;
    icash_pull_again again;
    (void)head;
    if (menu == NULL || event->origin_seq == 0u || event->origin_system != ev_view_system(view)) return;
    range = range_of(menu, event->origin_seq);
    if (range == NULL || range->again != 0 || !icash_parse_menu_is_list(range->operation)) return;
    memset(&again, 0, sizeof again);
    again.operation = range->operation;
    memcpy(again.arg, range->arg, sizeof again.arg);
    (void)icash_parse_menu_emit_pull_again(out, &again);
}

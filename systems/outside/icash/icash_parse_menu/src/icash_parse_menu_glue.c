#include <stddef.h>
#include <string.h>

#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_glue.h"

static void icash_parse_menu_thunk_outcall_answered(const ev_view *view, const ev_head *head,
                                                    const unsigned char *payload, ev_out *out) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    icash_parse_menu_on_outcall_answered(view, head, &event, out);
}

static void icash_parse_menu_thunk_clock_tick(const ev_view *view, const ev_head *head,
                                              const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    icash_parse_menu_on_clock_tick(view, head, &event, out);
}

static void icash_parse_menu_thunk_parse_slice(const ev_view *view, const ev_head *head,
                                               const unsigned char *payload, ev_out *out) {
    icash_parse_slice event;
    memcpy(&event, payload, sizeof event);
    icash_parse_menu_on_parse_slice(view, head, &event, out);
}

static void icash_parse_menu_thunk_step_refused(const ev_view *view, const ev_head *head,
                                                const unsigned char *payload, ev_out *out) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    icash_parse_menu_on_step_refused(view, head, &event, out);
}

static void icash_parse_menu_menu_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    icash_parse_menu_menu_on_go(state, head, &event);
}

static void icash_parse_menu_menu_thunk_parse_next(void *state, const ev_head *head, const unsigned char *payload) {
    icash_parse_next event;
    memcpy(&event, payload, sizeof event);
    icash_parse_menu_menu_on_parse_next(state, head, &event);
}

static void icash_parse_menu_menu_thunk_result(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_result event;
    memcpy(&event, payload, sizeof event);
    icash_parse_menu_menu_on_result(state, head, &event);
}

static void icash_parse_menu_menu_thunk_pull_again(void *state, const ev_head *head, const unsigned char *payload) {
    icash_pull_again event;
    memcpy(&event, payload, sizeof event);
    icash_parse_menu_menu_on_pull_again(state, head, &event);
}

static void icash_parse_menu_menu_thunk_put_group(void *state, const ev_head *head, const unsigned char *payload) {
    pos_group event;
    memcpy(&event, payload, sizeof event);
    icash_parse_menu_menu_on_put_group(state, head, &event);
}

static void icash_parse_menu_menu_thunk_put_item(void *state, const ev_head *head, const unsigned char *payload) {
    pos_put_item event;
    memcpy(&event, payload, sizeof event);
    icash_parse_menu_menu_on_put_item(state, head, &event);
}

static void icash_parse_menu_menu_thunk_put_item_name(void *state, const ev_head *head, const unsigned char *payload) {
    pos_put_name event;
    memcpy(&event, payload, sizeof event);
    icash_parse_menu_menu_on_put_item_name(state, head, &event);
}

static void icash_parse_menu_menu_thunk_pull_complete(void *state, const ev_head *head, const unsigned char *payload) {
    pos_pull_complete event;
    memcpy(&event, payload, sizeof event);
    icash_parse_menu_menu_on_pull_complete(state, head, &event);
}

static void icash_parse_menu_menu_thunk_put_category_name(void *state, const ev_head *head,
                                                          const unsigned char *payload) {
    pos_group event;
    memcpy(&event, payload, sizeof event);
    icash_parse_menu_menu_on_put_category_name(state, head, &event);
}

static void icash_parse_menu_menu_thunk_put_category(void *state, const ev_head *head, const unsigned char *payload) {
    pos_put_category event;
    memcpy(&event, payload, sizeof event);
    icash_parse_menu_menu_on_put_category(state, head, &event);
}

static void icash_parse_menu_menu_thunk_categories_complete(void *state, const ev_head *head,
                                                            const unsigned char *payload) {
    pos_categories_complete event;
    memcpy(&event, payload, sizeof event);
    icash_parse_menu_menu_on_categories_complete(state, head, &event);
}

static void icash_parse_menu_menu_thunk_rt_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    icash_parse_menu_menu_on_rt_started(state, head, &event);
}

static void icash_parse_menu_menu_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    icash_parse_menu_menu_on_tick(state, head, &event);
}

static void icash_parse_menu_menu_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    icash_parse_menu_menu_on_wake(state, head, &event);
}

static const ev_emit icash_parse_menu_answered_emits[] = {
    {.kind = OUTSIDE_FOREIGN_POS_PUT_GROUP, .most = ICASH_PARSE_MENU_EMITS_MAX, .entry = &pos_put_group_entry},
    {.kind = OUTSIDE_FOREIGN_POS_PUT_ITEM, .most = ICASH_PARSE_MENU_EMITS_MAX, .entry = &pos_put_item_entry},
    {.kind = OUTSIDE_FOREIGN_POS_PUT_ITEM_NAME, .most = ICASH_PARSE_MENU_EMITS_MAX, .entry = &pos_put_item_name_entry},
    {.kind = OUTSIDE_FOREIGN_POS_PULL_COMPLETE, .most = 1, .entry = &pos_pull_complete_entry},
    {.kind = OUTSIDE_FOREIGN_POS_PUT_CATEGORY_NAME, .most = ICASH_PARSE_MENU_EMITS_MAX, .entry = &pos_put_category_name_entry},
    {.kind = OUTSIDE_FOREIGN_POS_PUT_CATEGORY, .most = ICASH_PARSE_MENU_EMITS_MAX, .entry = &pos_put_category_entry},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORIES_COMPLETE, .most = 1, .entry = &pos_categories_complete_entry},
    {.kind = ICASH_PARSE_NEXT, .most = 1, .entry = &icash_parse_next_entry},
    {.kind = ICASH_REFUSAL_TEXT, .most = 1, .entry = &icash_refusal_text_entry},
    {.kind = ICASH_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
    {.kind = ICASH_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit icash_parse_menu_tick_emits[] = {
    {.kind = ICASH_PARSE_SLICE, .most = 1, .entry = &icash_parse_slice_entry},
    {.kind = ICASH_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit icash_parse_menu_slice_emits[] = {
    {.kind = OUTSIDE_FOREIGN_POS_PUT_GROUP, .most = ICASH_PARSE_MENU_EMITS_MAX, .entry = &pos_put_group_entry},
    {.kind = OUTSIDE_FOREIGN_POS_PUT_ITEM, .most = ICASH_PARSE_MENU_EMITS_MAX, .entry = &pos_put_item_entry},
    {.kind = OUTSIDE_FOREIGN_POS_PUT_ITEM_NAME, .most = ICASH_PARSE_MENU_EMITS_MAX, .entry = &pos_put_item_name_entry},
    {.kind = OUTSIDE_FOREIGN_POS_PULL_COMPLETE, .most = 1, .entry = &pos_pull_complete_entry},
    {.kind = OUTSIDE_FOREIGN_POS_PUT_CATEGORY_NAME, .most = ICASH_PARSE_MENU_EMITS_MAX, .entry = &pos_put_category_name_entry},
    {.kind = OUTSIDE_FOREIGN_POS_PUT_CATEGORY, .most = ICASH_PARSE_MENU_EMITS_MAX, .entry = &pos_put_category_entry},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORIES_COMPLETE, .most = 1, .entry = &pos_categories_complete_entry},
    {.kind = ICASH_PARSE_NEXT, .most = 1, .entry = &icash_parse_next_entry},
    {.kind = ICASH_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
    {.kind = ICASH_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit icash_parse_menu_refused_emits[] = {
    {.kind = ICASH_PULL_AGAIN, .most = 1, .entry = &icash_pull_again_entry},
    {.kind = ICASH_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler icash_parse_menu_handlers[] = {
    {.kind = ICASH_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry, .handle = icash_parse_menu_thunk_outcall_answered,
     .emits = icash_parse_menu_answered_emits, .emit_count = sizeof icash_parse_menu_answered_emits / sizeof icash_parse_menu_answered_emits[0]},
    {.kind = ICASH_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = icash_parse_menu_thunk_clock_tick,
     .emits = icash_parse_menu_tick_emits, .emit_count = sizeof icash_parse_menu_tick_emits / sizeof icash_parse_menu_tick_emits[0]},
    {.kind = ICASH_PARSE_SLICE, .least = sizeof(icash_parse_slice), .entry = &icash_parse_slice_entry, .handle = icash_parse_menu_thunk_parse_slice,
     .emits = icash_parse_menu_slice_emits, .emit_count = sizeof icash_parse_menu_slice_emits / sizeof icash_parse_menu_slice_emits[0]},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry, .handle = icash_parse_menu_thunk_step_refused,
     .emits = icash_parse_menu_refused_emits, .emit_count = sizeof icash_parse_menu_refused_emits / sizeof icash_parse_menu_refused_emits[0]},
};

static const ev_fold icash_parse_menu_menu_folds[] = {
    {.kind = ICASH_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .fold = icash_parse_menu_menu_thunk_go},
    {.kind = ICASH_PARSE_NEXT, .least = sizeof(icash_parse_next), .entry = &icash_parse_next_entry,
     .fold = icash_parse_menu_menu_thunk_parse_next},
    {.kind = ICASH_OUTCALL_RESULT, .least = sizeof(outcall_result), .entry = &outcall_result_entry,
     .fold = icash_parse_menu_menu_thunk_result},
    {.kind = ICASH_PULL_AGAIN, .least = sizeof(icash_pull_again), .entry = &icash_pull_again_entry,
     .fold = icash_parse_menu_menu_thunk_pull_again},
    {.kind = OUTSIDE_FOREIGN_POS_PUT_GROUP, .least = sizeof(pos_group), .entry = &pos_put_group_entry,
     .fold = icash_parse_menu_menu_thunk_put_group},
    {.kind = OUTSIDE_FOREIGN_POS_PUT_ITEM, .least = sizeof(pos_put_item), .entry = &pos_put_item_entry,
     .fold = icash_parse_menu_menu_thunk_put_item},
    {.kind = OUTSIDE_FOREIGN_POS_PUT_ITEM_NAME, .least = sizeof(pos_put_name), .entry = &pos_put_item_name_entry,
     .fold = icash_parse_menu_menu_thunk_put_item_name},
    {.kind = OUTSIDE_FOREIGN_POS_PULL_COMPLETE, .least = sizeof(pos_pull_complete), .entry = &pos_pull_complete_entry,
     .fold = icash_parse_menu_menu_thunk_pull_complete},
    {.kind = OUTSIDE_FOREIGN_POS_PUT_CATEGORY_NAME, .least = sizeof(pos_group), .entry = &pos_put_category_name_entry,
     .fold = icash_parse_menu_menu_thunk_put_category_name},
    {.kind = OUTSIDE_FOREIGN_POS_PUT_CATEGORY, .least = sizeof(pos_put_category), .entry = &pos_put_category_entry,
     .fold = icash_parse_menu_menu_thunk_put_category},
    {.kind = OUTSIDE_FOREIGN_POS_CATEGORIES_COMPLETE, .least = sizeof(pos_categories_complete), .entry = &pos_categories_complete_entry,
     .fold = icash_parse_menu_menu_thunk_categories_complete},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = icash_parse_menu_menu_thunk_rt_started},
    {.kind = ICASH_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = icash_parse_menu_menu_thunk_tick},
    {.kind = ICASH_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = icash_parse_menu_menu_thunk_wake},
};

static const ev_selector icash_parse_menu_selectors[] = {
    {.name = "icash.menu", .offset = offsetof(icash_parse_menu_state, menu), .bytes = sizeof(icash_parse_menu_menu),
     .folds = icash_parse_menu_menu_folds, .fold_count = sizeof icash_parse_menu_menu_folds / sizeof icash_parse_menu_menu_folds[0]},
};

static const ev_read icash_parse_menu_reads[] = {
    {.selector = "icash.menu", .bytes = sizeof(icash_parse_menu_menu)},
};

const ev_module icash_parse_menu_module = {
    .name = "icash.parse_menu",
    .handlers = icash_parse_menu_handlers,
    .handler_count = sizeof icash_parse_menu_handlers / sizeof icash_parse_menu_handlers[0],
    .reads = icash_parse_menu_reads,
    .read_count = sizeof icash_parse_menu_reads / sizeof icash_parse_menu_reads[0],
    .selectors = icash_parse_menu_selectors,
    .selector_count = sizeof icash_parse_menu_selectors / sizeof icash_parse_menu_selectors[0],
    .state_bytes = sizeof(icash_parse_menu_state),
    .scratch_bytes = sizeof(icash_parse_menu_scratch),
};

const icash_parse_menu_menu *icash_parse_menu_read_menu(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(icash_parse_menu_menu));
}

bool icash_parse_menu_emit_put_group(ev_out *out, const pos_group *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_POS_PUT_GROUP, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_parse_menu_emit_put_item(ev_out *out, const pos_put_item *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_POS_PUT_ITEM, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_parse_menu_emit_put_item_name(ev_out *out, const pos_put_name *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_POS_PUT_ITEM_NAME, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_parse_menu_emit_pull_complete(ev_out *out, const pos_pull_complete *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_POS_PULL_COMPLETE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_parse_menu_emit_put_category_name(ev_out *out, const pos_group *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_POS_PUT_CATEGORY_NAME, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_parse_menu_emit_put_category(ev_out *out, const pos_put_category *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_POS_PUT_CATEGORY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_parse_menu_emit_categories_complete(ev_out *out, const pos_categories_complete *event) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_POS_CATEGORIES_COMPLETE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_parse_menu_emit_parse_next(ev_out *out, const icash_parse_next *event) {
    unsigned char *payload = ev_reserve(out, ICASH_PARSE_NEXT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_parse_menu_emit_parse_slice(ev_out *out, const icash_parse_slice *event) {
    unsigned char *payload = ev_reserve(out, ICASH_PARSE_SLICE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_parse_menu_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, ICASH_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_parse_menu_emit_refusal_text(ev_out *out, const icash_refusal_text *event) {
    unsigned char *payload = ev_reserve(out, ICASH_REFUSAL_TEXT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool icash_parse_menu_emit_pull_again(ev_out *out, const icash_pull_again *event) {
    unsigned char *payload = ev_reserve(out, ICASH_PULL_AGAIN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

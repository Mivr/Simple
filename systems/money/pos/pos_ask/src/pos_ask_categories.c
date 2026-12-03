#include <stdbool.h>
#include <stdint.h>

#include "systems/money/pos/pos_ask/src/pos_ask_glue.h"

static const args_keys pos_ask_none_keys = {.names = NULL, .count = 0, .echo = ARGS_ECHO_NONE,
                                            .before = "unknown argument; this tool takes no arguments", .after = ""};

static const char *const pos_ask_add_category_names[] = {"name", "order"};

static const args_keys pos_ask_add_category_keys = {.names = pos_ask_add_category_names, .count = 2,
                                                    .echo = ARGS_ECHO_NONE,
                                                    .before = "unknown argument; the arguments are name and order",
                                                    .after = ""};

static const char *const pos_ask_update_category_names[] = {"category", "name", "order"};

static const args_keys pos_ask_update_category_keys = {
    .names = pos_ask_update_category_names, .count = 3, .echo = ARGS_ECHO_NONE,
    .before = "unknown argument; the arguments are category, name and order", .after = ""};

static const char *const pos_ask_category_names[] = {"category"};

static const args_keys pos_ask_category_keys = {.names = pos_ask_category_names, .count = 1, .echo = ARGS_ECHO_NONE,
                                                .before = "unknown argument; the arguments are category", .after = ""};

void pos_ask_list_categories(const pos_ask_run *run) {
    pos_answered_categories answered = {.outcome = POS_OUTCOME_READ};
    (void)args_known(run->reader, &pos_ask_none_keys);
    if (args_failing(run->reader)) {
        pos_ask_refuse(run);
        return;
    }
    pos_ask_answer_categories(run, &answered);
}

void pos_ask_add_category(const pos_ask_run *run) {
    pos_request_category_add request = {.call = *run->call, .mask = POS_CATEGORY_FIELD_NAME};
    core_str_t name = {NULL, 0};
    uint64_t order = 0;
    (void)args_known(run->reader, &pos_ask_add_category_keys);
    (void)pos_ask_name(run, &pos_ask_name_required, &name);
    args_rc ordered = args_u64(run->reader, &pos_ask_order_field, &order);
    if (args_failing(run->reader)) {
        pos_ask_refuse(run);
        return;
    }
    if (ordered == ARGS_GIVEN) request.mask |= POS_CATEGORY_FIELD_ORDER;
    request.order = (uint32_t)order;
    pos_ask_copy_name(request.name, name);
    (void)pos_ask_emit_pos_request_category_add(run->out, &request);
}

static void pos_ask_fill_category(pos_request_category_change *request, args_rc named, core_str_t name) {
    if (named != ARGS_GIVEN) return;
    request->mask |= POS_CATEGORY_FIELD_NAME;
    pos_ask_copy_name(request->name, name);
}

void pos_ask_update_category(const pos_ask_run *run) {
    pos_request_category_change request = {.call = *run->call};
    args_ref category = {.number = 0};
    core_str_t name = {NULL, 0};
    uint64_t order = 0;
    (void)args_known(run->reader, &pos_ask_update_category_keys);
    (void)argpick_category(run->reader, &pos_ask_category_required, &category);
    args_rc named = pos_ask_name(run, &pos_ask_name_optional, &name);
    args_rc ordered = args_u64(run->reader, &pos_ask_order_field, &order);
    if (named != ARGS_GIVEN && ordered != ARGS_GIVEN) args_fail(run->reader, "give at least one of name and order");
    if (!args_failing(run->reader)) request.group = pos_ask_find_category(run, &category);
    if (args_failing(run->reader)) {
        pos_ask_refuse(run);
        return;
    }
    if (ordered == ARGS_GIVEN) {
        request.mask = POS_CATEGORY_FIELD_ORDER;
        request.order = (uint16_t)order;
    }
    pos_ask_fill_category(&request, named, name);
    (void)pos_ask_emit_pos_request_category_change(run->out, &request);
}

static bool pos_ask_failed_add(const items_category_info *info) {
    return info->change != 0u && info->kind == POS_CHANGE_ADD && info->state == POS_STATE_FAILED;
}

static uint8_t pos_ask_not_removable(const items_category_info *info) {
    if ((info->flags & POS_CATEGORY_FLAG_GONE) != 0u) return POS_REMOVE_GONE;
    if ((info->flags & POS_CATEGORY_FLAG_LOCAL) != 0u) return pos_ask_failed_add(info) ? 0u : POS_REMOVE_WAITING_ADD;
    return info->empty ? POS_REMOVE_EMPTY : POS_REMOVE_HOLDING;
}

static void pos_ask_remove_found(const pos_ask_run *run, const items_category_info *info) {
    pos_request_category_discard discard = {.call = *run->call, .group = info->group};
    pos_answered_categories answered = {.group = info->group, .outcome = POS_OUTCOME_NOT_REMOVABLE};
    answered.reason = pos_ask_not_removable(info);
    if (answered.reason != 0u) {
        pos_ask_answer_categories(run, &answered);
        return;
    }
    (void)pos_ask_emit_pos_request_category_discard(run->out, &discard);
}

void pos_ask_remove_category(const pos_ask_run *run) {
    items_category_info info;
    args_ref category = {.number = 0};
    uint32_t group = 0;
    (void)args_known(run->reader, &pos_ask_category_keys);
    (void)argpick_category(run->reader, &pos_ask_category_required, &category);
    if (!args_failing(run->reader)) group = pos_ask_find_category(run, &category);
    if (!args_failing(run->reader) && !items_category_describe(run->menu, group, &info)) {
        args_fail(run->reader, "unknown category; list_categories shows them");
    }
    if (args_failing(run->reader)) {
        pos_ask_refuse(run);
        return;
    }
    pos_ask_remove_found(run, &info);
}

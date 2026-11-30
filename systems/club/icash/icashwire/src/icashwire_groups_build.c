#include "systems/club/icash/icashwire/src/icashwire_internal.h"

bool icash_group_write(uint16_t operation) {
    return operation == ICASH_OP_GROUP_ADD || operation == ICASH_OP_GROUP_UPDATE;
}

static bool add_ok(const pos_category_push_t *push, const icash_arg_t *arg) {
    return push->kind == POS_CHANGE_ADD && arg->group == 0;
}

static bool update_ok(const pos_category_push_t *push, const icash_arg_t *arg) {
    if (push->kind != POS_CHANGE_UPDATE || push->group == 0 || push->group > ICASH_GROUP_ID_MAX) return false;
    return push->group == arg->group;
}

bool icash_group_push_ok(const club_slices_t *slices, uint16_t operation, const icash_arg_t *arg,
                         pos_category_push_t *out) {
    const pos_slice_t *catalog;
    if (slices->slice == NULL) return false;
    catalog = slices->slice(slices->ctx, CLUB_SLICE_POS);
    if (catalog == NULL || !pos_category_push(catalog, arg->id, out)) return false;
    if (out->state != POS_STATE_WAITING || out->rev != arg->rev || !out->pushable) return false;
    return operation == ICASH_OP_GROUP_ADD ? add_ok(out, arg) : update_ok(out, arg);
}

#include <string.h>

#include "systems/club/icash/joint/tests/icjoint.h"

static void name_into(char out[POS_NAME_BYTES], const char *name) {
    memset(out, 0, POS_NAME_BYTES);
    if (name != NULL) memcpy(out, name, strlen(name) < POS_NAME_BYTES ? strlen(name) : POS_NAME_BYTES);
}

uint32_t ij_request_add(const char *name, int32_t price_cents, uint32_t group) {
    pos_request_add_t request;
    memset(&request, 0, sizeof request);
    request.price_cents = price_cents;
    request.group = group;
    name_into(request.name, name);
    if (ij_command(POS_REQUEST_ADD, &request, sizeof request) != HUB_OK) return 0;
    return pos_next_waiting(ij_catalog(), 0);
}

uint32_t ij_request_change(uint32_t pos_id, uint8_t mask, int32_t price_cents, uint8_t forbid, const char *name) {
    pos_request_change_t request;
    memset(&request, 0, sizeof request);
    request.key = pos_key_of_pos_id(ij_catalog(), pos_id);
    request.mask = mask;
    if ((mask & POS_FIELD_PRICE) != 0) request.price_cents = price_cents;
    if ((mask & POS_FIELD_SALES) != 0) request.forbid = forbid;
    if ((mask & POS_FIELD_NAME) != 0) name_into(request.name, name);
    if (request.key == 0 || ij_command(POS_REQUEST_CHANGE, &request, sizeof request) != HUB_OK) return 0;
    return pos_next_waiting(ij_catalog(), 0);
}

uint32_t ij_request_category_add(const char *name, uint8_t mask, uint16_t order) {
    pos_request_category_add_t request;
    size_t facts = ij_facts_of(POS_CATEGORY_CHANGE_SET);
    memset(&request, 0, sizeof request);
    request.mask = mask;
    request.order = order;
    name_into(request.name, name);
    if (ij_command(POS_REQUEST_CATEGORY_ADD, &request, sizeof request) != HUB_OK) return 0;
    if (ij_facts_of(POS_CATEGORY_CHANGE_SET) == facts) return 0;
    return POS_GROUP_LOCAL + ij_catalog()->categories.next_key - 1u;
}

bool ij_request_category_change(uint32_t group, uint8_t mask, uint16_t order, const char *name) {
    pos_request_category_change_t request;
    size_t facts = ij_facts_of(POS_CATEGORY_CHANGE_SET);
    memset(&request, 0, sizeof request);
    request.group = group;
    request.mask = mask;
    if ((mask & POS_CATEGORY_FIELD_ORDER) != 0) request.order = order;
    if ((mask & POS_CATEGORY_FIELD_NAME) != 0) name_into(request.name, name);
    if (ij_command(POS_REQUEST_CATEGORY_CHANGE, &request, sizeof request) != HUB_OK) return false;
    return ij_facts_of(POS_CATEGORY_CHANGE_SET) > facts;
}

uint32_t ij_key_of(uint32_t pos_id) { return pos_key_of_pos_id(ij_catalog(), pos_id); }

bool ij_change_info(uint32_t change, pos_change_info_t *out) { return pos_change_get(ij_catalog(), change, out); }

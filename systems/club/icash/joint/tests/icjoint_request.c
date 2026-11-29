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

uint32_t ij_key_of(uint32_t pos_id) { return pos_key_of_pos_id(ij_catalog(), pos_id); }

bool ij_change_info(uint32_t change, pos_change_info_t *out) { return pos_change_get(ij_catalog(), change, out); }

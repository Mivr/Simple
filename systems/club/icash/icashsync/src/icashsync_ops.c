#include "systems/club/icash/icashsync/src/icashsync_internal.h"

bool icash_is_list(uint16_t op) {
    return (op >= ICASH_OP_ITEMS && op <= ICASH_OP_OPEN) || op == ICASH_OP_GROUPS;
}

bool icash_is_group_write(uint16_t op) {
    return op == ICASH_OP_GROUP_ADD || op == ICASH_OP_GROUP_UPDATE;
}

bool icash_is_write(uint16_t op) {
    return op == ICASH_OP_ADD || op == ICASH_OP_UPDATE || icash_is_group_write(op);
}

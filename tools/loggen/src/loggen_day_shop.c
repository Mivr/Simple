#include "tools/loggen/src/loggen_internal.h"

enum { CATEGORY_DAYS = 10, SHIFT_EVERY = 10, SYNC_EVERY = 3, CONTRACT_DAYS = 20, EVENTS_AHEAD = 3, LABOUR_MONTH = 683 };

static void category_cycle(loggen_t *gen, uint32_t day) {
    if (day < CATEGORY_DAYS) {
        gen->counts.categories++;
        loggen_call(gen, LOGGEN_CALL_POS_CATEGORY_ADD, loggen_with(gen->counts.categories, day, 0));
    }
    if (day % 3u == 1u && gen->counts.categories > 0) {
        loggen_call(gen, LOGGEN_CALL_POS_CATEGORY_UPDATE, loggen_with(gen->counts.categories, day, 0));
    }
    if (day % 7u == 5u && gen->counts.categories > 0) {
        loggen_call(gen, LOGGEN_CALL_POS_CATEGORY_REMOVE, loggen_with(gen->counts.categories, 0, 0));
    }
}

void loggen_unit_shop(loggen_t *gen, uint32_t day) {
    category_cycle(gen, day);
    loggen_call(gen, LOGGEN_CALL_POS_PRODUCT_ADD, loggen_with(day, gen->counts.categories, 450u + day));
    loggen_call(gen, LOGGEN_CALL_POS_PRODUCT_UPDATE, loggen_with(day, 500u + day, 0));
    loggen_call(gen, LOGGEN_CALL_POS_PRODUCT_REMOVE, loggen_with(day, 0, 0));
    loggen_call(gen, LOGGEN_CALL_POS_PRODUCT_RESTORE, loggen_with(day, 0, 0));
}

static void shift_cycle(loggen_t *gen, uint32_t day) {
    loggen_call(gen, LOGGEN_CALL_SHIFT_SET_POSITION, loggen_with(1u + day % 3u, 0, 0));
    loggen_call(gen, LOGGEN_CALL_SHIFT_SET_DEFAULTS, loggen_with(day % EVENTS_AHEAD, 0, 0));
    loggen_call(gen, LOGGEN_CALL_SHIFT_ADD, loggen_with(day % EVENTS_AHEAD, 1u + day, 0));
    loggen_call(gen, LOGGEN_CALL_SHIFT_ASSIGN, loggen_with(day % EVENTS_AHEAD, 1u + day, 0));
    loggen_call(gen, LOGGEN_CALL_SHIFT_UNASSIGN, loggen_with(day % EVENTS_AHEAD, 0, 0));
    loggen_call(gen, LOGGEN_CALL_SHIFT_REMOVE, loggen_with(day % EVENTS_AHEAD, 0, 0));
    loggen_call(gen, LOGGEN_CALL_LABOUR_SET_ROLE, loggen_with(0, 0, 0));
    loggen_call(gen, LOGGEN_CALL_LABOUR_APPROVE, loggen_with(LABOUR_MONTH, 0, 0));
}

static void contract_cycle(loggen_t *gen, uint32_t day) {
    if (day < CONTRACT_DAYS) {
        gen->counts.contracts++;
        loggen_call(gen, LOGGEN_CALL_LABOUR_CONTRACT_ADD, loggen_with(gen->counts.contracts, LOGGEN_START_NIGHT - 30u, 0));
    }
    if (day % 5u == 4u && gen->counts.contracts > 0) {
        loggen_call(gen, LOGGEN_CALL_LABOUR_CONTRACT_CHANGE, loggen_with(1, 1, LOGGEN_START_NIGHT - 40u));
    }
}

void loggen_unit_staff(loggen_t *gen, uint32_t day) {
    contract_cycle(gen, day);
    if (day % SHIFT_EVERY == 0) {
        shift_cycle(gen, day);
    }
    gen->counts.notifications++;
    loggen_call(gen, LOGGEN_CALL_NOTIFICATION_DONE, loggen_with(gen->counts.notifications, 0, 0));
    if (day % SYNC_EVERY == 0) {
        loggen_call(gen, LOGGEN_CALL_SYNC_RUN, loggen_with(0, 0, 0));
    }
}

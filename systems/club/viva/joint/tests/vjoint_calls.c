#include <string.h>

#include "systems/club/viva/joint/tests/vjoint.h"

enum { CAL_PUBLISHED = 1, JOINT_BRAND = 3 };

static bool within(const vj_call_t *call, int64_t from_utc, int64_t to_utc) {
    return call->at_utc >= from_utc && call->at_utc < to_utc;
}

size_t vj_exchanges_between(vj_path_t path, int64_t from_utc, int64_t to_utc) {
    size_t count = 0;
    for (size_t index = 0; index < vj_n_calls(); index++) {
        const vj_call_t *call = vj_call(index);
        if (!call->built || !within(call, from_utc, to_utc)) continue;
        if (path == VJ_PATH_OTHER || call->path == path) count++;
    }
    return count;
}

size_t vj_refused_between(uint16_t operation, int64_t from_utc, int64_t to_utc) {
    size_t count = 0;
    for (size_t index = 0; index < vj_n_calls(); index++) {
        const vj_call_t *call = vj_call(index);
        if (!call->built && call->operation == operation && within(call, from_utc, to_utc)) count++;
    }
    return count;
}

const vj_call_t *vj_last_exchange(vj_path_t path) {
    for (size_t index = vj_n_calls(); index > 0; index--) {
        const vj_call_t *call = vj_call(index - 1u);
        if (call->built && call->path == path) return call;
    }
    return NULL;
}

bool vj_cal_night(int64_t start_utc, int64_t end_utc) {
    static const char k_brand_name[] = "Invented Nights";
    cal_brand_t brand;
    cal_event_core_t core;
    memset(&brand, 0, sizeof brand);
    memset(&core, 0, sizeof core);
    brand.brand = JOINT_BRAND;
    memcpy(brand.name, k_brand_name, sizeof k_brand_name - 1u);
    core.id[0] = 0x6a;
    core.id[CLUB_ID_BYTES - 1] = 1;
    core.start_utc = start_utc;
    core.end_utc = end_utc;
    core.brand = JOINT_BRAND;
    core.status = CAL_PUBLISHED;
    return vj_command(CAL_PUT_BRAND, &brand, sizeof brand) == HUB_OK &&
           vj_command(CAL_PUT_EVENT, &core, sizeof core) == HUB_OK;
}

#include "tools/parity/new/parity_new.h"

static bool same_settle(const parity_new_settle *first, const parity_new_settle *second) {
    return first->case_s == second->case_s && first->landed_s == second->landed_s;
}

static void put_seconds(core_buf_t *out, int64_t seconds) {
    core_buf_put_u64(out, seconds < 0 ? 0u : (uint64_t)seconds);
}

static void put_settle(core_buf_t *out, const parity_new_settle *settle) {
    core_buf_put_char(out, ' ');
    put_seconds(out, settle->case_s);
    core_buf_put_char(out, ':');
    put_seconds(out, settle->landed_s);
}

const char *parity_new_settles_text(const parity_new_runner *runner, core_str_t case_id, char *room, size_t size) {
    core_buf_t out;
    if (runner == NULL || room == NULL || !core_buf_init(&out, room, size)) return "";
    core_buf_put_str(&out, core_str_from_cstr("settles "));
    core_buf_put_str(&out, case_id);
    for (uint32_t index = 0; index < runner->settle_count && index < CASE_STEPS; index++) {
        if (index == 0 || !same_settle(&runner->settle[index], &runner->settle[index - 1u])) {
            put_settle(&out, &runner->settle[index]);
        }
    }
    core_buf_put_char(&out, '\n');
    return core_buf_overflow(&out) ? "settles cut\n" : core_buf_cstr(&out);
}

#include "tools/parity/new/parity_new.h"

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/base/kit/kit.h"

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

static void put_settles(core_buf_t *out, const parity_new_runner *runner) {
    for (uint32_t index = 0; index < runner->settle_count && index < CASE_STEPS; index++) {
        if (index == 0 || !same_settle(&runner->settle[index], &runner->settle[index - 1u])) put_settle(out, &runner->settle[index]);
    }
}

static void put_boot(core_buf_t *out, const parity_new_boot *boot) {
    core_buf_put_str(out, core_str_from_cstr(" boot:"));
    put_seconds(out, boot->case_s);
    core_buf_put_char(out, ':');
    put_seconds(out, boot->boot_s);
    core_buf_put_char(out, ':');
    put_seconds(out, boot->rest_s);
}

static void put_zone(core_buf_t *out, const parity_new_boot *boot) {
    int32_t zone = eutime_offset_s(boot->boot_s, CLUB_UTC_OFFSET_S);
    core_buf_put_str(out, core_str_from_cstr(" zone:"));
    if (zone < 0) core_buf_put_char(out, '-');
    core_buf_put_u64(out, zone < 0 ? (uint64_t)-(int64_t)zone : (uint64_t)zone);
}

static void put_restart(core_buf_t *out, int64_t second) {
    core_buf_put_str(out, core_str_from_cstr(" restart:"));
    put_seconds(out, second);
}

const char *parity_new_settles_text(const parity_new_runner *runner, core_str_t case_id, char *room, size_t size) {
    core_buf_t out;
    if (runner == NULL || room == NULL || !core_buf_init(&out, room, size)) return "";
    core_buf_put_str(&out, core_str_from_cstr("settles "));
    core_buf_put_str(&out, case_id);
    put_settles(&out, runner);
    for (uint32_t index = 0; index < runner->boot_count && index < PARITY_NEW_BOOTS; index++) put_boot(&out, &runner->boot[index]);
    for (uint32_t index = 0; index < runner->restart_count && index < PARITY_NEW_RESTARTS; index++) put_restart(&out, runner->restart[index]);
    if (runner->boot_count > 0) put_zone(&out, &runner->boot[0]);
    core_buf_put_char(&out, '\n');
    return core_buf_overflow(&out) ? "settles cut\n" : core_buf_cstr(&out);
}

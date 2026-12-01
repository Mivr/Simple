#include <string.h>

#include "systems/club/staff/labourtool/src/labourtool_internal.h"

static const char *const role_names[] = {"position", "role"};
static const char *const role_words[] = {"none", "bar", "door"};
static const char *const counted_as[] = {"neither", "bar staff", "door staff"};

bool labourtool_list_contracts(labourtool_run_t *run, const json_value_t *args, core_buf_t *text) {
    uint32_t index, held = run->contracts->n_contracts < CONTRACTS_CAP ? run->contracts->n_contracts : CONTRACTS_CAP;
    if (!labourtool_args_known(args, NULL, 0, text)) return false;
    labourtool_put(text, "Contracts: ");
    core_buf_put_u64(text, held);
    labourtool_put_line(text, ".");
    for (index = 0; index < held; index++) {
        labourtool_put_contract_line(text, run, &run->contracts->contracts[index]);
    }
    labourtool_put_positions_line(text, run);
    return true;
}

static bool role_args(const labourtool_run_t *run, const json_value_t *args, contracts_role_t *role,
                      core_buf_t *text) {
    labourtool_arg_t given;
    uint8_t word = 0;
    if (!labourtool_args_known(args, role_names, sizeof role_names / sizeof role_names[0], text)) return false;
    given = labourtool_arg_position(run, args, &role->position, text);
    if (given == LABOURTOOL_ARG_BAD) return false;
    if (given == LABOURTOOL_ARG_ABSENT) return labourtool_required("position", text);
    given = labourtool_arg_choice(args, "role", role_words, sizeof role_words / sizeof role_words[0], &word);
    if (given == LABOURTOOL_ARG_BAD) return labourtool_fail(text, "role: give bar, door or none.");
    if (given == LABOURTOOL_ARG_ABSENT) return labourtool_required("role", text);
    role->role = word;
    return true;
}

static void put_set(core_buf_t *text, const labourtool_run_t *run, const contracts_role_t *role) {
    labourtool_put(text, "Shifts of ");
    labourtool_put_position(text, run, role->position);
    if (role->role == CONTRACTS_ROLE_NONE) {
        labourtool_put_line(text, " no longer count as staff.");
        return;
    }
    labourtool_put(text, " now count as ");
    labourtool_put(text, role_words[role->role]);
    labourtool_put_line(text, " staff.");
}

static void put_unchanged(core_buf_t *text, const labourtool_run_t *run, uint8_t position) {
    uint8_t held = contracts_role(run->contracts, position);
    labourtool_put(text, "Unchanged: ");
    labourtool_put_position(text, run, position);
    labourtool_put(text, " already counts as ");
    labourtool_put(text, counted_as[held <= CONTRACTS_ROLE_DOOR ? held : 0]);
    labourtool_put_line(text, ".");
}

bool labourtool_set_role(labourtool_run_t *run, const json_value_t *args, core_buf_t *text) {
    contracts_role_t role;
    labourtool_result_t result;
    memset(&role, 0, sizeof role);
    if (!role_args(run, args, &role, text)) return false;
    result = labourtool_submit(run->ctx, CONTRACTS_PUT_ROLE, &role, sizeof role, CONTRACTS_ROLE_SET);
    if (result.outcome == LABOURTOOL_NOT_RECORDED) return labourtool_not_recorded(text, "changed");
    if (result.outcome == LABOURTOOL_REFUSED) {
        return labourtool_refuse(text, LABOURTOOL_OBJECT_ROLE, result.reason, "changed");
    }
    if (result.outcome == LABOURTOOL_ANSWERED) {
        put_set(text, run, &role);
    } else {
        put_unchanged(text, run, role.position);
    }
    labourtool_put_positions_line(text, run);
    return true;
}

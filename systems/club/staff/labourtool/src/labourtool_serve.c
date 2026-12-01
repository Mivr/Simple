#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/labourtool/src/labourtool_internal.h"

static bool open_run(void *ctx, labourtool_run_t *run) {
    labourtool_ctx_t *bound = ctx;
    const club_env_t *env;
    if (bound == NULL || bound->env.call == NULL) return false;
    env = &bound->env;
    run->ctx = bound;
    run->contracts = club_slice(env, CONTRACTS_SLICE);
    run->shifts = club_slice(env, SHIFTS_SLICE);
    run->cal = club_slice(env, CLUB_SLICE_CALENDAR);
    run->sales = club_slice(env, SALES_SLICE);
    run->people = club_slice(env, CLUB_SLICE_PEOPLE);
    run->fiscal = club_slice(env, FISCAL_SLICE);
    run->caller = env->call->person;
    run->now_utc = env->call->now_utc;
    run->today = eutime_local_day(run->now_utc, CLUB_UTC_OFFSET_S);
    run->tonight = eutime_night(run->now_utc, CLUB_UTC_OFFSET_S);
    return run->contracts != NULL && run->shifts != NULL && run->people != NULL;
}

bool labourtool_serve(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error, labourtool_body_t body) {
    labourtool_run_t run;
    if (text == NULL || is_error == NULL) return false;
    *is_error = true;
    memset(&run, 0, sizeof run);
    if (!open_run(ctx, &run)) {
        labourtool_put_line(text, "the labour tools are not available.");
    } else {
        *is_error = !body(&run, args, text);
    }
    return !core_buf_overflow(text);
}

bool labourtool_contracts_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return labourtool_serve(ctx, args, text, is_error, labourtool_list_contracts);
}

bool labourtool_set_contract_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return labourtool_serve(ctx, args, text, is_error, labourtool_set_contract);
}

bool labourtool_set_role_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return labourtool_serve(ctx, args, text, is_error, labourtool_set_role);
}

bool labourtool_report_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return labourtool_serve(ctx, args, text, is_error, labourtool_report);
}

bool labourtool_coverage_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return labourtool_serve(ctx, args, text, is_error, labourtool_coverage);
}

bool labourtool_approve_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return labourtool_serve(ctx, args, text, is_error, labourtool_approve);
}

bool labourtool_export_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return labourtool_serve(ctx, args, text, is_error, labourtool_export);
}

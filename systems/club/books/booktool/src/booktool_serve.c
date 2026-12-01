#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/bank/payreq/payreq.h"
#include "systems/club/books/booktool/src/booktool_internal.h"

static bool open_run(void *ctx, booktool_run_t *run) {
    booktool_ctx_t *bound = ctx;
    const club_env_t *env;
    if (bound == NULL || bound->env.call == NULL) return false;
    env = &bound->env;
    run->ctx = bound;
    run->book = club_slice(env, BANKBOOK_SLICE);
    run->months = club_slice(env, MONTHEND_SLICE);
    run->invoices = club_slice(env, INVOICES_SLICE);
    run->recon = club_slice(env, RECON_SLICE);
    run->ledger = club_slice(env, LEDGER_SLICE);
    run->ledger_texts = club_slice(env, LEDGER_TEXTS_SLICE);
    run->invoice_texts = club_slice(env, INVOICES_TEXTS_SLICE);
    run->requests = club_slice(env, PAYREQ_SLICE);
    run->people = club_slice(env, CLUB_SLICE_PEOPLE);
    run->now_utc = env->call->now_utc;
    run->today = eutime_local_day(run->now_utc, CLUB_UTC_OFFSET_S);
    bound->invoice_requests.ctx = club_slice(env, PAYREQ_SLICE);
    return run->book != NULL;
}

bool booktool_serve(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error, booktool_body_t body) {
    booktool_run_t run;
    if (text == NULL || is_error == NULL) return false;
    *is_error = true;
    memset(&run, 0, sizeof run);
    if (!open_run(ctx, &run)) {
        booktool_put_line(text, "the bank books are not available.");
    } else {
        *is_error = !body(&run, args, text);
    }
    return !core_buf_overflow(text);
}

bool booktool_accounts_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return booktool_serve(ctx, args, text, is_error, booktool_list_accounts);
}

bool booktool_set_account_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return booktool_serve(ctx, args, text, is_error, booktool_set_account);
}

bool booktool_submit_statement_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return booktool_serve(ctx, args, text, is_error, booktool_submit_statement);
}

bool booktool_submit_lines_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return booktool_serve(ctx, args, text, is_error, booktool_submit_lines);
}

bool booktool_lines_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return booktool_serve(ctx, args, text, is_error, booktool_list_lines);
}

bool booktool_suggest_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return booktool_serve(ctx, args, text, is_error, booktool_suggest);
}

bool booktool_apply_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return booktool_serve(ctx, args, text, is_error, booktool_apply);
}

bool booktool_match_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return booktool_serve(ctx, args, text, is_error, booktool_match);
}

bool booktool_unmatch_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return booktool_serve(ctx, args, text, is_error, booktool_unmatch);
}

bool booktool_void_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return booktool_serve(ctx, args, text, is_error, booktool_void);
}

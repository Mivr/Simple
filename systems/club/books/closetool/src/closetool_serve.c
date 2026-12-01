#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/books/closetool/src/closetool_internal.h"

static void open_inputs(closetool_ctx_t *bound, const club_env_t *env) {
    monthcheck_inputs_t *inputs = &bound->inputs;
    inputs->monthend = club_slice(env, MONTHEND_SLICE);
    inputs->bankbook = club_slice(env, BANKBOOK_SLICE);
    inputs->recon = club_slice(env, RECON_SLICE);
    inputs->fiscal = club_slice(env, FISCAL_SLICE);
    inputs->ledger = club_slice(env, LEDGER_SLICE);
    inputs->invoices = club_slice(env, INVOICES_SLICE);
    inputs->invoice_texts = club_slice(env, INVOICES_TEXTS_SLICE);
    inputs->sales = club_slice(env, SALES_SLICE);
    inputs->shifts = club_slice(env, SHIFTS_SLICE);
    inputs->calendar = club_slice(env, CLUB_SLICE_CALENDAR);
}

static bool open_run(void *ctx, closetool_run_t *run) {
    closetool_ctx_t *bound = ctx;
    const club_env_t *env;
    if (bound == NULL || bound->env.call == NULL) return false;
    env = &bound->env;
    open_inputs(bound, env);
    run->ctx = bound;
    run->months = bound->inputs.monthend;
    run->fiscal = bound->inputs.fiscal;
    run->book = bound->inputs.bankbook;
    run->recon = bound->inputs.recon;
    run->ledger = bound->inputs.ledger;
    run->ledger_texts = club_slice(env, LEDGER_TEXTS_SLICE);
    run->invoices = bound->inputs.invoices;
    run->invoice_texts = bound->inputs.invoice_texts;
    run->sales = bound->inputs.sales;
    run->cardpay = club_slice(env, CARDPAY_SLICE);
    run->people = club_slice(env, CLUB_SLICE_PEOPLE);
    run->caller = env->call->person;
    run->now_utc = env->call->now_utc;
    run->today = eutime_local_day(run->now_utc, CLUB_UTC_OFFSET_S);
    run->this_month = eutime_month_first(run->today);
    bound->invoice_requests.ctx = club_slice(env, PAYREQ_SLICE);
    return run->months != NULL;
}

bool closetool_serve(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error, closetool_body_t body) {
    closetool_run_t run;
    if (text == NULL || is_error == NULL) return false;
    *is_error = true;
    memset(&run, 0, sizeof run);
    if (!open_run(ctx, &run)) {
        closetool_put_line(text, "the month-end tools are not available.");
    } else {
        *is_error = !body(&run, args, text);
    }
    return !core_buf_overflow(text);
}

bool closetool_status_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return closetool_serve(ctx, args, text, is_error, closetool_status);
}

bool closetool_confirm_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return closetool_serve(ctx, args, text, is_error, closetool_confirm);
}

bool closetool_devices_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return closetool_serve(ctx, args, text, is_error, closetool_devices);
}

bool closetool_set_device_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return closetool_serve(ctx, args, text, is_error, closetool_set_device);
}

bool closetool_submit_report_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return closetool_serve(ctx, args, text, is_error, closetool_submit_report);
}

bool closetool_fiscal_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return closetool_serve(ctx, args, text, is_error, closetool_fiscal_month);
}

bool closetool_set_class_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return closetool_serve(ctx, args, text, is_error, closetool_set_class);
}

bool closetool_pnl_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return closetool_serve(ctx, args, text, is_error, closetool_pnl);
}

bool closetool_export_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return closetool_serve(ctx, args, text, is_error, closetool_export);
}

bool closetool_close_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return closetool_serve(ctx, args, text, is_error, closetool_close);
}

bool closetool_reopen_tool(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    return closetool_serve(ctx, args, text, is_error, closetool_reopen);
}

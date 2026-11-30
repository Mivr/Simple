#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/icash/icashwire/src/icashwire_internal.h"

typedef struct {
    icash_creds_t creds;
    icash_arg_t arg;
    pos_change_info_t change;
    pos_category_push_t category;
    core_str_t ses;
    int64_t nonce;
    char signature[ICASH_SIGNATURE_BYTES];
    char from[ICASH_LOCAL_TEXT_BYTES];
    uint16_t operation;
    bool login;
} icash_plan_t;

typedef struct {
    size_t method;
    size_t host;
    size_t path;
    size_t type;
    size_t body;
    size_t end;
} icash_marks_t;

static const char content_type[] = "application/x-www-form-urlencoded";
static const char path_prefix[] = "/clientapi/v1/";

static const char *const method_names[] = {
    "login",           "get-sale-items",   "operations-list",      "operations-list",
    "operations-list", "get-operation",    "add-sale-item",        "update-sale-item",
    "get-sale-item-groups", "add-sale-item-group", "add-sale-item-group",
};

_Static_assert(sizeof method_names / sizeof method_names[0] == ICASH_OP_GROUP_UPDATE + 1, "one method name per op");

static bool change_ok(const club_slices_t *slices, uint16_t operation, const icash_arg_t *arg, pos_change_info_t *out) {
    const pos_slice_t *catalog;
    if (slices->slice == NULL) return false;
    catalog = slices->slice(slices->ctx, CLUB_SLICE_POS);
    if (catalog == NULL || !pos_change_get(catalog, arg->id, out)) return false;
    if (out->state != POS_STATE_WAITING || out->rev != arg->rev || pos_group_is_local(out->group)) return false;
    return operation == ICASH_OP_ADD ? out->pos_id == 0 : out->pos_id != 0;
}

static int64_t from_utc(const icash_plan_t *plan) {
    int32_t day = plan->creds.from_day;
    if (plan->arg.from_utc > 0) return plan->arg.from_utc;
    if (plan->operation == ICASH_OP_DELETED) return plan->arg.now_utc - ICASH_DELETED_WINDOW_S;
    if (day != ICASH_FROM_DAY_NONE) return eutime_local_to_utc(day, 0, CLUB_UTC_OFFSET_S);
    return plan->arg.now_utc - ICASH_DEFAULT_HISTORY_S;
}

static bool push(uint16_t operation) {
    return operation == ICASH_OP_ADD || operation == ICASH_OP_UPDATE;
}

static bool op_ok(const club_slices_t *slices, icash_plan_t *plan) {
    uint16_t operation = plan->operation;
    if (operation < ICASH_OP_ITEMS || operation > ICASH_OP_GROUP_UPDATE || plan->arg.now_utc <= 0) return false;
    if (push(operation)) return change_ok(slices, operation, &plan->arg, &plan->change);
    if (icash_group_write(operation)) return icash_group_push_ok(slices, operation, &plan->arg, &plan->category);
    if (operation != ICASH_OP_COMPLETED && operation != ICASH_OP_DELETED) return true;
    return icash_local_text(from_utc(plan), plan->from, sizeof plan->from) == ICASH_LOCAL_TEXT_BYTES;
}

static bool session_ready(const icash_session_t *session) {
    return session->state == ICASH_SESSION_OPEN && session->ses_len > 0 && session->ses_len <= ICASH_SES_BYTES;
}

static bool nonce_of(const icash_session_t *session, int64_t now_utc, int64_t *nonce) {
    if (session->last_nonce >= now_utc) {
        if (session->last_nonce == INT64_MAX) return false;
        *nonce = session->last_nonce + 1;
        return true;
    }
    *nonce = now_utc;
    return true;
}

static bool plan_of(const icash_session_t *session, const club_config_t *config, const club_slices_t *slices,
                    const club_net_wanted_t *wanted, icash_plan_t *plan) {
    memset(plan, 0, sizeof *plan);
    if (wanted->adapter != CLUB_ADAPTER_ICASH) return false;
    plan->operation = wanted->op;
    memcpy(&plan->arg, wanted->arg, sizeof plan->arg);
    if (!icash_creds_load(config, &plan->creds) || !icash_map_valid(config) || !op_ok(slices, plan)) {
        return false;
    }
    plan->login = !session_ready(session);
    plan->ses.ptr = session->ses;
    plan->ses.len = plan->login ? 0 : session->ses_len;
    if (!nonce_of(session, plan->arg.now_utc, &plan->nonce)) return false;
    return icash_sign(plan->creds.secret, plan->nonce, plan->creds.warehouse, plan->creds.key, plan->signature);
}

static bool body_of(icash_form_t *form, const icash_plan_t *plan) {
    core_str_t signature = {plan->signature, ICASH_SIGNATURE_BYTES};
    if (!icash_form_put(form, "api_key", plan->creds.key) || !icash_form_u64(form, "nonce", (uint64_t)plan->nonce) ||
        !icash_form_put(form, "signature", signature)) {
        return false;
    }
    if (plan->login) {
        return icash_form_put(form, "WareHouseID", plan->creds.warehouse) &&
               icash_form_put(form, "UserID", plan->creds.user);
    }
    if (icash_group_write(plan->operation)) return icash_body_group(form, plan->operation, plan->ses, &plan->category);
    return icash_body_op(form, plan->operation, &plan->arg, plan->ses, plan->from, &plan->change);
}

static bool write_request(core_buf_t *scratch, const icash_plan_t *plan, icash_marks_t *marks) {
    icash_form_t form = {scratch, true};
    marks->method = core_buf_len(scratch);
    core_buf_put_str(scratch, core_str_from_cstr("POST"));
    marks->host = core_buf_len(scratch);
    core_buf_put_str(scratch, core_str_from_cstr(icash_host));
    marks->path = core_buf_len(scratch);
    core_buf_put_str(scratch, core_str_from_cstr(path_prefix));
    core_buf_put_str(scratch, core_str_from_cstr(method_names[plan->login ? 0 : plan->operation]));
    marks->type = core_buf_len(scratch);
    core_buf_put_str(scratch, core_str_from_cstr(content_type));
    marks->body = core_buf_len(scratch);
    if (core_buf_overflow(scratch) || !body_of(&form, plan) || core_buf_overflow(scratch)) return false;
    marks->end = core_buf_len(scratch);
    return true;
}

static core_str_t span(const char *base, size_t from, size_t to) {
    core_str_t text = {base + from, to - from};
    return text;
}

static void point_request(core_buf_t *scratch, const icash_marks_t *marks, club_request_t *request) {
    const char *base = core_buf_str(scratch).ptr;
    request->method = span(base, marks->method, marks->host);
    request->host = span(base, marks->host, marks->path);
    request->path = span(base, marks->path, marks->type);
    request->content_type = span(base, marks->type, marks->body);
    request->authorization = span(base, marks->body, marks->body);
    request->body = span(base, marks->body, marks->end);
}

static void commit(icash_session_t *session, const icash_plan_t *plan) {
    session->last_nonce = plan->nonce;
    if (!plan->login) return;
    session->state = ICASH_SESSION_LOGIN_SENT;
    session->ses_len = 0;
    memset(session->ses, 0, sizeof session->ses);
}

bool icash_build(void *session, const club_config_t *config, const club_slices_t *slices,
                 const club_net_wanted_t *wanted, core_buf_t *scratch, club_request_t *request) {
    icash_session_t *state = session;
    icash_plan_t plan;
    icash_marks_t marks;
    size_t start;
    if (state == NULL || config == NULL || slices == NULL || wanted == NULL || scratch == NULL || request == NULL) {
        return false;
    }
    if (!plan_of(state, config, slices, wanted, &plan)) return false;
    start = core_buf_len(scratch);
    if (!write_request(scratch, &plan, &marks) || !icash_map_load(config, &state->map)) {
        core_buf_truncate(scratch, start);
        return false;
    }
    point_request(scratch, &marks, request);
    commit(state, &plan);
    memset(&plan, 0, sizeof plan);
    return true;
}

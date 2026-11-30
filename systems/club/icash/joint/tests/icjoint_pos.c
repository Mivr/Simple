#include <string.h>

#include "systems/club/icash/joint/tests/icjoint.h"

static ij_form_t g_form;

static const char *const k_methods[IJ_M_COUNT] = {
    "",
    "login",
    "get-sale-items",
    "operations-list",
    "operations-list",
    "operations-list",
    "get-operation",
    "add-sale-item",
    "update-sale-item",
    "get-sale-item-groups",
    "add-sale-item-group",
    "edit-sale-item-group",
};

static const char k_session_expired[] = "Session expired";
static const char k_bad_parameters[] = "Invalid parameters";

static bool envelope_ok(const club_request_t *request) {
    return core_str_eq(request->method, core_str_from_cstr("POST")) &&
           core_str_eq(request->host, core_str_from_cstr("v5.icash.bg")) &&
           core_str_eq(request->content_type, core_str_from_cstr("application/x-www-form-urlencoded")) &&
           request->authorization.len == 0;
}

static ij_method_t list_method(void) {
    const char *status = ij_form_value(&g_form, "OperationStatus");
    if (status == NULL) return IJ_M_UNKNOWN;
    if (strcmp(status, "NORMAL") == 0) return IJ_M_COMPLETED;
    if (strcmp(status, "DELETED") == 0) return IJ_M_DELETED;
    return strcmp(status, "POS_OPEN") == 0 ? IJ_M_OPEN : IJ_M_UNKNOWN;
}

static bool group_method(ij_method_t method) {
    return method == IJ_M_GROUPS || method == IJ_M_GROUP_ADD || method == IJ_M_GROUP_TRAP;
}

static ij_method_t method_of(core_str_t path) {
    core_str_t prefix = core_str_from_cstr("/clientapi/v1/"), name;
    if (!core_str_starts_with(path, prefix)) return IJ_M_UNKNOWN;
    name = (core_str_t){path.ptr + prefix.len, path.len - prefix.len};
    if (core_str_eq(name, core_str_from_cstr("operations-list"))) return list_method();
    for (int method = IJ_M_LOGIN; method < IJ_M_COUNT; method++) {
        if (ij_pos.groups_off && group_method((ij_method_t)method)) continue;
        if (core_str_eq(name, core_str_from_cstr(k_methods[method]))) return (ij_method_t)method;
    }
    return IJ_M_UNKNOWN;
}

static const char *credentials_refusal(ij_method_t method) {
    int64_t nonce = 0;
    const char *key = ij_form_value(&g_form, "api_key");
    if (key == NULL || !core_str_eq(core_str_from_cstr(key), ij_config_value(core_str_from_cstr("ICASH_KEY")))) {
        return "Access denied!";
    }
    if (!ij_form_number(&g_form, "nonce", &nonce) || nonce <= ij_pos.last_nonce || !ij_form_signed(&g_form)) {
        return "Bad signature or nonce";
    }
    ij_pos.last_nonce = nonce;
    if (method == IJ_M_LOGIN) return NULL;
    if (ij_pos.fault == IJ_FAULT_EXPIRE && ij_pos.fault_method == method && ij_pos.fault_times > 0) {
        ij_pos.fault_times--;
        ij_pos.session_open = false;
    }
    if (!ij_pos.session_open || ij_form_value(&g_form, "ses") == NULL) return k_session_expired;
    return strcmp(ij_form_value(&g_form, "ses"), ij_pos.ses) == 0 ? NULL : k_session_expired;
}

static bool serve_login(core_buf_t *out) {
    static const char *const names[] = {"api_key", "nonce", "signature", "WareHouseID", "UserID"};
    json_writer_t writer;
    const char *warehouse = ij_form_value(&g_form, "WareHouseID"), *user = ij_form_value(&g_form, "UserID");
    if (!ij_form_names(&g_form, names, 5) || strcmp(warehouse, "4242") != 0 || strcmp(user, "7001") != 0) {
        return false;
    }
    ij_pos.logins++;
    ij_pos.session_open = true;
    memset(ij_pos.ses, 0, sizeof ij_pos.ses);
    memcpy(ij_pos.ses, "JointSession0", 13);
    ij_pos.ses[12] = (char)('0' + ij_pos.logins % 10);
    ij_answer_data_open(&writer, out);
    json_w_begin_object(&writer);
    json_w_key(&writer, core_str_from_cstr("session_id"));
    json_w_string(&writer, core_str_from_cstr(ij_pos.ses));
    json_w_end_object(&writer);
    return ij_answer_data_close(&writer);
}

static bool refused_once(ij_method_t method) {
    if (ij_pos.fault != IJ_FAULT_REFUSE || ij_pos.fault_method != method || ij_pos.fault_times == 0) return false;
    ij_pos.fault_times--;
    return true;
}

static const char *serve_group_method(ij_method_t method, core_buf_t *out) {
    if (method == IJ_M_GROUPS) return ij_serve_groups(&g_form, out);
    if (method == IJ_M_GROUP_TRAP) return ij_serve_group_trap(&g_form, out);
    if (refused_once(method)) return "Групата не е записана";
    return ij_serve_group_add(&g_form, out);
}

static const char *serve_method(ij_method_t method, core_buf_t *out) {
    if (method == IJ_M_LOGIN) return serve_login(out) ? NULL : "Authentication Error";
    if (group_method(method)) return serve_group_method(method, out);
    if (method == IJ_M_ITEMS) return ij_serve_items(&g_form, out) ? NULL : k_bad_parameters;
    if (method == IJ_M_RECEIPT) return ij_serve_receipt(&g_form, out) ? NULL : "Operation not found";
    if (method == IJ_M_ADD || method == IJ_M_UPDATE) {
        if (ij_pos.fault == IJ_FAULT_REFUSE && ij_pos.fault_method == method && ij_pos.fault_times > 0) {
            ij_pos.fault_times--;
            return "Артикул с това име вече съществува";
        }
        return method == IJ_M_ADD ? ij_serve_add(&g_form, out) : ij_serve_update(&g_form, out);
    }
    return ij_serve_list(method, &g_form, out) ? NULL : k_bad_parameters;
}

static bool faulted(ij_method_t method, ij_fault_t fault) {
    if (ij_pos.fault != fault || ij_pos.fault_method != method || ij_pos.fault_times == 0) return false;
    ij_pos.fault_times--;
    return true;
}

static void answer_form(ij_method_t method, core_buf_t *out, ij_answer_t *answer) {
    const char *refusal = credentials_refusal(method);
    if (refusal == NULL && faulted(method, IJ_FAULT_LIMITED)) {
        answer->status = 429;
        answer->retry_after_s = ij_pos.retry_after_s;
        core_buf_put_str(out, core_str_from_cstr("<html>Too Many Requests</html>"));
        return;
    }
    if (refusal == NULL) refusal = serve_method(method, out);
    if (refusal != NULL) {
        core_buf_truncate(out, 0);
        out->overflow = false;
        ij_answer_error(out, refusal);
        ij_pos.refusals++;
        return;
    }
    if (faulted(method, IJ_FAULT_LOST)) answer->delivered = false;
}

ij_answer_t ij_serve(const club_request_t *request, char *body, size_t cap) {
    ij_answer_t answer = {true, 200, 0, 0};
    ij_method_t method = IJ_M_UNKNOWN;
    core_buf_t out;
    ij_pos.exchanges++;
    if (!core_buf_init(&out, body, cap)) return answer;
    if (envelope_ok(request) && ij_form_read(request->body, &g_form)) method = method_of(request->path);
    ij_pos.served[method]++;
    if (ij_pos.n_served_log < IJ_LOG_CAP) ij_pos.served_log[ij_pos.n_served_log++] = (uint8_t)method;
    if (method == IJ_M_UNKNOWN) {
        answer.status = 404;
        core_buf_put_str(&out, core_str_from_cstr("<html>Not Found</html>"));
    } else {
        answer_form(method, &out, &answer);
    }
    answer.body_len = out.len;
    return answer;
}

void ij_answer_error(core_buf_t *out, const char *message) {
    json_writer_t writer;
    (void)json_w_init(&writer, out);
    json_w_begin_object(&writer);
    json_w_key(&writer, core_str_from_cstr("status"));
    json_w_i64(&writer, 0);
    json_w_key(&writer, core_str_from_cstr("error_message"));
    json_w_string(&writer, core_str_from_cstr(message));
    json_w_end_object(&writer);
}

void ij_answer_data_open(json_writer_t *writer, core_buf_t *out) {
    (void)json_w_init(writer, out);
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("status"));
    json_w_i64(writer, 1);
    json_w_key(writer, core_str_from_cstr("data"));
}

bool ij_answer_data_close(json_writer_t *writer) {
    json_w_end_object(writer);
    return json_w_ok(writer) && json_w_done(writer);
}

bool ij_served_before(ij_method_t first, ij_method_t second) {
    size_t first_at = IJ_LOG_CAP, second_at = IJ_LOG_CAP;
    for (size_t index = ij_pos.n_served_log; index > 0; index--) {
        if (ij_pos.served_log[index - 1u] == first) first_at = index - 1u;
        if (ij_pos.served_log[index - 1u] == second) second_at = index - 1u;
    }
    return first_at < second_at;
}

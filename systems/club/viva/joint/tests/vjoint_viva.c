#include <string.h>

#include "systems/club/viva/joint/tests/vjoint.h"

static const char k_host[] = "www.vivapayments.com";
static const char k_authorization[] = "Basic am9pbnQtbWVyY2hhbnQtNTpqb2ludC1rZXktNTU=";
static const char k_sales_head[] = "/api/transactions?dateFrom=";
static const char k_sales_middle[] = "&dateTo=";
static const char k_down_page[] = "<html><body>service unavailable</body></html>";

static bool same(core_str_t text, const char *expected) { return core_str_eq(text, core_str_from_cstr(expected)); }

static core_str_t part(core_str_t text, size_t offset, size_t len) {
    if (offset > text.len || len > text.len - offset) return (core_str_t){NULL, 0};
    return (core_str_t){text.ptr + offset, len};
}

static bool sales_window(core_str_t path, int64_t *from_utc, int64_t *to_utc) {
    size_t head = sizeof k_sales_head - 1u;
    size_t middle = sizeof k_sales_middle - 1u;
    size_t total = head + VJ_LOCAL_TEXT + middle + VJ_LOCAL_TEXT;
    return path.len == total && same(part(path, 0, head), k_sales_head) &&
           same(part(path, head + VJ_LOCAL_TEXT, middle), k_sales_middle) &&
           vj_local_utc(part(path, head, VJ_LOCAL_TEXT), from_utc) &&
           vj_local_utc(part(path, head + VJ_LOCAL_TEXT + middle, VJ_LOCAL_TEXT), to_utc) && *from_utc < *to_utc;
}

static bool plain_get(const club_request_t *request) {
    return same(request->method, "GET") && same(request->host, k_host) &&
           same(request->host, viva_host_classic) && request->content_type.len == 0 && request->body.len == 0;
}

vj_path_t vj_path_of(const club_request_t *request) {
    int64_t from_utc;
    int64_t to_utc;
    if (request == NULL || !plain_get(request)) return VJ_PATH_OTHER;
    if (same(request->path, "/api/wallets")) return VJ_PATH_WALLETS;
    if (same(request->path, "/api/bankaccounts")) return VJ_PATH_PAYEES;
    if (sales_window(request->path, &from_utc, &to_utc)) return VJ_PATH_SALES;
    return VJ_PATH_OTHER;
}

void vj_fault(vj_fault_t fault, uint32_t times, uint16_t retry_after_s) {
    vj_viva.fault = fault;
    vj_viva.fault_times = times;
    vj_viva.retry_after_s = retry_after_s;
}

static bool faulted(vj_answer_t *answer, core_buf_t *out) {
    if (vj_viva.fault == VJ_FAULT_NONE || vj_viva.fault_times == 0) return false;
    if (vj_viva.fault_times != VJ_FOREVER) vj_viva.fault_times--;
    if (vj_viva.fault == VJ_FAULT_LIMITED) {
        answer->status = VJ_HTTP_LIMITED;
        answer->retry_after_s = vj_viva.retry_after_s;
        return true;
    }
    if (vj_viva.fault == VJ_FAULT_API_ERROR) {
        answer->status = VJ_HTTP_OK;
        if (!vj_write_refusal(out)) vj_viva.bad_requests++;
        return true;
    }
    answer->status = VJ_HTTP_UNAVAILABLE;
    core_buf_put_str(out, core_str_from_cstr(k_down_page));
    return true;
}

static bool write_answer(vj_path_t path, const vj_answer_t *answer, int64_t now_utc, core_buf_t *out) {
    if (path == VJ_PATH_SALES) return vj_write_sales(out, answer->from_utc, answer->to_utc, now_utc);
    if (path == VJ_PATH_WALLETS) return vj_write_wallets(out);
    return vj_write_payees(out);
}

static vj_answer_t refuse(vj_answer_t answer, uint16_t status) {
    vj_viva.bad_requests++;
    answer.status = status;
    return answer;
}

vj_answer_t vj_serve(const club_request_t *request, int64_t now_utc, char *body, size_t cap) {
    vj_answer_t answer;
    core_buf_t out;
    memset(&answer, 0, sizeof answer);
    answer.path = (uint8_t)vj_path_of(request);
    if (answer.path == VJ_PATH_OTHER || !core_buf_init(&out, body, cap)) return refuse(answer, VJ_HTTP_NOT_FOUND);
    if (!same(request->authorization, k_authorization)) return refuse(answer, VJ_HTTP_UNAUTHORIZED);
    vj_viva.served[answer.path]++;
    if (answer.path == VJ_PATH_SALES) (void)sales_window(request->path, &answer.from_utc, &answer.to_utc);
    if (!faulted(&answer, &out)) {
        answer.status = VJ_HTTP_OK;
        if (!write_answer((vj_path_t)answer.path, &answer, now_utc, &out)) return refuse(answer, VJ_HTTP_UNAVAILABLE);
    }
    answer.body_len = core_buf_overflow(&out) ? 0 : core_buf_len(&out);
    return answer;
}

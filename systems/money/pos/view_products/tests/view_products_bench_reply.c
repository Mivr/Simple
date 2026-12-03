#include <string.h>

#include "systems/money/pos/view_products/tests/view_products_bench.h"

static char rendered[ROWS_TEXT_MAX + 1];

static bool render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error) {
    call_reply fixed;
    core_buf_t buffer;
    if (bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != 0x1122334455667788u || fixed.overflow != 0u || fixed.bytes != bytes - CALL_REPLY_BYTES) return false;
    if (!core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    *text = core_buf_str(&buffer);
    rendered[text->len] = 0;
    *is_error = fixed.is_error != 0u;
    return true;
}

bool vp_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&vp_kit()->bench) != 1u) return false;
    if (!evtest_output(&vp_kit()->bench, 0, &head, &payload) || head.kind != POS_CALL_REPLY) return false;
    return render_payload(payload, head.len, text, is_error);
}

const char *vp_joined(const char *const *lines, size_t count) {
    static char joined[8192];
    size_t used = 0;
    for (size_t index = 0; index < count; index++) {
        size_t length = strlen(lines[index]);
        if (used + length + 2u > sizeof joined) return "";
        if (index > 0u) joined[used++] = '\n';
        memcpy(joined + used, lines[index], length);
        used += length;
    }
    joined[used] = '\0';
    return joined;
}

static bool same_reply(const char *expected, bool want_error) {
    core_str_t shown;
    bool is_error = false;
    core_str_t wanted = core_str_from_cstr(expected);
    if (!vp_rendered(&shown, &is_error) || is_error != want_error || shown.len != wanted.len) return false;
    return wanted.len == 0u || memcmp(shown.ptr, wanted.ptr, wanted.len) == 0;
}

bool vp_says(const pos_answered_products *answered, const char *tail, const char *expected) {
    if (vp_deliver(answered, (const unsigned char *)tail, (uint32_t)strlen(tail)) != EVTEST_OK) return false;
    return same_reply(expected, false);
}

bool vp_says_error(const pos_answered_products *answered, const char *tail, const char *expected) {
    if (vp_deliver(answered, (const unsigned char *)tail, (uint32_t)strlen(tail)) != EVTEST_OK) return false;
    return same_reply(expected, true);
}

bool vp_lists(const char *search, uint32_t group, const char *expected) {
    pos_answered_products answered = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_READ);
    answered.group = group;
    return vp_says(&answered, search, expected);
}

bool vp_lists_all(const char *search, uint32_t group, const char *expected) {
    pos_answered_products answered = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_READ);
    answered.group = group;
    answered.include_retired = 1;
    return vp_says(&answered, search, expected);
}

bool vp_changes_say(uint32_t key, const char *expected) {
    pos_answered_products answered = vp_answered(POS_TOOL_GET_PRODUCT_CHANGE, POS_OUTCOME_READ);
    answered.key = key;
    return vp_says(&answered, "", expected);
}

bool vp_direct_text(const vp_direct_run *run, core_str_t *text, bool *is_error) {
    return run->commits == 1u && run->reserved_kind == POS_CALL_REPLY && run->reserved_bytes >= CALL_REPLY_BYTES &&
           render_payload(run->bytes, run->reserved_bytes, text, is_error);
}

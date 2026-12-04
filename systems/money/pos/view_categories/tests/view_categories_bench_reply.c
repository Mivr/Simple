#include <string.h>

#include "systems/money/pos/view_categories/tests/view_categories_bench.h"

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

bool vc_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&vc_kit()->bench) != 1u) return false;
    if (!evtest_output(&vc_kit()->bench, 0, &head, &payload) || head.kind != POS_CALL_REPLY) return false;
    return render_payload(payload, head.len, text, is_error);
}

const char *vc_joined(const char *const *lines, size_t count) {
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
    if (!vc_rendered(&shown, &is_error) || is_error != want_error || shown.len != wanted.len) return false;
    return wanted.len == 0u || memcmp(shown.ptr, wanted.ptr, wanted.len) == 0;
}

bool vc_says(const pos_answered_categories *answered, const char *tail, const char *expected) {
    if (vc_deliver(answered, (const unsigned char *)tail, (uint32_t)strlen(tail)) != EVTEST_OK) return false;
    return same_reply(expected, false);
}

bool vc_says_error(const pos_answered_categories *answered, const char *tail, const char *expected) {
    if (vc_deliver(answered, (const unsigned char *)tail, (uint32_t)strlen(tail)) != EVTEST_OK) return false;
    return same_reply(expected, true);
}

bool vc_listed_text(core_str_t *text, bool *is_error) {
    pos_answered_categories answered = vc_answered(POS_TOOL_LIST_CATEGORIES, POS_OUTCOME_READ);
    return vc_deliver(&answered, NULL, 0) == EVTEST_OK && vc_rendered(text, is_error);
}

bool vc_lists_categories(const char *expected) {
    pos_answered_categories answered = vc_answered(POS_TOOL_LIST_CATEGORIES, POS_OUTCOME_READ);
    return vc_says(&answered, "", expected);
}

bool vc_direct_text(const vc_direct_run *run, core_str_t *text, bool *is_error) {
    return run->commits == 1u && run->reserved_kind == POS_CALL_REPLY && run->reserved_bytes >= CALL_REPLY_BYTES &&
           render_payload(run->bytes, run->reserved_bytes, text, is_error);
}

#include <string.h>

#include "systems/club/d1/d1wire/src/d1wire_internal.h"

static core_str_t literal(const char *text) { return core_str_from_cstr(text); }

static void body_open(json_writer_t *writer, core_buf_t *scratch, core_str_t sql) {
    (void)json_w_init(writer, scratch);
    json_w_begin_object(writer);
    json_w_key(writer, literal("sql"));
    json_w_string(writer, sql);
    json_w_key(writer, literal("params"));
    json_w_begin_array(writer);
}

static bool body_close(json_writer_t *writer) {
    json_w_end_array(writer);
    json_w_end_object(writer);
    return json_w_ok(writer) && json_w_done(writer);
}

static void after_param(json_writer_t *writer, const d1_arg_page_t *page) {
    if (page->page == 0) {
        json_w_string(writer, literal(""));
    } else {
        d1_param_id(writer, page->after_row);
    }
}

static bool changed_params(json_writer_t *writer, const d1_arg_changed_t *changed) {
    char key[D1_KEY_TEXT_BYTES];
    size_t len = 0;
    if (changed->from_ms > 0) {
        len = d1wire_key_text(changed->from_ms, key);
        if (len == 0) return false;
    }
    json_w_string(writer, (core_str_t){key, len});
    json_w_string(writer, (core_str_t){key, len});
    if (changed->page == 0) {
        json_w_string(writer, literal(""));
    } else {
        d1_param_id(writer, changed->from_id);
    }
    return true;
}

static bool change_params(json_writer_t *writer, uint16_t operation, const d1_config_t *config,
                          const resv_outbound_t *outbound) {
    if (operation == D1_OP_CHECK) {
        d1_param_id(writer, outbound->request.resv);
        return true;
    }
    return d1_push_params(writer, config, outbound);
}

static bool pull_params(json_writer_t *writer, const club_net_wanted_t *wanted) {
    d1_arg_page_t page;
    d1_arg_changed_t changed;
    if (wanted->op == D1_OP_RESV_CHANGED) {
        memcpy(&changed, wanted->arg, sizeof changed);
        return changed_params(writer, &changed);
    }
    memcpy(&page, wanted->arg, sizeof page);
    after_param(writer, &page);
    return true;
}

static bool change_body(const d1_config_t *config, const club_slices_t *slices, const club_net_wanted_t *wanted,
                        core_buf_t *scratch) {
    json_writer_t writer;
    resv_outbound_t outbound;
    d1_arg_change_t arg;
    memcpy(&arg, wanted->arg, sizeof arg);
    if (!d1_outbound_for(slices, &arg, &outbound)) return false;
    body_open(&writer, scratch, d1_statement(wanted->op, arg.kind));
    return change_params(&writer, wanted->op, config, &outbound) && body_close(&writer);
}

static bool missing_body(const club_slices_t *slices, const club_net_wanted_t *wanted, core_buf_t *scratch,
                         size_t *body_at) {
    json_writer_t writer;
    d1_arg_missing_t arg;
    core_str_t list;
    memcpy(&arg, wanted->arg, sizeof arg);
    if (!d1_missing_list(slices, &arg, scratch, &list)) return false;
    *body_at = scratch->len;
    body_open(&writer, scratch, d1_statement(wanted->op, 0));
    json_w_string(&writer, list);
    return body_close(&writer);
}

bool d1_body_write(const d1_config_t *config, const club_slices_t *slices, const club_net_wanted_t *wanted,
                       core_buf_t *scratch, size_t *body_at) {
    json_writer_t writer;
    *body_at = scratch->len;
    if (d1_is_change_op(wanted->op)) return change_body(config, slices, wanted, scratch);
    if (wanted->op == D1_OP_RESV_MISSING) return missing_body(slices, wanted, scratch, body_at);
    body_open(&writer, scratch, d1_statement(wanted->op, 0));
    return pull_params(&writer, wanted) && body_close(&writer);
}


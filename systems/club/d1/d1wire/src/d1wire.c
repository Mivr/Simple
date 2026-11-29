#include <string.h>

#include "systems/club/d1/d1wire/src/d1wire_internal.h"

bool d1_is_change_op(uint16_t operation) { return operation == D1_OP_CHECK || operation == D1_OP_PUSH; }

static bool page_arg_ok(const uint8_t *arg) {
    d1_arg_page_t page;
    memcpy(&page, arg, sizeof page);
    return d1_all_zero(page.reserved, sizeof page.reserved);
}

static bool changed_arg_ok(const uint8_t *arg) {
    d1_arg_changed_t changed;
    memcpy(&changed, arg, sizeof changed);
    return d1_all_zero(changed.reserved, sizeof changed.reserved);
}

static bool missing_arg_ok(const uint8_t *arg) {
    d1_arg_missing_t missing;
    memcpy(&missing, arg, sizeof missing);
    return d1_all_zero(missing.reserved, sizeof missing.reserved);
}

static bool change_arg_ok(const uint8_t *arg) {
    d1_arg_change_t change;
    memcpy(&change, arg, sizeof change);
    return d1_all_zero(change.reserved, sizeof change.reserved) && change.kind >= RESV_UPDATE &&
           change.kind <= RESV_BOOK;
}

bool d1_wanted_ok(const club_net_wanted_t *wanted) {
    if (wanted->adapter != CLUB_ADAPTER_D1) return false;
    switch (wanted->op) {
    case D1_OP_RESV_CHANGED: return changed_arg_ok(wanted->arg);
    case D1_OP_RESV_MISSING: return missing_arg_ok(wanted->arg);
    case D1_OP_RESV_ALL:
    case D1_OP_EVENTS:
    case D1_OP_SERIES: return page_arg_ok(wanted->arg);
    case D1_OP_CHECK:
    case D1_OP_PUSH: return change_arg_ok(wanted->arg);
    default: return false;
    }
}

bool d1wire_change_arg(const resv_outbound_t *change, uint8_t rounds, d1_arg_change_t *out) {
    const resv_request_t *request;
    if (change == NULL || out == NULL) return false;
    request = &change->request;
    memset(out, 0, sizeof *out);
    out->change = request->change;
    out->rounds = rounds;
    out->kind = request->kind;
    out->fields = request->fields;
    out->texts = request->texts;
    memcpy(out->resv, request->resv, sizeof out->resv);
    memcpy(out->table, request->table, sizeof out->table);
    out->notes_hash = d1wire_notes_hash(change->text[RESV_TEXT_NOTES - 1]);
    out->arrival_min = request->arrival_min;
    out->party = request->party;
    return true;
}

void d1_param_id(json_writer_t *writer, const uint8_t ident[D1_ID_BYTES]) {
    char text[D1_UUID_ROOM];
    size_t len = club_id_to_uuid_text(ident, text, sizeof text);
    json_w_string(writer, (core_str_t){text, len});
}

void d1_param_text(json_writer_t *writer, core_str_t text) {
    if (text.len == 0) {
        json_w_null(writer);
    } else {
        json_w_string(writer, text);
    }
}

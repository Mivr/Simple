#include <string.h>

#include "systems/club/books/closetool/src/closetool_device_args.h"

static const int32_t OPEN_END = 0x7FFFFFFF;

static bool add_complete(const closetool_device_args_t *wanted, core_buf_t *text) {
    if (!wanted->has_label) return closetool_required("label", text);
    if (wanted->vendor == 0) return closetool_required("vendor", text);
    if (wanted->register_kind == 0) return closetool_required("register", text);
    if (wanted->mirror == 0) return closetool_required("mirror", text);
    if (!wanted->serial.given) return closetool_required("serial", text);
    if (!wanted->has_from) return closetool_required("from_date", text);
    if (wanted->mirror == FISCAL_MIRROR_POS && !wanted->has_pos) {
        return closetool_fail(text, "pos_register: required with mirror pos.");
    }
    if (wanted->mirror == FISCAL_MIRROR_NONE && wanted->has_pos) return closetool_fail(text, "pos_register: not with mirror none.");
    if (wanted->mirror == FISCAL_MIRROR_POS && wanted->register_kind == SALES_REG_OTHER) {
        return closetool_fail(text, "mirror: pos only for register door or bar.");
    }
    return true;
}

static bool code_differs(const closetool_code_t *given, const char *held, uint8_t held_len) {
    return given->given && (given->len != held_len || memcmp(given->bytes, held, given->len) != 0);
}

static bool fixed_changed(const closetool_device_args_t *wanted, const fiscal_device_t *held) {
    if (wanted->vendor != 0 && wanted->vendor != held->vendor) return true;
    if (wanted->register_kind != 0 && wanted->register_kind != held->register_kind) return true;
    if (wanted->mirror != 0 && wanted->mirror != held->mirror) return true;
    return code_differs(&wanted->serial, held->serial, held->serial_len) ||
           code_differs(&wanted->memory, held->memory, held->memory_len);
}

static bool change_complete(const closetool_device_args_t *wanted, const fiscal_device_t *held, core_buf_t *text) {
    if (!wanted->has_label && !wanted->has_pos && !wanted->has_from && !wanted->has_to) {
        return closetool_fail(text, "device: give label, pos_register, from_date or to_date to change.");
    }
    if (fixed_changed(wanted, held)) {
        return closetool_fail(text, "Refused: serial, fiscal memory, vendor, mirror and register cannot change; add "
                                    "the device again from the first of a month. Nothing changed.");
    }
    if (wanted->has_pos && held->mirror != FISCAL_MIRROR_POS) return closetool_fail(text, "pos_register: not with mirror none.");
    return true;
}

static void put_code(char *bytes, uint8_t *len, const closetool_code_t *code) {
    if (!code->given) return;
    memset(bytes, 0, FISCAL_SERIAL_MAX);
    memcpy(bytes, code->bytes, code->len);
    *len = code->len;
}

static fiscal_device_t record_of(const closetool_run_t *run, const closetool_device_args_t *wanted) {
    fiscal_device_t record;
    const fiscal_device_t *held = wanted->device == 0 ? NULL : fiscal_device(run->fiscal, wanted->device);
    memset(&record, 0, sizeof record);
    if (held != NULL) record = *held;
    record.device = wanted->device;
    if (wanted->vendor != 0) record.vendor = wanted->vendor;
    if (wanted->register_kind != 0) record.register_kind = wanted->register_kind;
    if (wanted->mirror != 0) record.mirror = wanted->mirror;
    if (wanted->has_pos) record.pos_register = wanted->pos_register;
    if (wanted->has_from) record.from_day = wanted->from_day;
    if (wanted->has_to) record.to_day = wanted->to_day;
    if (wanted->has_label) {
        memset(record.label, 0, sizeof record.label);
        memcpy(record.label, wanted->label.ptr, wanted->label.len);
        record.label_len = (uint8_t)wanted->label.len;
    }
    put_code(record.serial, &record.serial_len, &wanted->serial);
    put_code(record.memory, &record.memory_len, &wanted->memory);
    return record;
}

static bool same_text(const char *left, uint8_t left_len, const char *right, uint8_t right_len) {
    return left_len == right_len && memcmp(left, right, left_len) == 0;
}

static bool days_overlap(const fiscal_device_t *left, const fiscal_device_t *right) {
    int32_t left_end = left->to_day == 0 ? OPEN_END : left->to_day;
    int32_t right_end = right->to_day == 0 ? OPEN_END : right->to_day;
    return left->from_day <= right_end && right->from_day <= left_end;
}

static bool refuse_clash(core_buf_t *text, const fiscal_device_t *record, const fiscal_device_t *other, uint8_t other_id) {
    if (same_text(record->label, record->label_len, other->label, other->label_len)) {
        closetool_put(text, "Refused: ");
        core_buf_put(text, record->label, record->label_len);
        closetool_put(text, " is already used by device ");
        core_buf_put_u64(text, other_id);
        return closetool_fail(text, "; nothing changed.");
    }
    closetool_put(text, "Refused: serial ");
    core_buf_put(text, record->serial, record->serial_len);
    closetool_put(text, " is device ");
    core_buf_put_u64(text, other_id);
    closetool_put(text, " on those days; set to_date on device ");
    core_buf_put_u64(text, other_id);
    return closetool_fail(text, " first. Nothing changed.");
}

static bool clash_free(const closetool_run_t *run, const fiscal_device_t *record, core_buf_t *text) {
    const fiscal_device_t *other;
    uint8_t other_id;
    for (other_id = 1; (other = fiscal_device(run->fiscal, other_id)) != NULL; other_id++) {
        if (other_id == record->device) continue;
        if (same_text(record->label, record->label_len, other->label, other->label_len)) {
            return refuse_clash(text, record, other, other_id);
        }
    }
    for (other_id = 1; (other = fiscal_device(run->fiscal, other_id)) != NULL; other_id++) {
        if (other_id == record->device || !same_text(record->serial, record->serial_len, other->serial, other->serial_len)) {
            continue;
        }
        if (days_overlap(record, other)) return refuse_clash(text, record, other, other_id);
    }
    return true;
}

static bool answer(closetool_run_t *run, const fiscal_device_t *record, closetool_result_t result, core_buf_t *text) {
    closetool_refusal_t refusal = {CLOSETOOL_OBJECT_DEVICE, result.reason, 0, record->device, 0, 0, 0};
    fiscal_device_t set;
    bool adding = record->device == 0;
    if (result.outcome == CLOSETOOL_NOT_RECORDED) return closetool_not_done(text, adding ? "added" : "changed");
    if (result.outcome == CLOSETOOL_REFUSED && result.reason == FISCAL_REJECT_BAD_DATE) {
        return closetool_fail(text, "Refused: to_date is before from_date; nothing changed.");
    }
    if (result.outcome == CLOSETOOL_REFUSED) return closetool_refuse(text, run, &refusal);
    if (result.outcome == CLOSETOOL_NO_FACT) {
        closetool_put_line(text, "Unchanged.");
    } else {
        if (!closetool_fact(run->ctx, &result, FISCAL_DEVICE_SET, &set, sizeof set)) set.device = record->device;
        refusal.device = set.device;
        closetool_put(text, adding ? "Added device " : "Changed device ");
        core_buf_put_u64(text, refusal.device);
        if (adding) core_buf_put_char(text, ' ');
        if (adding) closetool_put_device_label(text, run, refusal.device);
        closetool_put_line(text, ".");
    }
    closetool_put_device_line(text, run, refusal.device);
    core_buf_put_char(text, '\n');
    return true;
}

bool closetool_set_device(closetool_run_t *run, const json_value_t *args, core_buf_t *text) {
    closetool_device_args_t wanted;
    fiscal_device_t record;
    if (!closetool_read_device_args(run, args, &wanted, text)) return false;
    if (run->fiscal == NULL) return closetool_fail(text, "Not available: fiscal.");
    if (wanted.device == 0 && !add_complete(&wanted, text)) return false;
    if (wanted.device != 0 && !change_complete(&wanted, fiscal_device(run->fiscal, wanted.device), text)) return false;
    record = record_of(run, &wanted);
    if (!clash_free(run, &record, text)) return false;
    return answer(run, &record,
                  closetool_submit(run->ctx, FISCAL_PUT_DEVICE, &record, sizeof record, FISCAL_DEVICE_SET), text);
}

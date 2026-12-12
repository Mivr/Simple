#include "tools/parity/settle/src/settle_internal.h"

static void put_signed(core_buf_t *out, int64_t value) {
    if (value < 0) {
        core_buf_put_char(out, '-');
        core_buf_put_u64(out, (uint64_t)(-(value + 1)) + 1u);
        return;
    }
    core_buf_put_u64(out, (uint64_t)value);
}

static void put_why(core_buf_t *out, const settle_why *why) {
    if (why->forward) {
        core_buf_put_str(out, core_str_from_cstr("# settle "));
        core_buf_put_u64(out, why->moved.case_s);
        core_buf_put_str(out, core_str_from_cstr(" to "));
        core_buf_put_u64(out, why->moved.landed_s);
        core_buf_put_char(out, '\n');
    }
    if (!why->booted) return;
    core_buf_put_str(out, core_str_from_cstr("# boot "));
    core_buf_put_u64(out, why->lead.case_s);
    core_buf_put_str(out, core_str_from_cstr(" at "));
    core_buf_put_u64(out, why->lead.boot_s);
    core_buf_put_str(out, core_str_from_cstr(" rest to "));
    core_buf_put_u64(out, why->lead.rest_s);
    core_buf_put_char(out, '\n');
}

void settle_write_entry(core_buf_t *out, core_str_t head, const settle_pair *pair) {
    if (pair->explained) put_why(out, &pair->why);
    core_buf_put_str(out, head);
    core_buf_put_str(out, core_str_from_cstr("\nold "));
    core_buf_put_str(out, pair->old_text);
    core_buf_put_str(out, core_str_from_cstr("\nnew "));
    core_buf_put_str(out, pair->new_text);
    core_buf_put_char(out, '\n');
}

void settle_write_leftover(core_buf_t *out, core_str_t head, core_str_t reason, const settle_pair *pair) {
    core_buf_put_str(out, head);
    core_buf_put_str(out, core_str_from_cstr(": "));
    core_buf_put_str(out, reason);
    core_buf_put_char(out, '\n');
    core_buf_put_str(out, pair->old_line);
    core_buf_put_char(out, '\n');
    core_buf_put_str(out, pair->new_line);
    core_buf_put_char(out, '\n');
}

void settle_write_offsets(core_buf_t *out, core_str_t case_id, const settle_poll *poll) {
    for (uint32_t index = 0; index < poll->services && index < SETTLE_SERVICES; index++) {
        core_buf_put_str(out, core_str_from_cstr("# poll "));
        core_buf_put_str(out, case_id);
        core_buf_put_char(out, ' ');
        core_buf_put_str(out, poll->offset[index].service);
        core_buf_put_str(out, core_str_from_cstr(" offset "));
        put_signed(out, poll->offset[index].offset_us);
        core_buf_put_str(out, core_str_from_cstr(" us\n"));
    }
}

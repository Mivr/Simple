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

static void put_side(core_buf_t *out, const char *lead, bool present, core_str_t text) {
    core_buf_put_str(out, core_str_from_cstr(lead));
    core_buf_put_str(out, present ? text : core_str_from_cstr("none"));
    core_buf_put_char(out, '\n');
}

void settle_write_entry(core_buf_t *out, core_str_t head, const settle_pair *pair) {
    if (pair->explained) put_why(out, &pair->why);
    core_buf_put_str(out, head);
    core_buf_put_char(out, '\n');
    put_side(out, "old ", pair->has_old, pair->old_text);
    put_side(out, "new ", pair->has_new, pair->new_text);
}

void settle_write_cut(core_buf_t *out, core_str_t case_id, const settle_pair *cut) {
    settle_exchange item;
    if (!settle_exchange_of(cut->new_text, &item)) return;
    core_buf_put_str(out, core_str_from_cstr("# restart cut "));
    core_buf_put_str(out, case_id);
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, item.call);
    core_buf_put_str(out, core_str_from_cstr(" cut at the restart and retried with the same method and path\n"));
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
    for (uint32_t index = 0; index < poll->series && index < SETTLE_SERIES; index++) {
        core_buf_put_str(out, core_str_from_cstr("# poll "));
        core_buf_put_str(out, case_id);
        core_buf_put_char(out, ' ');
        core_buf_put_str(out, poll->offset[index].call);
        core_buf_put_str(out, core_str_from_cstr(" offset "));
        put_signed(out, poll->offset[index].offset_us);
        core_buf_put_str(out, core_str_from_cstr(" us\n"));
    }
}

void settle_write_repeat(core_buf_t *out, core_str_t case_id, const settle_pair *pair, core_str_t step) {
    core_buf_put_str(out, core_str_from_cstr("# unanswered-repeat "));
    core_buf_put_str(out, case_id);
    if (step.len > 0) {
        core_buf_put_str(out, core_str_from_cstr(" step "));
        core_buf_put_str(out, step);
        core_buf_put_str(out, core_str_from_cstr(": only the website's last successful pull and last failure differ beyond the known classes\n"));
        return;
    }
    core_buf_put_str(out, core_str_from_cstr(" new dump line "));
    core_buf_put_u64(out, pair->line);
    core_buf_put_str(out, core_str_from_cstr(": one unanswered poll on the new side, the same request as its neighbour\n"));
}

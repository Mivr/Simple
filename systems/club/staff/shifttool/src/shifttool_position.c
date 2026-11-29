#include <string.h>

#include "systems/club/staff/shifttool/src/shifttool_impl.h"

static const shifttool_names_t k_none = {NULL, 0};

static const char *const k_set[] = {"id", "name", "pay_cents"};
static const shifttool_names_t k_set_names = {k_set, sizeof k_set / sizeof k_set[0]};

static const char k_bad_name[] =
    "name must be 1 to 24 bytes of text without control characters or a bar, and no space at either end";

_Static_assert(SHIFTS_NAME_BYTES == 24, "the name text says 24 bytes");

bool shifttool_list_positions(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    shifttool_call_t c;
    size_t n = 0;
    uint8_t id;
    if (!shifttool_begin(ctx, args, &k_none, text, is_error, &c)) return shifttool_done(&c);
    for (id = 1; id <= SHIFTS_POSITIONS_CAP; id++) n += shifts_position(c.staff, id) != NULL ? 1u : 0u;
    shifttool_put_count(c.text, n, "position.", "positions.");
    core_buf_put_char(c.text, '\n');
    for (id = 1; id <= SHIFTS_POSITIONS_CAP; id++) {
        if (shifts_position(c.staff, id) != NULL) shifttool_put_position(&c, shifts_position(c.staff, id));
    }
    return shifttool_done(&c);
}

static bool name_ok(core_str_t name) {
    if (name.len == 0 || name.len > SHIFTS_NAME_BYTES || !shifttool_text_ok(name)) return false;
    if (memchr(name.ptr, '|', name.len) != NULL) return false;
    return name.ptr[0] != ' ' && name.ptr[name.len - 1u] != ' ';
}

static bool read_id(const shifttool_call_t *c, uint8_t *id) {
    const json_value_t *value = shifttool_arg(c, "id");
    uint64_t n = 0;
    *id = 0;
    if (value == NULL) return true;
    if (!json_get_u64(value, &n) || n == 0 || n > SHIFTS_POSITIONS_CAP) {
        return shifttool_fail(c, "id must be an integer from 1 to 32");
    }
    *id = (uint8_t)n;
    return shifts_position(c->staff, *id) != NULL || shifttool_fail(c, "id: no position with that id");
}

static bool read_name(const shifttool_call_t *c, core_str_t *name) {
    const json_value_t *value = shifttool_arg(c, "name");
    name->ptr = NULL;
    name->len = 0;
    if (value == NULL) return true;
    return (json_get_str(value, name) && name_ok(*name)) || shifttool_fail(c, k_bad_name);
}

static void fill(shifts_position_t *p, uint8_t id, core_str_t name, int32_t pay_cents) {
    memset(p, 0, sizeof *p);
    p->id = id;
    p->pay_cents = pay_cents;
    memcpy(p->name, name.ptr, name.len < SHIFTS_NAME_BYTES ? name.len : SHIFTS_NAME_BYTES);
}

static bool build(const shifttool_call_t *c, shifts_position_t *p, bool *send) {
    uint8_t id = 0;
    core_str_t name;
    bool pay_given = false;
    int32_t pay = SHIFTS_NO_PAY;
    if (!read_id(c, &id) || !read_name(c, &name) || !shifttool_read_pay(c, "pay_cents", &pay_given, &pay)) return false;
    if (id == 0 && name.len == 0) return shifttool_fail(c, "give name, or id");
    if (id != 0 && name.len == 0 && !pay_given) return shifttool_fail(c, "give name or pay_cents to change");
    if (id == 0) id = shifts_position_by_name(c->staff, name);
    *send = id == 0 || pay_given || shifttool_given(c, "id");
    if (id == 0) {
        fill(p, 0, name, pay);
        return true;
    }
    *p = *shifts_position(c->staff, id);
    if (shifttool_given(c, "id") && name.len != 0) fill(p, id, name, p->pay_cents);
    if (pay_given) p->pay_cents = pay;
    return true;
}

static void put_result(shifttool_call_t *c, const shifts_position_t *sent, shifttool_outcome_t outcome) {
    shifts_position_t got = *sent;
    const shifts_position_t *now;
    const char *head;
    if (outcome == SHIFTTOOL_CHANGED && !shifttool_fact(c, SHIFTS_POSITION_SET, &got, sizeof got)) got = *sent;
    now = shifts_position(c->staff, got.id);
    if (now == NULL) now = &got;
    head = "Unchanged: position ";
    if (outcome == SHIFTTOOL_CHANGED) head = sent->id == 0 ? "Added position " : "Changed position ";
    shifttool_put(c->text, head);
    shifttool_put_field(c->text, now->name, sizeof now->name);
    shifttool_put(c->text, " (id ");
    core_buf_put_u64(c->text, now->id);
    shifttool_line(c, ").");
    shifttool_put_position(c, now);
}

bool shifttool_set_position(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    shifttool_call_t c;
    shifts_position_t p;
    bool send = true;
    shifttool_outcome_t outcome = SHIFTTOOL_UNCHANGED;
    if (!shifttool_begin(ctx, args, &k_set_names, text, is_error, &c)) return shifttool_done(&c);
    if (!build(&c, &p, &send)) return shifttool_done(&c);
    if (send) outcome = shifttool_submit(&c, SHIFTS_PUT_POSITION, &p, sizeof p);
    if (outcome == SHIFTTOOL_REFUSED || outcome == SHIFTTOOL_NOT_RECORDED) {
        shifttool_answer_failure(&c, outcome);
        return shifttool_done(&c);
    }
    put_result(&c, &p, outcome);
    shifttool_put_warning(&c);
    return shifttool_done(&c);
}

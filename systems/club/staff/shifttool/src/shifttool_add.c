#include <string.h>

#include "systems/club/staff/shifttool/src/shifttool_impl.h"

typedef struct {
    shifts_event_t ev;
    uint8_t position;
    uint8_t slot;
    uint32_t person;
    shifttool_extras_t x;
} add_args_t;

static const char *const k_add[] = {"event_id",   "date",      "position", "person",
                                    "start_time", "end_time", "pay_cents", "note"};
static const shifttool_names_t k_add_names = {k_add, sizeof k_add / sizeof k_add[0]};

static const char *const k_remove[] = {"event_id", "date", "position", "slot"};
static const shifttool_names_t k_remove_names = {k_remove, sizeof k_remove / sizeof k_remove[0]};

static bool read_add(shifttool_call_t *c, add_args_t *a) {
    memset(a, 0, sizeof *a);
    if (!shifttool_read_event(c, &a->ev) || !shifttool_read_position(c, true, &a->position)) return false;
    return shifttool_read_person(c, false, &a->person) && shifttool_read_extras(c, &a->x);
}

static void default_offsets(const shifttool_call_t *c, const add_args_t *a, shifts_shift_t *out) {
    const shifts_series_t *d = shifts_defaults(c->staff, a->ev.series);
    size_t i;
    memset(out, 0, sizeof *out);
    if (a->ev.state != SHIFTS_STATE_PLANNED || d == NULL || a->ev.start_utc < d->since_utc) return;
    for (i = 0; i < d->n_lines && i < SHIFTS_LINES_CAP; i++) {
        if (d->line[i].position != a->position) continue;
        out->start_offset = d->line[i].start_offset;
        out->end_offset = d->line[i].end_offset;
        return;
    }
}

static bool build_add(const shifttool_call_t *c, const add_args_t *a, shifts_put_t *put) {
    shifts_shift_t current;
    default_offsets(c, a, &current);
    memset(put, 0, sizeof *put);
    memcpy(put->event, a->ev.id, CLUB_ID_BYTES);
    put->position = a->position;
    put->person = a->person;
    return shifttool_offsets(c, &a->ev, &a->x, &current, put);
}

static void put_added(shifttool_call_t *c, add_args_t *a) {
    shifts_row_set_t row;
    memset(&row, 0, sizeof row);
    if (shifttool_fact(c, SHIFTS_ROW_SET, &row, sizeof row)) a->slot = row.row.slot;
    shifttool_put(c->text, "Added ");
    shifttool_put_key(c, a->position, a->slot);
    shifttool_line(c, ".");
}

bool shifttool_add_shift(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    shifttool_call_t c;
    add_args_t a;
    shifts_put_t put;
    shifttool_outcome_t outcome;
    if (!shifttool_begin(ctx, args, &k_add_names, text, is_error, &c)) return shifttool_done(&c);
    if (!read_add(&c, &a) || !build_add(&c, &a, &put)) return shifttool_done(&c);
    if (!shifttool_note_room(&c, &a.ev, a.position, 0, &a.x)) return shifttool_done(&c);
    outcome = shifttool_submit(&c, SHIFTS_ADD, &put, sizeof put);
    if (outcome != SHIFTTOOL_CHANGED) {
        shifttool_answer_failure(&c, outcome == SHIFTTOOL_UNCHANGED ? SHIFTTOOL_NOT_RECORDED : outcome);
        return shifttool_done(&c);
    }
    put_added(&c, &a);
    if (a.slot != 0) shifttool_note(&c, &a.ev, a.position, a.slot, &a.x);
    shifttool_finish_event(&c, &a.ev, a.position, a.person == 0 ? 0 : a.slot);
    return shifttool_done(&c);
}

static bool read_remove(shifttool_call_t *c, add_args_t *a) {
    memset(a, 0, sizeof *a);
    if (!shifttool_read_event(c, &a->ev) || !shifttool_read_position(c, true, &a->position)) return false;
    if (!shifttool_read_slot(c, &a->slot)) return false;
    if (a->slot == 0) a->slot = shifttool_open_slot(c, &a->ev, a->position, true);
    return a->slot != 0 || shifttool_no_open(c, a->position);
}

bool shifttool_remove_shift(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    shifttool_call_t c;
    add_args_t a;
    shifts_key_t key;
    shifttool_outcome_t outcome;
    if (!shifttool_begin(ctx, args, &k_remove_names, text, is_error, &c)) return shifttool_done(&c);
    if (!read_remove(&c, &a)) return shifttool_done(&c);
    memset(&key, 0, sizeof key);
    memcpy(key.event, a.ev.id, CLUB_ID_BYTES);
    key.position = a.position;
    key.slot = a.slot;
    outcome = shifttool_submit(&c, SHIFTS_REMOVE, &key, sizeof key);
    if (outcome != SHIFTTOOL_CHANGED) {
        shifttool_answer_failure(&c, outcome == SHIFTTOOL_UNCHANGED ? SHIFTTOOL_NOT_RECORDED : outcome);
        return shifttool_done(&c);
    }
    shifttool_put(c.text, "Removed ");
    shifttool_put_key(&c, a.position, a.slot);
    shifttool_line(&c, ".");
    shifttool_finish_event(&c, &a.ev, a.position, 0);
    return shifttool_done(&c);
}

#include "systems/front/notify/alerts/tests/alerts_model.h"

#include <string.h>

enum { MODEL_ALREADY_DONE = 255, MODEL_KINDS = 12, MODEL_POOL = 131072, MODEL_SURROGATE_LOW = 0xD800, MODEL_SURROGATE_HIGH = 0xDFFF };

static const uint16_t model_kinds[MODEL_KINDS] = {0x0601, 0x0602, 0x0603, 0x0C01, 0x0C02, 0x0D01,
                                                  0x0E01, 0x1001, 0x1002, 0x1003, 0x1004, 0x1005};

static uint32_t model_limit(const model_list *list) {
    uint32_t held = list->count < NOTIFY_CAP ? list->count : NOTIFY_CAP;
    return held < list->touched ? held : list->touched;
}

static void model_bump(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

static bool model_known(uint16_t kind) {
    for (uint32_t place = 0; place < MODEL_KINDS; place++) {
        if (model_kinds[place] == kind) return true;
    }
    return false;
}

static uint32_t model_lead_length(uint8_t lead) {
    if (lead < 0x80) return 1;
    if (lead >= 0xC2 && lead <= 0xDF) return 2;
    if (lead >= 0xE0 && lead <= 0xEF) return 3;
    return (lead >= 0xF0 && lead <= 0xF4) ? 4u : 0u;
}

static bool model_point_ok(uint32_t length, uint32_t point) {
    if (length == 3) return point >= 0x800u && (point < MODEL_SURROGATE_LOW || point > MODEL_SURROGATE_HIGH);
    if (length == 4) return point >= 0x10000u && point <= 0x10FFFFu;
    return true;
}

static uint32_t model_sequence(const unsigned char *bytes, uint32_t available) {
    uint32_t length = model_lead_length(bytes[0]);
    uint32_t point;
    if (length == 0 || length > available) return 0;
    point = length == 1 ? bytes[0] : (bytes[0] & (0xFFu >> (length + 1u)));
    for (uint32_t place = 1; place < length; place++) {
        if ((bytes[place] & 0xC0u) != 0x80u) return 0;
        point = (point << 6) | (bytes[place] & 0x3Fu);
    }
    return model_point_ok(length, point) ? length : 0u;
}

static bool model_title_ok(const unsigned char *title, uint32_t length) {
    uint32_t place = 0;
    if (length < 1u || length > MODEL_TITLE) return false;
    while (place < length) {
        uint32_t step;
        if (title[place] < 0x20 || title[place] == 0x7F) return false;
        step = model_sequence(title + place, length - place);
        if (step == 0) return false;
        place += step;
    }
    return true;
}

static bool model_fields_ok(const notify_raise *raise, const char *title, uint32_t title_bytes) {
    uint8_t zero[NOTIFY_SUBJECT_BYTES] = {0};
    if (!model_known(raise->kind) || raise->night < 0) return false;
    if (memcmp(raise->subject, zero, sizeof zero) == 0) return false;
    return model_title_ok((const unsigned char *)title, title_bytes);
}

static bool model_same_subject(const uint8_t *left, const uint8_t *right) {
    for (uint32_t place = 0; place < NOTIFY_SUBJECT_BYTES; place++) {
        if (left[place] != right[place]) return false;
    }
    return true;
}

static const model_entry *model_find(const model_list *list, uint16_t kind, const uint8_t *subject) {
    for (uint32_t place = 0; place < model_limit(list); place++) {
        const model_entry *entry = &list->entry[place];
        if (entry->kind == kind && model_same_subject(entry->subject, subject) && entry->state != 0u) {
            return entry;
        }
    }
    return NULL;
}

static void model_push(model_output *out, uint16_t kind, const void *fixed, uint32_t fixed_bytes) {
    model_record *record = &out->record[out->count++];
    record->kind = kind;
    record->length = fixed_bytes;
    memcpy(record->bytes, fixed, fixed_bytes);
}

static void model_push_tail(model_output *out, const char *tail, uint32_t tail_bytes) {
    model_record *record = &out->record[out->count - 1u];
    if (tail_bytes > 0u) memcpy(record->bytes + record->length, tail, tail_bytes);
    record->length += tail_bytes;
}

static void model_opened(model_output *out, const notify_opened *opened, const char *title) {
    model_push(out, NOTIFY_OPENED, opened, sizeof *opened);
    model_push_tail(out, title, opened->title_bytes);
}

static void model_reject(model_output *out, const notify_raise *raise, uint8_t reason) {
    notify_rejected rejected = {.kind = raise->kind, .reason = reason};
    memcpy(rejected.subject, raise->subject, sizeof rejected.subject);
    model_push(out, NOTIFY_REJECTED, &rejected, sizeof rejected);
}

void alerts_model_clear(model_list *list) {
    memset(list, 0, sizeof *list);
}

static bool model_raise_allowed(const model_list *list, const model_raise_in *input, model_output *out) {
    const notify_raise *raise = input->raise;
    if (!model_fields_ok(raise, input->title, input->title_bytes)) {
        model_reject(out, raise, NOTIFY_REJECT_BAD_FIELD);
        return false;
    }
    if (model_find(list, raise->kind, raise->subject) == NULL && list->count >= NOTIFY_CAP) {
        model_reject(out, raise, NOTIFY_REJECT_LIST_FULL);
        return false;
    }
    return true;
}

void alerts_model_raise(const model_list *list, const model_raise_in *input, model_output *out) {
    const notify_raise *raise = input->raise;
    const model_entry *existing;
    notify_opened opened = {.kind = raise->kind, .title_bytes = (uint16_t)input->title_bytes, .night = raise->night,
                            .amount_cents = raise->amount_cents};
    out->count = 0;
    if (raise->kind < NOTIFY_KIND_FIRST || raise->kind > NOTIFY_KIND_LAST) return;
    memcpy(opened.subject, raise->subject, sizeof opened.subject);
    if (!model_raise_allowed(list, input, out)) return;
    existing = model_find(list, raise->kind, raise->subject);
    if (existing != NULL) {
        opened.title_bytes = existing->title_bytes;
        opened.night = existing->night;
        opened.amount_cents = existing->amount;
    }
    model_opened(out, &opened, existing != NULL ? existing->title : input->title);
}

static uint32_t model_room(const model_list *list) {
    return list->note_used >= MODEL_POOL ? 0u : MODEL_POOL - list->note_used;
}

static uint8_t model_mark_problem(const model_list *list, const model_mark_in *input) {
    const notify_mark_done *mark = input->mark;
    const model_entry *entry;
    if (mark->notification < 1u || mark->notification > NOTIFY_CAP || mark->call.ticket.person == 0u) {
        return NOTIFY_REJECT_BAD_FIELD;
    }
    if (input->note_bytes > MODEL_NOTE) return NOTIFY_REJECT_BAD_FIELD;
    if (mark->notification > list->count) return NOTIFY_REJECT_UNKNOWN;
    entry = &list->entry[mark->notification - 1u];
    if (entry->state != ALERTS_STATE_OPEN && entry->state != ALERTS_STATE_DONE) return NOTIFY_REJECT_UNKNOWN;
    if (entry->state == ALERTS_STATE_DONE) return MODEL_ALREADY_DONE;
    return input->note_bytes > model_room(list) ? NOTIFY_REJECT_NOTES_FULL : 0u;
}

static void model_answer(model_output *out, const model_mark_in *input, uint8_t outcome, uint8_t reason) {
    uint32_t notification = input->mark->notification;
    notify_answered answered = {.call = input->mark->call, .notification = notification <= NOTIFY_CAP ? notification : 0u,
                                .outcome = outcome, .reason = reason, .note_given = input->mark->note_bytes > 0u};
    model_push(out, NOTIFY_ANSWERED, &answered, sizeof answered);
}

void alerts_model_mark(const model_list *list, const model_mark_in *input, model_output *out) {
    uint8_t problem = model_mark_problem(list, input);
    notify_done done = {.notification = input->mark->notification, .person = input->mark->call.ticket.person,
                        .note_bytes = (uint16_t)input->note_bytes};
    notify_refused refused = {.notification = input->mark->notification, .request = NOTIFY_REQUEST_MARK_DONE,
                              .reason = problem};
    out->count = 0;
    if (problem == MODEL_ALREADY_DONE) {
        model_answer(out, input, NOTIFY_OUTCOME_UNCHANGED, 0);
    } else if (problem != 0u) {
        model_push(out, NOTIFY_REFUSED, &refused, sizeof refused);
        model_answer(out, input, NOTIFY_OUTCOME_REFUSED, problem);
    } else {
        model_push(out, NOTIFY_DONE, &done, sizeof done);
        model_push_tail(out, input->note, input->note_bytes);
        model_answer(out, input, NOTIFY_OUTCOME_CHANGED, 0);
    }
}

static int64_t model_seconds(int64_t time_us) {
    return time_us == INT64_MIN ? 0 : time_us / 1000000;
}

static void model_fold_opened(model_list *list, const model_record *record, int64_t time_us) {
    notify_opened opened;
    const char *title = (const char *)record->bytes + sizeof opened;
    uint32_t tail_bytes = record->length - (uint32_t)sizeof opened;
    notify_raise as_raise;
    model_entry *entry;
    memcpy(&opened, record->bytes, sizeof opened);
    as_raise = (notify_raise){.kind = opened.kind, .night = opened.night};
    memcpy(as_raise.subject, opened.subject, sizeof as_raise.subject);
    if (list->count >= NOTIFY_CAP || tail_bytes != opened.title_bytes || !model_fields_ok(&as_raise, title, tail_bytes) ||
        model_find(list, opened.kind, opened.subject) != NULL) {
        model_bump(&list->ignored);
        return;
    }
    if (list->count >= list->touched) list->touched = list->count + 1u;
    entry = &list->entry[list->count++];
    memset(entry, 0, sizeof *entry);
    entry->kind = opened.kind;
    memcpy(entry->subject, opened.subject, sizeof entry->subject);
    memcpy(entry->title, title, tail_bytes);
    entry->title_bytes = (uint8_t)tail_bytes;
    entry->night = opened.night;
    entry->amount = opened.amount_cents;
    entry->state = ALERTS_STATE_OPEN;
    entry->raised = model_seconds(time_us);
    list->open++;
}

static void model_keep_note(model_list *list, model_entry *entry, const model_record *record) {
    notify_done done;
    uint32_t tail_bytes = record->length - (uint32_t)sizeof done;
    memcpy(&done, record->bytes, sizeof done);
    if (done.note_bytes == 0u) return;
    if (done.note_bytes > MODEL_NOTE || tail_bytes != done.note_bytes || list->note_used > MODEL_POOL ||
        done.note_bytes > MODEL_POOL - list->note_used) {
        model_bump(&list->ignored);
        return;
    }
    memcpy(entry->note, record->bytes + sizeof done, done.note_bytes);
    entry->note_bytes = done.note_bytes;
    list->note_used += done.note_bytes;
}

static void model_fold_done(model_list *list, const model_record *record, int64_t time_us) {
    notify_done done;
    model_entry *entry;
    memcpy(&done, record->bytes, sizeof done);
    if (done.notification < 1u || done.notification > list->count || done.notification > NOTIFY_CAP ||
        list->entry[done.notification - 1u].state != ALERTS_STATE_OPEN) {
        model_bump(&list->ignored);
        return;
    }
    entry = &list->entry[done.notification - 1u];
    entry->state = ALERTS_STATE_DONE;
    entry->done_by = done.person;
    entry->done_at = model_seconds(time_us);
    if (list->open > 0u) list->open--;
    model_keep_note(list, entry, record);
}

void alerts_model_fold(model_list *list, const model_record *record, int64_t time_us) {
    if (record->kind == NOTIFY_OPENED) model_fold_opened(list, record, time_us);
    if (record->kind == NOTIFY_DONE) model_fold_done(list, record, time_us);
    if (record->kind == NOTIFY_REJECTED) model_bump(&list->rejected);
    if (record->kind == NOTIFY_REFUSED) model_bump(&list->refused);
}

static bool model_same_text(core_str_t actual, const char *expected, uint32_t length) {
    return actual.len == length && (length == 0u || memcmp(actual.ptr, expected, length) == 0);
}

static bool model_same_fields(const model_entry *entry, const alerts_record *record) {
    if (record->kind != entry->kind || record->state != entry->state) return false;
    if (memcmp(record->subject, entry->subject, sizeof entry->subject) != 0) return false;
    return record->night == entry->night && record->amount_cents == entry->amount;
}

static bool model_same_marks(const model_entry *entry, const alerts_record *record) {
    return record->done_by == entry->done_by && record->raised_utc == entry->raised && record->done_utc == entry->done_at;
}

static bool model_same_entry(const model_entry *entry, const alerts_list *actual, uint32_t notification) {
    const alerts_record *record = alerts_get(actual, notification);
    if (record == NULL || !model_same_fields(entry, record) || !model_same_marks(entry, record)) return false;
    if (!model_same_text(alerts_title(record), entry->title, entry->title_bytes)) return false;
    return model_same_text(alerts_note(actual, notification), entry->note, entry->note_bytes);
}

bool alerts_model_same(const model_list *list, const alerts_list *actual) {
    if (list->count != actual->n_records || list->open != actual->n_open || list->rejected != actual->n_rejected) return false;
    if (list->refused != actual->n_refused || list->ignored != actual->n_ignored || list->note_used != actual->note_used) {
        return false;
    }
    for (uint32_t place = 0; place < model_limit(list); place++) {
        if (!model_same_entry(&list->entry[place], actual, place + 1u)) return false;
    }
    return true;
}

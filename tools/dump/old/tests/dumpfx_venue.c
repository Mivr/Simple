#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/feedback/requests/requests.h"
#include "systems/club/staff/contracts/contracts.h"
#include "systems/club/staff/shifts/shifts.h"
#include "tools/dump/old/tests/dumpfx.h"

enum { ID_BYTES = 16, DAY_S = 86400, SHIFT_S = 28800, BASE_TYPE_FEEDBACK = 3, BASE_TYPE_STAFF = 6 };

static shifts_slice_t shifts_state;
static contracts_slice_t contracts_state;
static requests_slice_t requests_list_state;
static requests_bodies_t requests_bodies_state;
static requests_comments_t requests_comments_state;
static requests_history_t requests_history_state;
static bool cut_texts;

static const ev_type_t *find_row(const ev_type_t *rows, size_t count, uint16_t type) {
    for (size_t index = 0; index < count; index++) {
        if (rows[index].id == type) return &rows[index];
    }
    return NULL;
}

const ev_type_t *fx_venue_row(uint16_t type) {
    if (type >> 8 == BASE_TYPE_FEEDBACK) return requests_row(type);
    if (type >> 8 != BASE_TYPE_STAFF) return NULL;
    const ev_type_t *row = find_row(shifts_types, shifts_n_types, type);
    return row != NULL ? row : find_row(contracts_types, contracts_n_types, type);
}

bool fx_venue_type(uint16_t type) {
    return type >> 8 == BASE_TYPE_FEEDBACK || type >> 8 == BASE_TYPE_STAFF;
}

void fx_venue_fold(const ev_t *event) {
    shifts_fold(&shifts_state, event);
    contracts_fold(&contracts_state, event);
    requests_fold_list(&requests_list_state, event);
    requests_fold_bodies(&requests_bodies_state, event);
    requests_fold_comments(&requests_comments_state, event);
    requests_fold_history(&requests_history_state, event);
}

void fx_venue_reset(void) {
    memset(&shifts_state, 0, sizeof shifts_state);
    memset(&contracts_state, 0, sizeof contracts_state);
    memset(&requests_list_state, 0, sizeof requests_list_state);
    memset(&requests_bodies_state, 0, sizeof requests_bodies_state);
    memset(&requests_comments_state, 0, sizeof requests_comments_state);
    memset(&requests_history_state, 0, sizeof requests_history_state);
    cut_texts = false;
}

const void *fx_venue_slice(uint8_t slice, size_t *bytes) {
    switch (slice) {
    case SHIFTS_SLICE: *bytes = sizeof shifts_state; return &shifts_state;
    case CONTRACTS_SLICE: *bytes = sizeof contracts_state; return &contracts_state;
    case REQUESTS_SLICE_LIST: *bytes = sizeof requests_list_state; return &requests_list_state;
    case REQUESTS_SLICE_BODIES: *bytes = sizeof requests_bodies_state; return &requests_bodies_state;
    case REQUESTS_SLICE_COMMENTS: *bytes = sizeof requests_comments_state; return &requests_comments_state;
    case REQUESTS_SLICE_HISTORY: *bytes = sizeof requests_history_state; return &requests_history_state;
    default: return NULL;
    }
}

static void fill_id(uint8_t identifier[ID_BYTES], unsigned number) {
    memset(identifier, 0, ID_BYTES);
    identifier[0] = 0xa5;
    identifier[ID_BYTES - 1u] = (uint8_t)number;
}

static void copy_text(char *into, size_t capacity, const char *from) {
    size_t length = strlen(from);
    memcpy(into, from, length < capacity ? length : capacity);
}

void fx_position(uint8_t number, int32_t pay_cents, const char *name) {
    shifts_position_t payload;
    memset(&payload, 0, sizeof payload);
    payload.id = number;
    payload.pay_cents = pay_cents;
    copy_text(payload.name, sizeof payload.name, name);
    fx_fact(SHIFTS_POSITION_SET, &payload, sizeof payload);
}

void fx_defaults(unsigned series, int64_t since, uint8_t lines) {
    shifts_stage_t stage;
    shifts_commit_t commit;
    memset(&stage, 0, sizeof stage);
    memset(&commit, 0, sizeof commit);
    fill_id(stage.series, series);
    stage.n = lines;
    stage.total = lines;
    for (uint8_t index = 0; index < lines; index++) {
        stage.line[index] = (shifts_line_t){(uint8_t)(index + 1u), 2, (int16_t)(-30 * index), (int16_t)(60 + index)};
    }
    fill_id(commit.series, series);
    commit.since_utc = since;
    commit.total = lines;
    fx_fact(SHIFTS_DEFAULTS_STAGED, &stage, sizeof stage);
    fx_fact(SHIFTS_DEFAULTS_SET, &commit, sizeof commit);
}

void fx_shift_row(unsigned event, uint8_t position, uint8_t slot, uint32_t person) {
    shifts_row_set_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.event, event);
    payload.row = (shifts_row_t){position, slot, SHIFTS_ROW_ADDED, 0, person, -15, 90, 2500};
    fx_fact(SHIFTS_ROW_SET, &payload, sizeof payload);
}

void fx_shift_note(unsigned event, uint8_t position, uint8_t slot, const char *text) {
    shifts_note_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.event, event);
    payload.position = position;
    payload.slot = slot;
    copy_text(payload.text, sizeof payload.text, text);
    fx_fact(SHIFTS_NOTE_SET, &payload, sizeof payload);
}

void fx_shift_freeze(unsigned event, unsigned series, int64_t start) {
    shifts_frozen_t payload;
    fill_id(payload.event, event);
    fill_id(payload.series, series);
    payload.start_utc = start;
    payload.end_utc = start + 3600;
    fx_fact(SHIFTS_EVENT_FROZEN, &payload, sizeof payload);
}

void fx_shifts_rejected(unsigned event) {
    shifts_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.id, event);
    payload.command = SHIFTS_ASSIGN;
    payload.reason = SHIFTS_REJECT_NO_EVENT;
    fx_fact(SHIFTS_REJECTED, &payload, sizeof payload);
}

void fx_contract(uint16_t number, uint8_t kind, uint32_t person) {
    contracts_contract_t payload;
    memset(&payload, 0, sizeof payload);
    payload.contract = number;
    payload.kind = kind;
    payload.person = person;
    payload.start_day = FX_FIRST_DAY - 100;
    payload.daily_minutes = CONTRACTS_FULL_TIME_MINUTES;
    payload.break_minutes = 30;
    payload.register_day = FX_FIRST_DAY - 120;
    payload.medical_day = FX_FIRST_DAY - 110;
    payload.position = 1;
    fx_fact(CONTRACTS_CONTRACT_SET, &payload, sizeof payload);
}

void fx_role(uint8_t position, uint8_t role) {
    contracts_role_t payload;
    memset(&payload, 0, sizeof payload);
    payload.position = position;
    payload.role = role;
    fx_fact(CONTRACTS_ROLE_SET, &payload, sizeof payload);
}

void fx_planned(int32_t month, uint16_t index, uint32_t person) {
    contracts_planned_t payload;
    memset(&payload, 0, sizeof payload);
    payload.month_day = month;
    payload.index = index;
    payload.count = 1;
    payload.rows[0].start_utc = (int64_t)FX_FIRST_NIGHT + (int64_t)index * DAY_S;
    payload.rows[0].end_utc = payload.rows[0].start_utc + SHIFT_S;
    payload.rows[0].person = person;
    payload.rows[0].position = 1;
    payload.rows[0].slot = 1;
    payload.rows[0].event_first = index + 1u;
    fx_fact(CONTRACTS_PLANNED_SET, &payload, sizeof payload);
}

void fx_approval(int32_t month, uint32_t shifts, int64_t decided) {
    contracts_approval_t payload;
    memset(&payload, 0, sizeof payload);
    payload.month_day = month;
    payload.person = 1;
    payload.decided_utc = decided;
    payload.shifts = shifts;
    payload.minutes = shifts * 450u;
    payload.hash = 0x1234567890abcdefull;
    payload.late = eutime_local_day(decided, CLUB_UTC_OFFSET_S) >= month ? 1u : 0u;
    fx_fact(CONTRACTS_APPROVED, &payload, sizeof payload);
}

void fx_contracts_rejected(uint32_t contract) {
    contracts_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    payload.id = contract;
    payload.command = 1;
    payload.reason = CONTRACTS_REJECT_BAD_FIELD;
    fx_fact(CONTRACTS_REJECTED, &payload, sizeof payload);
}

void fx_cut_texts(bool cut) {
    cut_texts = cut;
}

static void text_parts(uint16_t type, uint8_t field, uint32_t owner, const char *words) {
    core_str_t text = {words, strlen(words)};
    size_t count = textparts_count(text);
    for (size_t index = 0; index < count && (!cut_texts || index + 1u < count); index++) {
        textparts_part_t part;
        memset(&part, 0, sizeof part);
        textparts_make(text, index, &part);
        club_id_from_u32(part.owner, owner);
        part.field = field;
        fx_fact(type, &part, sizeof part);
    }
}

void fx_request_open(unsigned number, uint32_t author, const char *title, const char *body) {
    requests_open_t payload;
    memset(&payload, 0, sizeof payload);
    payload.at = (int64_t)FX_FIRST_NIGHT + number;
    payload.id = number;
    payload.author = author;
    payload.title_len = (uint16_t)strlen(title);
    payload.body_len = (uint16_t)strlen(body);
    payload.kind = REQUESTS_FEATURE;
    fx_fact(REQUESTS_OPENED, &payload, sizeof payload);
    text_parts(REQUESTS_TITLE_PART, REQUESTS_FIELD_TITLE, number, title);
    text_parts(REQUESTS_BODY_PART, REQUESTS_FIELD_BODY, number, body);
}

void fx_request_retitle(unsigned number, uint32_t person, const char *title) {
    requests_edit_t payload;
    memset(&payload, 0, sizeof payload);
    payload.at = (int64_t)FX_FIRST_NIGHT + 100;
    payload.request = number;
    payload.by = person;
    payload.title_len = (uint16_t)strlen(title);
    payload.edits = REQUESTS_EDITS_TITLE;
    fx_fact(REQUESTS_EDITED, &payload, sizeof payload);
    text_parts(REQUESTS_TITLE_PART, REQUESTS_FIELD_TITLE, number, title);
}

void fx_request_status(unsigned number, uint8_t from, uint8_t status, const char *note) {
    requests_status_t payload;
    memset(&payload, 0, sizeof payload);
    payload.at = (int64_t)FX_FIRST_NIGHT + 200;
    payload.request = number;
    payload.by = 7;
    payload.status = status;
    payload.from = from;
    payload.note_len = (uint8_t)strlen(note);
    copy_text(payload.note, sizeof payload.note, note);
    fx_fact(REQUESTS_STATUS_SET, &payload, sizeof payload);
}

void fx_request_comment(unsigned number, unsigned request, const char *text) {
    requests_comment_t payload;
    memset(&payload, 0, sizeof payload);
    payload.at = (int64_t)FX_FIRST_NIGHT + 300;
    payload.id = number;
    payload.request = request;
    payload.author = 5;
    payload.len = (uint16_t)strlen(text);
    fx_fact(REQUESTS_COMMENTED, &payload, sizeof payload);
    text_parts(REQUESTS_COMMENT_PART, REQUESTS_FIELD_COMMENT, number, text);
}

void fx_feedback_rejected(uint32_t subject) {
    requests_rejected_t payload = {subject, REQUESTS_OPEN, REQUESTS_REJECT_NOBODY, 0};
    fx_fact(REQUESTS_REJECTED, &payload, sizeof payload);
}

#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "tools/convert/venue/old/old_feedback.h"
#include "tools/convert/venue/old/old_staff.h"
#include "tools/dump/new/fixture/dumpfixture.h"

enum {
    ID_BYTES = 16,
    DAY_S = 86400,
    SHIFT_S = 28800,
    FIRST_DAY = 20787,
    MONTH_ONE = 20788,
    MONTH_TWO = 20819,
    MONTH_THREE = 20850,
    KIND_FEATURE = 1,
    KIND_BUG = 2,
    STATUS_NEW = 1,
    STATUS_ACCEPTED = 2,
    STATUS_DUPLICATE = 7,
    REJECT_UNKNOWN = 4,
    COMMAND_OPEN = 0x0300,
    SHIFTS_COMMAND = 0x0603,
    SHIFTS_REASON_NO_EVENT = 7,
    CONTRACTS_COMMAND = 0x0611,
    CONTRACTS_REASON_BAD_FIELD = 1,
    ROW_ADDED = 1,
    KIND_FULL_TIME = 2,
    DECIDED_LATER = 3 * DAY_S,
    FULL_TIME = 480,
    NOTIFY_OLD_OPENED = 0x0BF0,
    NOTIFY_NEW_OPENED_BYTES = 32,
    SUBJECT_AT = 16
};

static void identity(uint8_t bytes[ID_BYTES], unsigned number) {
    memset(bytes, 0, ID_BYTES);
    bytes[0] = 0xa5;
    bytes[ID_BYTES - 1u] = (uint8_t)number;
}

static void copy_text(char *into, size_t capacity, const char *from) {
    size_t length = strlen(from);
    memcpy(into, from, length < capacity ? length : capacity);
}

static void owner_of(uint8_t owner[OLD_REQUESTS_OWNER_BYTES], uint32_t number) {
    memset(owner, 0, OLD_REQUESTS_OWNER_BYTES);
    for (uint32_t index = 0; index < 4; index++) owner[index] = (uint8_t)(number >> (8u * index));
}

static void parts(uint16_t type, uint8_t field, uint32_t number, const char *words) {
    core_str_t text = {words, strlen(words)};
    size_t count = textparts_count(text);
    for (size_t index = 0; index < count; index++) {
        textparts_part_t part;
        memset(&part, 0, sizeof part);
        textparts_make(text, index, &part);
        owner_of(part.owner, number);
        part.field = field;
        fixture_fact(type, &part, sizeof part);
    }
}

typedef struct {
    const char *title;
    const char *body;
} request_words;

static void open_request(unsigned number, uint32_t author, uint8_t kind, request_words words) {
    old_requests_open_t payload;
    memset(&payload, 0, sizeof payload);
    payload.at_utc = (int64_t)FIXTURE_FIRST_TIME + number;
    payload.request_id = number;
    payload.author = author;
    payload.title_len = (uint16_t)strlen(words.title);
    payload.body_len = (uint16_t)strlen(words.body);
    payload.kind = kind;
    fixture_fact(OLD_REQUESTS_OPENED, &payload, sizeof payload);
    parts(OLD_REQUESTS_TITLE_PART, OLD_REQUESTS_FIELD_TITLE, number, words.title);
    parts(OLD_REQUESTS_BODY_PART, OLD_REQUESTS_FIELD_BODY, number, words.body);
}

static void retitle(unsigned number, uint32_t person, const char *title) {
    old_requests_edit_t payload;
    memset(&payload, 0, sizeof payload);
    payload.at_utc = (int64_t)FIXTURE_FIRST_TIME + 100;
    payload.request = number;
    payload.person = person;
    payload.title_len = (uint16_t)strlen(title);
    payload.edits = OLD_REQUESTS_EDITS_TITLE;
    fixture_fact(OLD_REQUESTS_EDITED, &payload, sizeof payload);
    parts(OLD_REQUESTS_TITLE_PART, OLD_REQUESTS_FIELD_TITLE, number, title);
}

static void status(unsigned number, uint8_t from, uint8_t next, uint32_t duplicate) {
    old_requests_status_t payload;
    memset(&payload, 0, sizeof payload);
    payload.at_utc = (int64_t)FIXTURE_FIRST_TIME + 200;
    payload.request = number;
    payload.person = 7;
    payload.duplicate_of = duplicate;
    payload.status = next;
    payload.from = from;
    payload.note_len = 2;
    copy_text(payload.note, sizeof payload.note, "ok");
    fixture_fact(OLD_REQUESTS_STATUS_SET, &payload, sizeof payload);
}

static void comment(unsigned number, unsigned request, const char *words) {
    old_requests_comment_t payload;
    memset(&payload, 0, sizeof payload);
    payload.at_utc = (int64_t)FIXTURE_FIRST_TIME + 300 + number;
    payload.comment_id = number;
    payload.request = request;
    payload.author = 5;
    payload.len = (uint16_t)strlen(words);
    fixture_fact(OLD_REQUESTS_COMMENTED, &payload, sizeof payload);
    parts(OLD_REQUESTS_COMMENT_PART, OLD_REQUESTS_FIELD_COMMENT, number, words);
}

static void body_parts_but_last(unsigned number, const char *body) {
    core_str_t text = {body, strlen(body)};
    for (size_t index = 0; index + 1u < textparts_count(text); index++) {
        textparts_part_t part;
        memset(&part, 0, sizeof part);
        textparts_make(text, index, &part);
        owner_of(part.owner, number);
        part.field = OLD_REQUESTS_FIELD_BODY;
        fixture_fact(OLD_REQUESTS_BODY_PART, &part, sizeof part);
    }
}

static void cut_request(unsigned number, const char *body) {
    old_requests_open_t payload;
    memset(&payload, 0, sizeof payload);
    payload.at_utc = (int64_t)FIXTURE_FIRST_TIME + number;
    payload.request_id = number;
    payload.author = 6;
    payload.title_len = 3;
    payload.body_len = (uint16_t)strlen(body);
    payload.kind = KIND_BUG;
    fixture_fact(OLD_REQUESTS_OPENED, &payload, sizeof payload);
    parts(OLD_REQUESTS_TITLE_PART, OLD_REQUESTS_FIELD_TITLE, number, "Cut");
    body_parts_but_last(number, body);
}

void fixture_feedback(void) {
    old_requests_rejected_t rejection = {0, COMMAND_OPEN, REJECT_UNKNOWN, 0};
    char body[121];
    memset(body, 'b', sizeof body - 1u);
    body[sizeof body - 1u] = '\0';
    open_request(1, 3, KIND_FEATURE, (request_words){"Dark mode", "Please add a dark mode."});
    open_request(2, 4, KIND_FEATURE, (request_words){"Caf\xc3\xa9 \"menu\" \\ export", body});
    open_request(3, 5, KIND_BUG, (request_words){"Crash", "It closes on start."});
    cut_request(4, body);
    retitle(3, 5, "Crash on start");
    status(1, STATUS_NEW, STATUS_ACCEPTED, 0);
    status(2, STATUS_NEW, STATUS_DUPLICATE, 1);
    comment(1, 2, "Same here");
    comment(2, 1, body);
    fixture_fact(OLD_REQUESTS_REJECTED, &rejection, sizeof rejection);
}

static void position(uint8_t number, int32_t pay, const char *name) {
    old_shifts_position_t payload;
    memset(&payload, 0, sizeof payload);
    payload.position = number;
    payload.pay_cents = pay;
    copy_text(payload.name, sizeof payload.name, name);
    fixture_fact(OLD_SHIFTS_POSITION_SET, &payload, sizeof payload);
}

static void defaults(unsigned series, int64_t since, uint8_t lines) {
    old_shifts_stage_t stage;
    old_shifts_commit_t commit;
    memset(&stage, 0, sizeof stage);
    memset(&commit, 0, sizeof commit);
    identity(stage.series, series);
    stage.count = lines;
    stage.total = lines;
    for (uint8_t index = 0; index < lines; index++) {
        stage.line[index] = (old_shifts_line_t){(uint8_t)(index + 1u), 2, (int16_t)(-30 * index), (int16_t)(60 + index)};
    }
    identity(commit.series, series);
    commit.since_utc = since;
    commit.total = lines;
    fixture_fact(OLD_SHIFTS_DEFAULTS_STAGED, &stage, sizeof stage);
    fixture_fact(OLD_SHIFTS_DEFAULTS_SET, &commit, sizeof commit);
}

static void shift_row(unsigned event, uint8_t number, uint8_t slot, uint32_t person) {
    old_shifts_row_set_t payload;
    memset(&payload, 0, sizeof payload);
    identity(payload.event, event);
    payload.row = (old_shifts_row_t){number, slot, ROW_ADDED, 0, person, -15, 90, 2500};
    fixture_fact(OLD_SHIFTS_ROW_SET, &payload, sizeof payload);
}

static void shift_note(unsigned event, uint8_t number, uint8_t slot, const char *text) {
    old_shifts_note_t payload;
    memset(&payload, 0, sizeof payload);
    identity(payload.event, event);
    payload.position = number;
    payload.slot = slot;
    copy_text(payload.text, sizeof payload.text, text);
    fixture_fact(OLD_SHIFTS_NOTE_SET, &payload, sizeof payload);
}

static void freeze(unsigned event, unsigned series, int64_t start) {
    old_shifts_frozen_t payload;
    identity(payload.event, event);
    identity(payload.series, series);
    payload.start_utc = start;
    payload.end_utc = start + 3600;
    fixture_fact(OLD_SHIFTS_EVENT_FROZEN, &payload, sizeof payload);
}

void fixture_shifts(void) {
    old_shifts_rejected_t rejection;
    memset(&rejection, 0, sizeof rejection);
    identity(rejection.subject, 9);
    rejection.command = SHIFTS_COMMAND;
    rejection.reason = SHIFTS_REASON_NO_EVENT;
    position(1, 7000, "barman");
    position(2, 6500, "door \xc3\xa9");
    defaults(4, FIXTURE_FIRST_TIME, 2);
    defaults(6, FIXTURE_FIRST_TIME + DAY_S, 3);
    shift_row(5, 1, 1, 1);
    shift_row(5, 2, 1, 2);
    shift_row(5, 1, 2, 4);
    shift_row(8, 1, 1, 2);
    shift_note(5, 1, 1, "opens \"early\"");
    shift_note(8, 2, 1, "closes");
    freeze(7, 4, (int64_t)FIXTURE_FIRST_TIME + 2 * DAY_S);
    fixture_fact(OLD_SHIFTS_REJECTED, &rejection, sizeof rejection);
}

static void contract(uint16_t number, uint8_t kind, uint32_t person) {
    old_contracts_contract_t payload;
    memset(&payload, 0, sizeof payload);
    payload.contract = number;
    payload.kind = kind;
    payload.person = person;
    payload.start_day = FIRST_DAY - 100;
    payload.daily_minutes = FULL_TIME;
    payload.break_minutes = 30;
    payload.register_day = FIRST_DAY - 120;
    payload.medical_day = FIRST_DAY - 110;
    payload.position = 1;
    fixture_fact(OLD_CONTRACTS_CONTRACT_SET, &payload, sizeof payload);
}

static void role(uint8_t number, uint8_t kind) {
    old_contracts_role_t payload;
    memset(&payload, 0, sizeof payload);
    payload.position = number;
    payload.role = kind;
    fixture_fact(OLD_CONTRACTS_ROLE_SET, &payload, sizeof payload);
}

static void planned(int32_t month, uint16_t index, uint32_t person) {
    old_contracts_planned_t payload;
    memset(&payload, 0, sizeof payload);
    payload.month_day = month;
    payload.index = index;
    payload.count = 1;
    payload.rows[0].start_utc = (int64_t)FIXTURE_FIRST_TIME + (int64_t)index * DAY_S;
    payload.rows[0].end_utc = payload.rows[0].start_utc + SHIFT_S;
    payload.rows[0].person = person;
    payload.rows[0].position = 1;
    payload.rows[0].slot = 1;
    payload.rows[0].event_first = index + 1u;
    fixture_fact(OLD_CONTRACTS_PLANNED_SET, &payload, sizeof payload);
}

static void approval(int32_t month, uint32_t shifts, int64_t later) {
    old_contracts_approval_t payload;
    memset(&payload, 0, sizeof payload);
    payload.month_day = month;
    payload.person = 1;
    payload.decided_utc = (int64_t)FIXTURE_FIRST_TIME + later;
    payload.shifts = shifts;
    payload.minutes = shifts * 450u;
    payload.hash = 0x1234567890abcdefull + (uint64_t)month;
    payload.late = 0;
    fixture_fact(OLD_CONTRACTS_APPROVED, &payload, sizeof payload);
}

void fixture_contracts(void) {
    old_contracts_rejected_t rejection;
    memset(&rejection, 0, sizeof rejection);
    rejection.subject = 9;
    rejection.command = CONTRACTS_COMMAND;
    rejection.reason = CONTRACTS_REASON_BAD_FIELD;
    contract(1, KIND_FULL_TIME, 1);
    contract(2, KIND_FULL_TIME, 2);
    role(1, 1);
    role(2, 0);
    planned(MONTH_ONE, 0, 1);
    planned(MONTH_ONE, 1, 1);
    approval(MONTH_ONE, 2, 0);
    planned(MONTH_TWO, 0, 2);
    approval(MONTH_TWO, 1, DECIDED_LATER);
    planned(MONTH_THREE, 0, 2);
    fixture_fact(OLD_CONTRACTS_REJECTED, &rejection, sizeof rejection);
}

static void put_word(unsigned char *bytes, uint32_t offset, uint32_t value) {
    for (uint32_t index = 0; index < 4; index++) bytes[offset + index] = (uint8_t)(value >> (8u * index));
}

static void opened(uint16_t kind, int32_t night, const unsigned char *subject, const char *title) {
    unsigned char payload[NOTIFY_NEW_OPENED_BYTES + 32];
    size_t length = strlen(title);
    memset(payload, 0, sizeof payload);
    payload[0] = (uint8_t)(kind & 0xffu);
    payload[1] = (uint8_t)(kind >> 8);
    payload[2] = (uint8_t)length;
    put_word(payload, 4, (uint32_t)night);
    memcpy(payload + SUBJECT_AT, subject, ID_BYTES);
    memcpy(payload + NOTIFY_NEW_OPENED_BYTES, title, length);
    fixture_fact(NOTIFY_OLD_OPENED, payload, NOTIFY_NEW_OPENED_BYTES + length);
}

void fixture_notifications(void) {
    unsigned char month[ID_BYTES] = {0};
    unsigned char night[ID_BYTES] = {0};
    unsigned char finding[ID_BYTES] = {0};
    unsigned char other[ID_BYTES] = {1};
    put_word(month, 0, MONTH_TWO);
    put_word(night, 0, FIRST_DAY);
    put_word(finding, 0, 3);
    put_word(finding, 4, FIRST_DAY - 3);
    finding[8] = 5;
    opened(0x0602, MONTH_TWO, month, "Schedule not approved");
    opened(0x0603, FIRST_DAY, night, "Staffing");
    opened(0x0601, FIRST_DAY - 1, finding, "Labour rule");
    opened(0x0C01, 0, other, "Other");
}

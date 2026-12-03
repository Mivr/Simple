#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "tools/convert/venue/old/old_calendar.h"
#include "tools/convert/venue/old/old_feedback.h"
#include "tools/convert/venue/old/old_people.h"
#include "tools/convert/venue/old/old_staff.h"
#include "tools/convert/venue/tests/venue_feedback_kit.h"
#include "tools/convert/venue/tests/venue_fuzz_app.h"
#include "tools/convert/venue/tests/venue_resv_kit.h"
#include "tools/convert/venue/tests/venue_staff_kit.h"

enum {
    CHUNK = 24,
    CHUNK_PAYLOAD = CHUNK - 4,
    PAYLOAD_AT = 4,
    MAX_RECORDS = 48,
    OPS = 56,
    RAW_OPS = 46,
    AUTHOR_BASE = 100,
    LETTER_BYTES = 140,
    PART_BYTES = 52,
    MODEL_REQUESTS = 64,
    SEEDS = 4,
    LETTERS = 26,
    FUZZ_WINDOW_BYTES = RAWFILE_MIN_WINDOW_BYTES,
    NOW_STEP = 1000
};

typedef struct {
    uint8_t operation;
    uint8_t flags;
    uint8_t first;
    uint8_t second;
    const uint8_t *payload;
} chunk;

static const uint16_t STORED[RAW_OPS] = {
    OLD_CAL_EVENT_SET,      OLD_CAL_EVENT_NAMED,   OLD_CAL_EVENT_SLUGGED,    OLD_CAL_BRAND_SET,
    OLD_CAL_EVENT_REMOVED,  OLD_CAL_REJECTED,      OLD_CAL_EVENT_SERIES_SET, OLD_CAL_SERIES_SET,
    OLD_CAL_SERIES_REMOVED, OLD_PEOPLE_ADDED,      OLD_PEOPLE_NAMED,         OLD_PEOPLE_EMAIL_SET,
    OLD_PEOPLE_REMOVED,     OLD_PEOPLE_REJECTED,   OLD_RESV_SET,             OLD_RESV_CANCELLED_AT,
    OLD_RESV_TEXT_SET,      OLD_RESV_REMOVED,      OLD_RESV_CHANGED_OUTSIDE, OLD_RESV_REQUESTED,
    OLD_RESV_REQUEST_TEXT_SET, OLD_RESV_APPLIED,   OLD_RESV_FAILED,          OLD_RESV_CHANGE_FORGOTTEN,
    OLD_RESV_REJECTED,     OLD_REQUESTS_OPENED,    OLD_REQUESTS_TITLE_PART,  OLD_REQUESTS_BODY_PART,
    OLD_REQUESTS_EDITED,   OLD_REQUESTS_STATUS_SET, OLD_REQUESTS_COMMENTED,  OLD_REQUESTS_COMMENT_PART,
    OLD_REQUESTS_REJECTED, OLD_SHIFTS_POSITION_SET, OLD_SHIFTS_DEFAULTS_STAGED, OLD_SHIFTS_DEFAULTS_SET,
    OLD_SHIFTS_ROW_SET,    OLD_SHIFTS_ROW_DROPPED,  OLD_SHIFTS_NOTE_SET,     OLD_SHIFTS_EVENT_FROZEN,
    OLD_SHIFTS_REJECTED,   OLD_CONTRACTS_CONTRACT_SET, OLD_CONTRACTS_ROLE_SET, OLD_CONTRACTS_APPROVED,
    OLD_CONTRACTS_REJECTED, OLD_CONTRACTS_PLANNED_SET,
};

typedef struct {
    bool used;
    bool title_cut;
    bool body_cut;
    uint16_t title;
    uint16_t body;
} expectation;

typedef struct {
    uint32_t requests;
    uint32_t comments;
    uint64_t body;
    uint64_t text;
    uint16_t length[MODEL_REQUESTS];
} pool_model;

typedef struct {
    uint32_t count;
    uint32_t rejected;
    uint8_t active[PEOPLE_CAP];
    char name[PEOPLE_CAP][OLD_PEOPLE_TEXT_BYTES];
    char email[PEOPLE_CAP][OLD_PEOPLE_TEXT_BYTES];
} old_people_model;

static uint32_t current_corr;
static old_people_model model;
static uint32_t serial;
static bool raw_feedback;
static bool raw_staff;
static uint32_t preset_body;
static uint32_t preset_comment;
static expectation wants[MAX_RECORDS + 1];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void model_reject(void) {
    if (model.rejected < UINT32_MAX) model.rejected++;
}

static bool model_known(uint32_t person) {
    return person != 0 && person <= model.count && person <= PEOPLE_CAP;
}

static void model_added(const old_people_text_t *old) {
    if (old->person == 0 || old->person > PEOPLE_CAP || old->person - 1u > model.count) {
        model_reject();
        return;
    }
    model.active[old->person - 1u] = 1;
    memcpy(model.name[old->person - 1u], old->text, OLD_PEOPLE_TEXT_BYTES);
    if (old->person > model.count) model.count = old->person;
}

static void model_text(uint16_t type, const old_people_text_t *old) {
    if (!model_known(old->person)) {
        model_reject();
        return;
    }
    memcpy(type == OLD_PEOPLE_NAMED ? model.name[old->person - 1u] : model.email[old->person - 1u], old->text,
           OLD_PEOPLE_TEXT_BYTES);
}

static void model_fold(uint16_t type, const uint8_t *payload) {
    old_people_text_t old;
    memcpy(&old, payload, sizeof old);
    if (type == OLD_PEOPLE_ADDED) model_added(&old);
    if (type == OLD_PEOPLE_NAMED || type == OLD_PEOPLE_EMAIL_SET) model_text(type, &old);
    if (type == OLD_PEOPLE_REJECTED) model_reject();
    if (type != OLD_PEOPLE_REMOVED) return;
    if (!model_known(old.person)) {
        model_reject();
        return;
    }
    model.active[old.person - 1u] = 0;
}

static void model_check(const venue_people_people *people) {
    require(people->n_people == model.count && people->n_rejected == model.rejected);
    for (uint32_t index = 0; index < model.count && index < PEOPLE_CAP; index++) {
        require(people->person[index].active == model.active[index]);
        require(memcmp(people->person[index].name, model.name[index], OLD_PEOPLE_TEXT_BYTES) == 0);
        require(memcmp(people->person[index].email, model.email[index], OLD_PEOPLE_TEXT_BYTES) == 0);
    }
}

static void declared_texts_only(void) {
    for (int index = kit_find(RESERVATIONS_SET, 0); index >= 0; index = kit_find(RESERVATIONS_SET, index + 1)) {
        reservations_core core;
        memcpy(&core, kit_records[index].copy, sizeof core);
        const uint16_t lengths[VENUE_CONVERT_TEXT_FIELDS] = {core.name_bytes, core.phone_bytes, core.email_bytes, core.notes_bytes,
                                     core.reason_bytes};
        for (uint8_t field = 0; field < VENUE_CONVERT_TEXT_FIELDS; field++) require((core.texts & (1u << field)) != 0 || lengths[field] == 0);
    }
}

static uint16_t stored_bytes(uint16_t length, bool cut) {
    uint16_t parts = (uint16_t)((length + PART_BYTES - 1u) / PART_BYTES);
    return cut ? (uint16_t)((parts - 1u) * PART_BYTES) : length;
}

static bool tail_is(const kit_record *record, uint32_t fixed, uint32_t length, uint32_t owner) {
    for (uint32_t index = 0; index < length; index++) {
        if (record->copy[fixed + index] != (unsigned char)('a' + (int)(owner % LETTERS))) return false;
    }
    return fixed + length == record->bytes;
}

static const expectation *wanted(uint32_t author) {
    if (author < AUTHOR_BASE || author - AUTHOR_BASE >= MAX_RECORDS) return NULL;
    return wants[author - AUTHOR_BASE].used ? &wants[author - AUTHOR_BASE] : NULL;
}

static void check_opened(const kit_record *record) {
    feedback_opened event;
    const expectation *want;
    memcpy(&event, record->copy, sizeof event);
    want = wanted(event.author);
    if (want == NULL) return;
    require(event.title_bytes == stored_bytes(want->title, want->title_cut));
    require(event.body_bytes == stored_bytes(want->body, want->body_cut));
    require(((event.missing & FEEDBACK_MISSING_TITLE) != 0) == want->title_cut);
    require(((event.missing & FEEDBACK_MISSING_BODY) != 0) == want->body_cut);
    require(tail_is(record, sizeof event, (uint32_t)event.title_bytes + event.body_bytes, event.request));
}

static void check_commented(const kit_record *record) {
    feedback_commented event;
    const expectation *want;
    memcpy(&event, record->copy, sizeof event);
    want = wanted(event.author);
    if (want == NULL) return;
    require(event.text_bytes == stored_bytes(want->title, want->title_cut));
    require((event.missing != 0) == want->title_cut);
    require(tail_is(record, sizeof event, event.text_bytes, event.comment));
}

static void check_defaults(const kit_record *record) {
    staff_defaults event;
    memcpy(&event, record->copy, sizeof event);
    require(event.line_count <= STAFF_LINES_MAX && event.series[0] < 2);
    for (uint16_t index = 0; index < event.line_count; index++) {
        require(record->copy[sizeof event + index * sizeof(staff_default_line)] == 1u + event.series[0]);
    }
}

static void check_texts(void) {
    for (int index = 0; index < KIT_RECORDS; index++) {
        const kit_record *record = &kit_records[index];
        if (record->type != RAWFILE_EVENT || record->system != CLUB_VENUE + 1u) continue;
        if (!raw_feedback && record->head.kind == FEEDBACK_OPENED) check_opened(record);
        if (!raw_feedback && record->head.kind == FEEDBACK_COMMENTED) check_commented(record);
        if (!raw_staff && record->head.kind == STAFF_SHIFTS_DEFAULTS_SET) check_defaults(record);
    }
}

static void model_opened(pool_model *pool, const kit_record *record) {
    feedback_opened event;
    memcpy(&event, record->copy, sizeof event);
    if (pool->requests + 1u >= MODEL_REQUESTS || event.request != pool->requests + 1u) return;
    pool->requests++;
    pool->length[event.request] = event.body_bytes;
    pool->body += event.body_bytes;
}

static void model_edited(pool_model *pool, const kit_record *record) {
    feedback_edited event;
    memcpy(&event, record->copy, sizeof event);
    if (event.request == 0 || event.request > pool->requests || (event.edits & FEEDBACK_EDITS_BODY) == 0) return;
    pool->body = pool->body - pool->length[event.request] + event.body_bytes;
    pool->length[event.request] = event.body_bytes;
}

static void model_commented(pool_model *pool, const kit_record *record) {
    feedback_commented event;
    memcpy(&event, record->copy, sizeof event);
    if (event.request == 0 || event.request > pool->requests || event.comment != pool->comments + 1u) return;
    pool->comments++;
    pool->text += event.text_bytes;
}

static void check_pools(void) {
    pool_model pool = {0, 0, preset_body, preset_comment, {0}};
    const requests_book *book = fb_book();
    for (int index = 0; index < KIT_RECORDS; index++) {
        const kit_record *record = &kit_records[index];
        if (record->type != RAWFILE_EVENT || record->system != CLUB_VENUE + 1u) continue;
        if (record->head.kind == FEEDBACK_OPENED) model_opened(&pool, record);
        if (record->head.kind == FEEDBACK_EDITED) model_edited(&pool, record);
        if (record->head.kind == FEEDBACK_COMMENTED) model_commented(&pool, record);
    }
    require(book->n_requests == pool.requests && book->n_comments == pool.comments);
    require(book->body_used == pool.body && book->comment_used == pool.text);
}

static void preset(const uint8_t *data, size_t size) {
    preset_body = 0;
    preset_comment = 0;
    if (size < 3 || (data[0] & 1u) == 0) return;
    preset_body = REQUESTS_BODY_POOL_BYTES - data[1] % 200u;
    preset_comment = REQUESTS_COMMENT_POOL_BYTES - data[2] % 200u;
    kit_venue.feedback.book.body_used = preset_body;
    kit_venue.feedback.book.comment_used = preset_comment;
}

static uint32_t corr_of(const chunk *part) {
    return (part->flags & 1u) != 0 ? current_corr : 0;
}

static void raw(const chunk *part) {
    kit_old old = {STORED[part->operation], 1, corr_of(part), part->payload, CONVERT_OLD_PAYLOAD_BYTES};
    if ((part->flags & 2u) != 0) old.version = 2;
    kit_log_raw(&old);
    if (old.type >= OLD_REQUESTS_OPENED && old.type <= OLD_REQUESTS_REJECTED) raw_feedback = true;
    if (old.type >= OLD_SHIFTS_POSITION_SET && old.type <= OLD_CONTRACTS_PLANNED_SET) raw_staff = true;
    if (old.version == 1) model_fold(old.type, part->payload);
}

static void text_part(const chunk *part, uint16_t type, const uint8_t *owner) {
    textparts_part_t made;
    memset(&made, 0, sizeof made);
    memcpy(made.owner, owner, sizeof made.owner);
    made.field = (uint8_t)(1u + part->second % 5u);
    made.n_parts = (uint8_t)(1u + part->payload[1] % 4u);
    made.part = (uint8_t)(part->payload[0] % made.n_parts);
    made.len = (uint8_t)(1u + part->payload[2] % TEXTPARTS_PART_BYTES);
    for (uint8_t index = 0; index < made.len; index++) {
        made.text[index] = (char)('a' + part->payload[3u + index % 60u] % LETTERS);
    }
    kit_log(type, corr_of(part), &made, sizeof made);
}

static void person(const chunk *part) {
    static const uint16_t types[3] = {OLD_PEOPLE_ADDED, OLD_PEOPLE_EMAIL_SET, OLD_PEOPLE_NAMED};
    old_people_text_t old;
    memset(&old, 0, sizeof old);
    old.person = 1u + part->first % SEEDS;
    for (uint8_t index = 0; index < part->payload[0] % (OLD_PEOPLE_TEXT_BYTES + 1); index++) {
        old.text[index] = (char)('a' + part->payload[1u + index] % LETTERS);
    }
    kit_log(types[part->second % 3u], corr_of(part), &old, sizeof old);
    model_fold(types[part->second % 3u], (const uint8_t *)&old);
}

static void letters(char *text, uint16_t length, uint32_t owner) {
    memset(text, 'a' + (int)(owner % LETTERS), length);
    text[length] = 0;
}

static void request_texts(const chunk *part, uint32_t id, expectation *want) {
    char text[LETTER_BYTES];
    uint32_t corr = corr_of(part);
    letters(text, want->title, id);
    if (want->title_cut) fb_text_cut(OLD_REQUESTS_TITLE_PART, corr, id, text);
    else fb_text(OLD_REQUESTS_TITLE_PART, corr, id, text);
    letters(text, want->body, id);
    if (want->body_cut) fb_text_cut(OLD_REQUESTS_BODY_PART, corr, id, text);
    else fb_text(OLD_REQUESTS_BODY_PART, corr, id, text);
    if ((part->flags & 16u) == 0) return;
    letters(text, 5, id % SEEDS + 1u);
    fb_text(OLD_REQUESTS_TITLE_PART, corr, id % SEEDS + 1u, text);
}

static void feedback_request(const chunk *part) {
    uint32_t id = 1u + part->first % SEEDS;
    expectation *want = &wants[serial < MAX_RECORDS ? serial : 0];
    old_requests_open_t old;
    memset(&old, 0, sizeof old);
    old.at = FB_NOW;
    old.id = id;
    old.author = AUTHOR_BASE + serial;
    old.title_len = (uint16_t)(1u + part->payload[0] % 110u);
    old.body_len = (uint16_t)(part->payload[1] % 130u);
    old.kind = 1;
    want->used = serial < MAX_RECORDS;
    want->title = old.title_len;
    want->body = old.body_len;
    want->title_cut = (part->flags & 4u) != 0;
    want->body_cut = (part->flags & 8u) != 0 && old.body_len > 0;
    serial++;
    kit_log(OLD_REQUESTS_OPENED, corr_of(part), &old, sizeof old);
    request_texts(part, id, want);
}

static void comment_request(const chunk *part) {
    old_requests_comment_t old;
    char text[LETTER_BYTES];
    uint32_t id = 1u + part->first % SEEDS;
    uint16_t length = (uint16_t)(1u + part->payload[0] % 120u);
    memset(&old, 0, sizeof old);
    old.at = FB_NOW;
    old.id = id;
    old.request = 1u + part->second % SEEDS;
    old.author = AUTHOR_BASE + serial;
    old.len = length;
    if (serial < MAX_RECORDS) wants[serial] = (expectation){true, (part->flags & 4u) != 0, false, length, 0};
    serial++;
    kit_log(OLD_REQUESTS_COMMENTED, corr_of(part), &old, sizeof old);
    letters(text, length, id);
    if ((part->flags & 4u) != 0) fb_text_cut(OLD_REQUESTS_COMMENT_PART, corr_of(part), id, text);
    else fb_text(OLD_REQUESTS_COMMENT_PART, corr_of(part), id, text);
}

static void stage_lines(const chunk *part) {
    old_shifts_stage_t old;
    uint8_t series = (uint8_t)(part->first % 2u);
    uint8_t total = (uint8_t)(1u + part->second % OLD_STAFF_LINES_CAP);
    memset(&old, 0, sizeof old);
    kit_identity(old.series, series);
    old.total = total;
    old.first = (uint8_t)(part->payload[0] % total);
    old.n = (uint8_t)(1u + part->payload[1] % OLD_STAFF_STAGE_LINES);
    if (old.first + old.n > total) old.n = (uint8_t)(total - old.first);
    for (uint8_t index = 0; index < old.n; index++) {
        old.line[index] = (old_shifts_line_t){(uint8_t)(1u + series), (uint8_t)(1u + part->payload[2] % 2u), 0, 60};
    }
    kit_log(OLD_SHIFTS_DEFAULTS_STAGED, corr_of(part), &old, sizeof old);
}

static void commit_lines(const chunk *part) {
    st_commit(corr_of(part), (uint8_t)(part->first % 2u), (uint8_t)(part->payload[0] % (OLD_STAFF_LINES_CAP + 1u)));
}

static void structured_more(const chunk *part) {
    if (part->operation == RAW_OPS + 6) feedback_request(part);
    if (part->operation == RAW_OPS + 7) comment_request(part);
    if (part->operation == RAW_OPS + 8) stage_lines(part);
    if (part->operation == RAW_OPS + 9) commit_lines(part);
}

static void structured(const chunk *part) {
    structured_more(part);
    uint8_t owner[16];
    uint8_t seed = (uint8_t)(part->first % SEEDS);
    if (part->operation == RAW_OPS) current_corr = kit_log_called(part->first, (int64_t)(int8_t)part->second * NOW_STEP);
    if (part->operation == RAW_OPS + 1) resv_kit_set(seed, (uint8_t)(part->second & 31u));
    if (part->operation == RAW_OPS + 3) resv_kit_requested(corr_of(part), seed, (uint8_t)(part->second & 31u));
    if (part->operation == RAW_OPS + 5) person(part);
    resv_kit_owner(owner, seed);
    if (part->operation == RAW_OPS + 2) text_part(part, OLD_RESV_TEXT_SET, owner);
    resv_kit_change_owner(owner, RESV_KIT_CHANGE);
    if (part->operation == RAW_OPS + 4) text_part(part, OLD_RESV_REQUEST_TEXT_SET, owner);
}

static void build(const uint8_t *data, size_t size) {
    size_t count = size / CHUNK < MAX_RECORDS ? size / CHUNK : MAX_RECORDS;
    current_corr = 0;
    serial = 0;
    raw_feedback = false;
    raw_staff = false;
    memset(&model, 0, sizeof model);
    memset(wants, 0, sizeof wants);
    for (size_t index = 0; index < count; index++) {
        const uint8_t *bytes = data + index * CHUNK;
        uint8_t payload[CONVERT_OLD_PAYLOAD_BYTES];
        chunk part = {(uint8_t)(bytes[0] % OPS), bytes[1], bytes[2], bytes[3], payload};
        for (size_t offset = 0; offset < sizeof payload; offset++) payload[offset] = bytes[PAYLOAD_AT + offset % CHUNK_PAYLOAD];
        if (part.operation < RAW_OPS) {
            raw(&part);
        } else {
            structured(&part);
        }
    }
}

static bool expected(convert_rc result) {
    switch (result) {
    case CONVERT_OK:
    case CONVERT_MAPPING:
    case CONVERT_UNMAPPED:
    case CONVERT_RANGE:
    case CONVERT_LAYOUT:
    case CONVERT_TIME:
        return true;
    default:
        return false;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    convert_report report;
    convert_rc result;
    kit_use(&venue_fuzz_app, RAWFILE_MIN_GROUP_BYTES, FUZZ_WINDOW_BYTES);
    require(kit_reset());
    preset(data, size);
    build(data, size);
    result = kit_convert(&report);
    require(expected(result));
    if (result != CONVERT_OK) return 0;
    require(kit_read() > 0 && report.deliveries == 0);
    model_check(&kit_venue.people.people);
    declared_texts_only();
    check_texts();
    check_pools();
    return 0;
}

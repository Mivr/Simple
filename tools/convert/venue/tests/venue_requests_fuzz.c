#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/convert/venue/old/old_feedback.h"
#include "tools/convert/venue/old/old_staff.h"
#include "tools/convert/venue/tests/venue_direct_kit.h"
#include "tools/convert/venue/tests/venue_feedback_kit.h"
#include "tools/convert/venue/tests/venue_fuzz_app.h"
#include "tools/convert/venue/tests/venue_staff_kit.h"

enum {
    CHUNK = 24,
    CHUNK_PAYLOAD = CHUNK - 4,
    PAYLOAD_AT = 4,
    MAX_RECORDS = 48,
    RAW_OPS = 21,
    SHAPED_OPS = 5,
    FULL_ONE_IN = 8,
    RAW_FLAGS = 0xC0,
    SEEDS = 4,
    LETTERS = 26,
    FUZZ_WINDOW_BYTES = RAWFILE_MIN_WINDOW_BYTES,
    NOW_STEP = 1000,
    AUTHOR_BASE = 100,
    LETTER_BYTES = 140,
    PART_BYTES = 52,
    MODEL_REQUESTS = 64
};

typedef struct chunk {
    uint8_t operation;
    uint8_t flags;
    uint8_t first;
    uint8_t second;
    const uint8_t *payload;
} chunk;

static const uint16_t STORED[RAW_OPS] = {
    OLD_REQUESTS_OPENED,    OLD_REQUESTS_TITLE_PART,    OLD_REQUESTS_BODY_PART,  OLD_REQUESTS_EDITED,
    OLD_REQUESTS_STATUS_SET, OLD_REQUESTS_COMMENTED,    OLD_REQUESTS_COMMENT_PART, OLD_REQUESTS_REJECTED,
    OLD_SHIFTS_POSITION_SET, OLD_SHIFTS_DEFAULTS_STAGED, OLD_SHIFTS_DEFAULTS_SET, OLD_SHIFTS_ROW_SET,
    OLD_SHIFTS_ROW_DROPPED, OLD_SHIFTS_NOTE_SET,        OLD_SHIFTS_EVENT_FROZEN, OLD_SHIFTS_REJECTED,
    OLD_CONTRACTS_CONTRACT_SET, OLD_CONTRACTS_ROLE_SET, OLD_CONTRACTS_APPROVED,  OLD_CONTRACTS_REJECTED,
    OLD_CONTRACTS_PLANNED_SET,
};

typedef struct expectation {
    bool used;
    bool title_cut;
    bool body_cut;
    uint16_t title;
    uint16_t body;
} expectation;

typedef struct pool_model {
    uint32_t requests;
    uint32_t comments;
    uint64_t body;
    uint64_t text;
    uint16_t length[MODEL_REQUESTS];
} pool_model;

static uint32_t current_corr;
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
        const kit_record *record = &convert_venue_kit_records[index];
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
        const kit_record *record = &convert_venue_kit_records[index];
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
    if (size < 3 || (data[size - 1u] & 1u) == 0) return;
    preset_body = REQUESTS_BODY_POOL_BYTES - data[size - 2u] % 200u;
    preset_comment = REQUESTS_COMMENT_POOL_BYTES - data[size - 3u] % 200u;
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
}

static void letters(char *text, uint16_t length, uint32_t owner) {
    memset(text, 'a' + (int)(owner % LETTERS), length);
    text[length] = 0;
}

static void request_texts(const chunk *part, uint32_t owner, expectation *want) {
    char text[LETTER_BYTES];
    uint32_t corr = corr_of(part);
    letters(text, want->title, owner);
    if (want->title_cut) fb_text_cut(OLD_REQUESTS_TITLE_PART, corr, owner, text);
    else fb_text(OLD_REQUESTS_TITLE_PART, corr, owner, text);
    letters(text, want->body, owner);
    if (want->body_cut) fb_text_cut(OLD_REQUESTS_BODY_PART, corr, owner, text);
    else fb_text(OLD_REQUESTS_BODY_PART, corr, owner, text);
    if ((part->flags & 48u) != 48u) return;
    letters(text, 5, owner % SEEDS + 1u);
    fb_text(OLD_REQUESTS_TITLE_PART, corr, owner % SEEDS + 1u, text);
}

static void feedback_request(const chunk *part) {
    uint32_t owner = 1u + part->first % SEEDS;
    expectation *want = &wants[serial < MAX_RECORDS ? serial : 0];
    old_requests_open_t old;
    memset(&old, 0, sizeof old);
    old.at_utc = FB_NOW;
    old.request_id = owner;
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
    request_texts(part, owner, want);
}

static void comment_request(const chunk *part) {
    old_requests_comment_t old;
    char text[LETTER_BYTES];
    uint32_t owner = 1u + part->first % SEEDS;
    uint16_t length = (uint16_t)(1u + part->payload[0] % 120u);
    memset(&old, 0, sizeof old);
    old.at_utc = FB_NOW;
    old.comment_id = owner;
    old.request = 1u + part->second % SEEDS;
    old.author = AUTHOR_BASE + serial;
    old.len = length;
    if (serial < MAX_RECORDS) wants[serial] = (expectation){true, (part->flags & 4u) != 0, false, length, 0};
    serial++;
    kit_log(OLD_REQUESTS_COMMENTED, corr_of(part), &old, sizeof old);
    letters(text, length, owner);
    if ((part->flags & 4u) != 0) fb_text_cut(OLD_REQUESTS_COMMENT_PART, corr_of(part), owner, text);
    else fb_text(OLD_REQUESTS_COMMENT_PART, corr_of(part), owner, text);
}

static void stage_lines(const chunk *part) {
    old_shifts_stage_t old;
    uint8_t series = (uint8_t)(part->first % 2u);
    uint8_t total = (uint8_t)(1u + part->second % OLD_STAFF_LINES_CAP);
    memset(&old, 0, sizeof old);
    kit_identity(old.series, series);
    old.total = total;
    old.first = (uint8_t)(part->payload[0] % total);
    old.count = (uint8_t)(1u + part->payload[1] % OLD_STAFF_STAGE_LINES);
    if (old.first + old.count > total) old.count = (uint8_t)(total - old.first);
    for (uint8_t index = 0; index < old.count; index++) {
        old.line[index] = (old_shifts_line_t){(uint8_t)(1u + series), (uint8_t)(1u + part->payload[2] % 2u), 0, 60};
    }
    kit_log(OLD_SHIFTS_DEFAULTS_STAGED, corr_of(part), &old, sizeof old);
}

static void commit_lines(const chunk *part) {
    st_commit(corr_of(part), (uint8_t)(part->first % 2u), (uint8_t)(part->payload[0] % (OLD_STAFF_LINES_CAP + 1u)));
}

static void structured(const chunk *part) {
    if (part->operation == RAW_OPS) current_corr = kit_log_called(part->first, (int64_t)(int8_t)part->second * NOW_STEP);
    if (part->operation == RAW_OPS + 1) feedback_request(part);
    if (part->operation == RAW_OPS + 2) comment_request(part);
    if (part->operation == RAW_OPS + 3) stage_lines(part);
    if (part->operation == RAW_OPS + 4) commit_lines(part);
}

static void build(const uint8_t *data, size_t size) {
    size_t count = size / CHUNK < MAX_RECORDS ? size / CHUNK : MAX_RECORDS;
    current_corr = 0;
    serial = 0;
    raw_feedback = false;
    raw_staff = false;
    memset(wants, 0, sizeof wants);
    for (size_t index = 0; index < count; index++) {
        const uint8_t *bytes = data + index * CHUNK;
        uint8_t payload[CONVERT_OLD_PAYLOAD_BYTES];
        uint8_t operation = (bytes[1] & RAW_FLAGS) == RAW_FLAGS ? bytes[0] % RAW_OPS : RAW_OPS + bytes[0] % SHAPED_OPS;
        chunk part = {operation, bytes[1], bytes[2], bytes[3], payload};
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

static bool full_path(const uint8_t *data, size_t size) {
    uint32_t hash = 2166136261u;
    for (size_t index = 0; index < size; index++) hash = (hash ^ data[index]) * 16777619u;
    return (hash >> 13) % FULL_ONE_IN == 0;
}

static bool converted(bool full) {
    convert_report report;
    convert_rc result = full ? kit_convert(&report) : convert_venue_kit_direct_convert(&venue_staff_app, &report);
    require(expected(result));
    if (result != CONVERT_OK) return false;
    require(full ? kit_read() > 0 : convert_venue_kit_direct_read() >= 0);
    require(report.deliveries == 0);
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    kit_use(&venue_staff_app, RAWFILE_MIN_GROUP_BYTES, FUZZ_WINDOW_BYTES);
    require(convert_venue_kit_reset());
    preset(data, size);
    build(data, size);
    if (!converted(full_path(data, size))) return 0;
    check_texts();
    check_pools();
    return 0;
}

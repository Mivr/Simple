#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "lib/rt/rawfile/rawfile.h"
#include "tools/convert/venue/old/old_calendar.h"
#include "tools/convert/venue/old/old_people.h"
#include "tools/convert/venue/old/old_reservations.h"
#include "tools/dump/new/fixture/dumpfixture.h"

enum {
    IMAGE_BYTES = 65536,
    HEADER_BYTES = 32,
    HEADER_CRC_AT = 28,
    RECORD_BYTES = 104,
    PAYLOAD_AT = 24,
    CHECKED_BYTES = 96,
    SEQ_AT = 8,
    MONO_AT = 16,
    RECORD_VERSION = 1,
    ID_BYTES = 16,
    NOTES_PARTS_TEXT = 130,
    REJECT_BAD_TIME = 3,
    REJECT_NO_PERSON = 6,
    REJECT_BAD_FIELD = 4,
    COMMAND_RENAME = 0x0201,
    COMMAND_PUT = 0x0400,
    STATUS_ACTIVE = 1,
    KIND_UPDATE = 1,
    KIND_CANCEL = 2,
    KIND_BOOK = 4,
    FIELD_TABLE = 1,
    FIELD_NOTES = 8,
    FIELD_STATUS = 16,
    FIELDS_BOOK = 127,
    TEXT_NAME = 1,
    TEXT_PHONE = 2,
    TEXT_EMAIL = 3,
    TEXT_NOTES = 4,
    TEXT_REASON = 5,
    BIT_NAME = 1,
    BIT_NOTES = 8,
    BIT_REASON = 16,
    BITS_ALL = 31,
    NOTIFY_BASE_BYTE = 0x0B,
    HEADER_FIRST_SEQ_AT = 16
};

static unsigned char image[IMAGE_BYTES];
static size_t image_bytes;
static uint64_t next_seq;

static void store(unsigned char *bytes, uint64_t value, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) bytes[index] = (unsigned char)(value >> (8u * index));
}

void dump_fixture_start(void) {
    memset(image, 0, sizeof image);
    memcpy(image, "DLOG1", 5);
    store(image + 8, 1, 4);
    store(image + 12, RECORD_BYTES, 4);
    store(image + 16, 1, 8);
    store(image + HEADER_CRC_AT, rawfile_crc32c(image, HEADER_CRC_AT), 4);
    image_bytes = HEADER_BYTES;
    next_seq = 1;
}

const void *fixture_image(size_t *bytes) {
    *bytes = image_bytes;
    return image;
}

void fixture_fact(uint16_t type, const void *payload, size_t bytes) {
    unsigned char *record = image + image_bytes;
    if (image_bytes + RECORD_BYTES > sizeof image) return;
    memset(record, 0, RECORD_BYTES);
    store(record, type, 2);
    record[2] = RECORD_VERSION;
    store(record + SEQ_AT, next_seq, 8);
    store(record + MONO_AT, next_seq * 3u, 8);
    memcpy(record + PAYLOAD_AT, payload, bytes);
    store(record + CHECKED_BYTES, rawfile_crc32c(record, CHECKED_BYTES), 4);
    store(record + CHECKED_BYTES + 4, next_seq, 4);
    image_bytes += RECORD_BYTES;
    next_seq++;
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

static void brand(uint8_t number, const char *name, const char *url) {
    old_cal_brand_t payload;
    memset(&payload, 0, sizeof payload);
    payload.brand = number;
    copy_text(payload.name, sizeof payload.name, name);
    copy_text(payload.url_base, sizeof payload.url_base, url);
    fixture_fact(OLD_CAL_BRAND_SET, &payload, sizeof payload);
}

static void calendar_text(uint16_t type, unsigned number, const char *words) {
    old_cal_event_text_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.identity, number);
    copy_text(payload.text, sizeof payload.text, words);
    fixture_fact(type, &payload, sizeof payload);
}

static void event(unsigned number, uint8_t extra_brands) {
    old_cal_event_core_t core;
    memset(&core, 0, sizeof core);
    fill_id(core.identity, number);
    core.start_utc = FIXTURE_FIRST_TIME + (int64_t)number * 86400;
    core.end_utc = core.start_utc + 21600;
    core.brand = 1;
    core.extra_brands = extra_brands;
    core.status = 1;
    core.kind = (uint8_t)(number % 3u);
    core.flags = (uint8_t)(number % 2u);
    fixture_fact(OLD_CAL_EVENT_SET, &core, sizeof core);
}

static void series(unsigned number, const char *name) {
    old_cal_series_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.identity, number);
    copy_text(payload.name, sizeof payload.name, name);
    fixture_fact(OLD_CAL_SERIES_SET, &payload, sizeof payload);
}

static void event_series(unsigned number, unsigned series_number) {
    old_cal_event_series_t payload;
    fill_id(payload.identity, number);
    fill_id(payload.series, series_number);
    fixture_fact(OLD_CAL_EVENT_SERIES_SET, &payload, sizeof payload);
}

static void remove_event(unsigned number) {
    old_cal_event_id_t payload;
    fill_id(payload.identity, number);
    fixture_fact(OLD_CAL_EVENT_REMOVED, &payload, sizeof payload);
}

static void calendar_rejected(unsigned number) {
    old_cal_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.identity, number);
    payload.reason = REJECT_BAD_TIME;
    fixture_fact(OLD_CAL_REJECTED, &payload, sizeof payload);
}

void fixture_calendar(void) {
    brand(1, "Main Hall", "https://events.example.org/main");
    brand(3, "Side Room", "https://events.example.org/side");
    for (unsigned number = 1; number <= 5; number++) {
        event(number, number == 2 ? 4u : 0u);
        calendar_text(OLD_CAL_EVENT_NAMED, number, number == 3 ? "Caf\xc3\xa9 \"night\" \\ one" : "Night");
        if (number != 5) calendar_text(OLD_CAL_EVENT_SLUGGED, number, "night-slug");
    }
    series(1, "Weekly");
    series(2, "Monthly");
    event_series(2, 1);
    event_series(3, 2);
    remove_event(4);
    remove_event(99);
    calendar_rejected(7);
}

static void person_text(uint16_t type, uint32_t person, const char *words) {
    old_people_text_t payload;
    memset(&payload, 0, sizeof payload);
    payload.person = person;
    copy_text(payload.text, sizeof payload.text, words);
    fixture_fact(type, &payload, sizeof payload);
}

static void person(uint32_t number, const char *name, const char *email) {
    person_text(OLD_PEOPLE_ADDED, number, name);
    if (email != NULL) person_text(OLD_PEOPLE_EMAIL_SET, number, email);
}

void fixture_people(void) {
    old_people_ref_t removal = {3, 0};
    old_people_rejected_t rejection = {9, 0, COMMAND_RENAME, REJECT_NO_PERSON, 0};
    person(1, "First Person", "First.Person@example.org");
    person(2, "Second", "second@example.org");
    person(3, "Third \xc3\xa9", "third@example.org");
    person(4, "Fourth", NULL);
    person_text(OLD_PEOPLE_NAMED, 2, "Second Renamed");
    fixture_fact(OLD_PEOPLE_REMOVED, &removal, sizeof removal);
    fixture_fact(OLD_PEOPLE_REJECTED, &rejection, sizeof rejection);
}

static void reservation(unsigned number, unsigned event_number, uint8_t texts) {
    old_resv_core_t core;
    memset(&core, 0, sizeof core);
    fill_id(core.identity, number);
    fill_id(core.event, event_number);
    copy_text(core.table, sizeof core.table, "T-1");
    core.created_utc = FIXTURE_FIRST_TIME + (int64_t)number;
    core.updated_utc = core.created_utc + 60;
    core.arrival_min = 1290;
    core.party = (uint8_t)(1u + number);
    core.status = STATUS_ACTIVE;
    core.texts = texts;
    memcpy(core.lang, "bg", 2);
    fixture_fact(OLD_RESV_SET, &core, sizeof core);
}

static void change_owner(uint8_t owner[ID_BYTES], uint32_t change) {
    memset(owner, 0, ID_BYTES);
    store(owner, change, 4);
}

static void text_parts(uint16_t type, const uint8_t *owner, uint8_t field, const char *words) {
    textparts_part_t part;
    core_str_t text = {words, strlen(words)};
    size_t count = textparts_count(text);
    for (size_t index = 0; index < count; index++) {
        memset(&part, 0, sizeof part);
        textparts_make(text, index, &part);
        memcpy(part.owner, owner, ID_BYTES);
        part.field = field;
        fixture_fact(type, &part, sizeof part);
    }
}

static void reservation_text(unsigned number, uint8_t field, const char *words) {
    uint8_t owner[ID_BYTES];
    fill_id(owner, number);
    text_parts(OLD_RESV_TEXT_SET, owner, field, words);
}

void fixture_reservations(void) {
    char notes[NOTES_PARTS_TEXT + 1];
    old_resv_cancelled_t cancelled = {{0}, FIXTURE_FIRST_TIME + 5000};
    memset(notes, 'n', NOTES_PARTS_TEXT);
    notes[NOTES_PARTS_TEXT] = '\0';
    reservation(1, 1, BITS_ALL);
    reservation(2, 1, BIT_NAME);
    reservation(3, 2, 0);
    reservation(4, 2, BIT_NAME | BIT_REASON);
    reservation_text(1, TEXT_NAME, "Guest One");
    reservation_text(1, TEXT_PHONE, "+000 111");
    reservation_text(1, TEXT_EMAIL, "guest.one@example.org");
    reservation_text(1, TEXT_NOTES, notes);
    reservation_text(1, TEXT_REASON, "none");
    reservation_text(2, TEXT_NAME, "Guest \xc3\xa9 Two");
    reservation_text(4, TEXT_NAME, "Guest Four");
    reservation_text(4, TEXT_REASON, "changed plans");
    fill_id(cancelled.identity, 4);
    fixture_fact(OLD_RESV_CANCELLED_AT, &cancelled, sizeof cancelled);
}

static void request(unsigned change, unsigned number, uint8_t kind, uint8_t fields) {
    old_resv_request_t payload;
    memset(&payload, 0, sizeof payload);
    fill_id(payload.resv, number);
    fill_id(payload.event, 1);
    copy_text(payload.table, sizeof payload.table, "T-9");
    payload.at_utc = FIXTURE_FIRST_TIME + 500 + (int64_t)change;
    payload.person = 3;
    payload.change = change;
    payload.arrival_min = 1200;
    payload.kind = kind;
    payload.fields = fields;
    payload.party = 4;
    payload.texts = (fields & FIELD_NOTES) != 0 ? BIT_NOTES : 0;
    memcpy(payload.lang, "en", 2);
    fixture_fact(OLD_RESV_REQUESTED, &payload, sizeof payload);
}

static void outcome(uint16_t type, unsigned change, unsigned number, const char *reason) {
    old_resv_outcome_t payload;
    memset(&payload, 0, sizeof payload);
    payload.change = change;
    payload.kind = KIND_UPDATE;
    payload.fields = FIELD_TABLE;
    payload.applies = 1;
    fill_id(payload.resv, number);
    copy_text(payload.reason, sizeof payload.reason, reason);
    fixture_fact(type, &payload, sizeof payload);
}

void fixture_changes(void) {
    uint8_t owner[ID_BYTES];
    old_resv_outside_t outside = {{0}, FIXTURE_FIRST_TIME + 900, FIELD_TABLE, {0}};
    old_resv_rejected_t rejection = {{0}, 0, COMMAND_PUT, REJECT_BAD_FIELD, 0};
    request(1, 1, KIND_UPDATE, FIELD_TABLE | FIELD_NOTES);
    change_owner(owner, 1);
    text_parts(OLD_RESV_REQUEST_TEXT_SET, owner, TEXT_NOTES, "changed notes for the table");
    request(2, 2, KIND_UPDATE, FIELD_TABLE);
    outcome(OLD_RESV_FAILED, 2, 2, "outside refused it");
    request(3, 3, KIND_CANCEL, FIELD_STATUS);
    outcome(OLD_RESV_APPLIED, 3, 3, "");
    request(4, 8, KIND_BOOK, FIELDS_BOOK);
    fill_id(outside.identity, 2);
    fixture_fact(OLD_RESV_CHANGED_OUTSIDE, &outside, sizeof outside);
    fill_id(rejection.identity, 5);
    fixture_fact(OLD_RESV_REJECTED, &rejection, sizeof rejection);
}

static uint64_t load(const unsigned char *bytes, uint32_t count) {
    uint64_t value = 0;
    for (uint32_t index = 0; index < count; index++) value |= (uint64_t)bytes[index] << (8u * index);
    return value;
}

size_t fixture_without_notify_head(const unsigned char *log, size_t bytes, unsigned char *out, size_t capacity) {
    size_t kept = bytes - HEADER_BYTES - RECORD_BYTES;
    if (bytes < HEADER_BYTES + RECORD_BYTES || (bytes - HEADER_BYTES) % RECORD_BYTES != 0 || kept + HEADER_BYTES > capacity) return 0;
    if ((load(log + HEADER_BYTES, 2) >> 8) != NOTIFY_BASE_BYTE) return 0;
    memcpy(out, log, HEADER_BYTES);
    store(out + HEADER_FIRST_SEQ_AT, load(log + HEADER_FIRST_SEQ_AT, 8) + 1u, 8);
    store(out + HEADER_CRC_AT, rawfile_crc32c(out, HEADER_CRC_AT), 4);
    memcpy(out + HEADER_BYTES, log + HEADER_BYTES + RECORD_BYTES, kept);
    return kept + HEADER_BYTES;
}

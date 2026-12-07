#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/books/src/books_convert_internal.h"

enum { LONE_HEAD = 8 };

static const char LENGTH[] = "text_length";
static const char NO_RECORD[] = "text_without_record";
static const char CUT[] = "text_cut";
static const char FIELD[] = "text_field";

static uint32_t owner_of(const unsigned char *old) {
    uint32_t owner = 0;
    memcpy(&owner, old, sizeof owner);
    return owner;
}

static bool rejects_family(const convert_old *head, const convert_old *record) {
    const books_convert_row *row = books_convert_row_of(record->type);
    if (row == NULL || row->commands == NULL) return false;
    return (head->type & BOOKS_CONVERT_FAMILY_MASK) == (record->type & BOOKS_CONVERT_FAMILY_MASK);
}

static int stage_of(const books_convert *books, uint32_t owner, uint8_t field) {
    for (int index = 0; index < BOOKS_CONVERT_STAGES; index++) {
        if (books_convert_stage_owns(&books->stage[index], owner, field)) return index;
    }
    return -1;
}

static bool member_follows(const books_convert *books, const convert_old *record) {
    old_recon_member_t member;
    if (books->hold.held != BOOKS_CONVERT_HELD_MEMBER || record->type != OLD_RECON_MEMBER_ADDED) return false;
    memcpy(&member, record->payload, sizeof member);
    if (member.match != books->hold.owner) return false;
    return member.note_len == 0 || books->stage[0].open == 0;
}

static bool part_follows(const books_convert *books, const convert_old *record) {
    textparts_part_t part;
    uint32_t owner = 0;
    const books_convert_row *row = books_convert_row_of(record->type);
    if (row == NULL || !row->text || (record->type & BOOKS_CONVERT_FAMILY_MASK) != (books->hold.items[0].type & BOOKS_CONVERT_FAMILY_MASK)) {
        return false;
    }
    if (!books_convert_part_of(record, &part, &owner) || owner != books->hold.owner) return false;
    return stage_of(books, owner, part.field) >= 0;
}

bool books_convert_keeps(const books_convert *books, const convert_old *record) {
    if (books->hold.held == BOOKS_CONVERT_HELD_NONE || books->hold.count >= BOOKS_CONVERT_ITEMS) return false;
    if (rejects_family(&books->hold.items[0], record)) return books->hold.held != BOOKS_CONVERT_HELD_LONE;
    return member_follows(books, record) || part_follows(books, record);
}

static convert_rc add_member(books_convert *books, const convert_old *record, convert *frame) {
    old_recon_member_t member;
    memcpy(&member, record->payload, sizeof member);
    if (member.note_len > OLD_RECON_NOTE_MAX) return books_convert_stop(frame, record->type, LENGTH, member.note_len);
    if (member.note_len > 0) books_convert_stage_open(&books->stage[0], member.match, OLD_RECON_TEXT_NOTE, member.note_len);
    return CONVERT_OK;
}

convert_rc books_convert_take(books_convert *books, const convert_old *record, convert *frame) {
    textparts_part_t part;
    uint32_t owner = 0;
    if (books_convert_part_of(record, &part, &owner)) {
        return books_convert_stage_apply(&books->stage[stage_of(books, owner, part.field)], &part, frame, record->type);
    }
    books->hold.items[books->hold.count++] = *record;
    if (record->type != OLD_RECON_MEMBER_ADDED) return CONVERT_OK;
    return add_member(books, record, frame);
}

static convert_rc check_lengths(const convert_old *record, books_convert_held held, convert *frame) {
    uint32_t count = 0;
    const books_convert_text *rows = books_convert_texts_of(held, &count);
    uint16_t codes = books_convert_codes_of(record->payload, held);
    for (uint32_t index = 0; index < count; index++) {
        uint16_t declared = books_convert_declared(&rows[index], record->payload, codes);
        if (declared > rows[index].capacity) return books_convert_stop(frame, record->type, LENGTH, declared);
    }
    return CONVERT_OK;
}

convert_rc books_convert_begin(books_convert *books, const convert_old *record, const books_convert_row *row, convert *frame) {
    books_convert_held held = (books_convert_held)row->held;
    convert_rc result = check_lengths(record, held, frame);
    if (result != CONVERT_OK) return result;
    memset(books->stage, 0, sizeof books->stage);
    books->hold.held = held;
    books->hold.count = 1;
    books->hold.owner = owner_of(record->payload);
    books->hold.items[0] = *record;
    books_convert_open_stages(books, record->payload, held, books_convert_codes_of(record->payload, held));
    return CONVERT_OK;
}

typedef struct lone_limit {
    uint16_t type;
    uint8_t field;
    uint16_t capacity;
} lone_limit;

static const lone_limit LONE_LIMITS[] = {
    {OLD_BANKBOOK_TEXT_SET, OLD_BANKBOOK_TEXT_NAME, OLD_BANKBOOK_NAME_MAX},
    {OLD_BANKBOOK_TEXT_SET, OLD_BANKBOOK_TEXT_REFERENCE, OLD_BANKBOOK_NAME_MAX},
    {OLD_BANKBOOK_TEXT_SET, OLD_BANKBOOK_TEXT_PARTY_ACCOUNT, OLD_BANKBOOK_PARTY_ACCOUNT_MAX},
    {OLD_RECON_TEXT_SET, OLD_RECON_TEXT_NOTE, OLD_RECON_NOTE_MAX},
    {OLD_RECON_TEXT_SET, OLD_RECON_TEXT_DISSOLVE, OLD_RECON_NOTE_MAX},
    {OLD_INVOICES_TEXT_SET, OLD_INVOICES_FIELD_SUPPLIER, OLD_INVOICES_SUPPLIER_MAX},
    {OLD_INVOICES_TEXT_SET, OLD_INVOICES_FIELD_VAT_NO, OLD_INVOICES_VAT_NO_MAX},
    {OLD_INVOICES_TEXT_SET, OLD_INVOICES_FIELD_NUMBER, OLD_INVOICES_NUMBER_MAX},
    {OLD_INVOICES_TEXT_SET, OLD_INVOICES_FIELD_PATH, OLD_INVOICES_PATH_MAX},
    {OLD_INVOICES_TEXT_SET, OLD_INVOICES_FIELD_DRIVE_ID, OLD_INVOICES_DRIVE_ID_MAX},
    {OLD_INVOICES_TEXT_SET, OLD_INVOICES_FIELD_READER_NOTE, OLD_INVOICES_NOTE_MAX},
    {OLD_INVOICES_TEXT_SET, OLD_INVOICES_FIELD_PERSON_NOTE, OLD_INVOICES_NOTE_MAX},
};

static uint16_t lone_capacity(uint16_t type, uint8_t field) {
    for (uint32_t index = 0; index < sizeof LONE_LIMITS / sizeof LONE_LIMITS[0]; index++) {
        if (LONE_LIMITS[index].type == type && LONE_LIMITS[index].field == field) return LONE_LIMITS[index].capacity;
    }
    return 0;
}

convert_rc books_convert_lone(books_convert *books, const convert_old *record, convert *frame) {
    textparts_part_t part;
    uint32_t owner = 0;
    uint16_t capacity;
    if (!books_convert_part_of(record, &part, &owner)) return books_convert_stop(frame, record->type, NO_RECORD, owner);
    capacity = lone_capacity(record->type, part.field);
    if (capacity == 0) return books_convert_stop(frame, record->type, FIELD, part.field);
    memset(books->stage, 0, sizeof books->stage);
    books->hold.held = BOOKS_CONVERT_HELD_LONE;
    books->hold.count = 1;
    books->hold.owner = owner;
    books->hold.lone_type = record->type;
    books->hold.lone_field = part.field;
    books->hold.items[0] = *record;
    books_convert_stage_open(&books->stage[0], owner, part.field, capacity);
    return books_convert_stage_apply(&books->stage[0], &part, frame, record->type);
}

static uint16_t lone_kind(uint16_t type) {
    if (type == OLD_RECON_TEXT_SET) return BOOKS_RECON_TEXT_SET;
    return type == OLD_BANKBOOK_TEXT_SET ? BOOKS_BANKBOOK_TEXT_SET : INVOICES_TEXT_SET;
}

static void lone_head(books_convert *books, uint16_t length) {
    unsigned char *payload = books->payload;
    memset(payload, 0, LONE_HEAD);
    memcpy(payload, &books->hold.owner, sizeof books->hold.owner);
    if (books->hold.lone_type == OLD_INVOICES_TEXT_SET) {
        memcpy(payload + 4, &length, sizeof length);
        payload[6] = books->hold.lone_field;
        return;
    }
    payload[4] = books->hold.lone_field;
    memcpy(payload + 6, &length, sizeof length);
}

static convert_rc write_lone(books_convert *books, convert *frame) {
    const books_convert_stage *stage = &books->stage[0];
    uint16_t length = stage->state.len;
    books_convert_out out = {lone_kind(books->hold.lone_type), LONE_HEAD + length, CONVERT_TIME_RULES, 0, length, &length, 1};
    if (!books_convert_stage_complete(stage)) return books_convert_stop(frame, books->hold.lone_type, CUT, books->hold.owner);
    lone_head(books, length);
    memcpy(books->payload + LONE_HEAD, stage->text, length);
    return books_convert_emit(books, frame, &out);
}

static convert_rc write_item(books_convert *books, const convert_old *item, convert *frame) {
    const books_convert_row *row = books_convert_row_of(item->type);
    return row->write(books, row, item->payload, frame);
}

convert_rc books_convert_flush(books_convert *books, convert *frame) {
    convert_rc result = CONVERT_OK;
    uint32_t count = books->hold.count;
    if (books->hold.held == BOOKS_CONVERT_HELD_NONE) return CONVERT_OK;
    if (books->hold.held == BOOKS_CONVERT_HELD_LONE) result = write_lone(books, frame);
    for (uint32_t index = 0; index < count && books->hold.held != BOOKS_CONVERT_HELD_LONE && result == CONVERT_OK; index++) {
        result = write_item(books, &books->hold.items[index], frame);
    }
    books->hold.held = BOOKS_CONVERT_HELD_NONE;
    books->hold.count = 0;
    memset(books->stage, 0, sizeof books->stage);
    return result;
}

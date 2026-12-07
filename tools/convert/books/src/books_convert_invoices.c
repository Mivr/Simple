#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/books/src/books_convert_internal.h"

enum { CORRECTABLE_CODES = 0x001A, CODE_COUNT = 3 };

static const char RESERVED[] = "reserved";
static const char FIELDS[] = "fields";
static const char PERSON[] = "person";
static const char DECIDED[] = "decided_utc";
static const char OUTCOME[] = "outcome";
static const char REVIEW[] = "review";
static const char CONFIDENCE[] = "confidence";
static const char NOTE_LEN[] = "note_len";
static const char CODES[] = "codes";
static const char VERDICT[] = "verdict";

static void file_event(invoices_file_added *event, const old_invoices_file_t *file, const books_convert_texts *texts) {
    memset(event, 0, sizeof *event);
    event->invoice = file->invoice;
    event->size = file->size;
    event->modified_utc = file->modified_utc;
    memcpy(event->checksum, file->checksum, sizeof event->checksum);
    event->path_len = texts->length[0];
    event->drive_id_len = texts->length[1];
    event->mime = file->mime;
    event->text_missing = texts->missing;
}

convert_rc books_convert_write_file(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame) {
    old_invoices_file_t file;
    invoices_file_added event;
    books_convert_texts texts;
    books_convert_shape shape = {INVOICES_FILE_ADDED, sizeof event, 2, CONVERT_TIME_WHEN, 0, &event};
    memcpy(&file, old, sizeof file);
    (void)row;
    if (!books_convert_zero(file.reserved, sizeof file.reserved)) return books_convert_stop(frame, shape.kind, RESERVED, file.reserved[0]);
    books_convert_gather(books, BOOKS_CONVERT_HELD_FILE, old, &texts);
    file_event(&event, &file, &texts);
    shape.when = file.seen_utc;
    return books_convert_finish(books, frame, &shape, &texts);
}

typedef struct code_slot {
    char *text;
    uint8_t *length;
} code_slot;

static void codes_into(const books_convert *books, const books_convert_texts *texts, const code_slot *slots) {
    for (uint32_t index = 0; index < CODE_COUNT; index++) {
        uint32_t stage = BOOKS_CONVERT_EIK_STAGE + index;
        memcpy(slots[index].text, books->stage[stage].text, texts->length[stage]);
        *slots[index].length = (uint8_t)texts->length[stage];
    }
}

static convert_rc reading_checked(const old_invoices_reading_t *old, convert *frame) {
    if (old->fields != 0) return books_convert_stop(frame, INVOICES_READING_SET, FIELDS, old->fields);
    if (old->person != 0) return books_convert_stop(frame, INVOICES_READING_SET, PERSON, old->person);
    if (old->decided_utc != 0) return books_convert_stop(frame, INVOICES_READING_SET, DECIDED, (uint64_t)old->decided_utc);
    return CONVERT_OK;
}

static void reading_event(invoices_reading_set *event, const old_invoices_reading_t *old, const books_convert_texts *texts) {
    memset(event, 0, sizeof *event);
    memcpy(event, old, offsetof(old_invoices_reading_t, outcome));
    event->review = old->review;
    event->supplier_len = texts->length[0];
    event->number_len = texts->length[1];
    event->vat_no_len = texts->length[2];
    event->note_len = texts->length[3];
    event->outcome = old->outcome;
    event->kind = old->kind;
    event->method = old->method;
    event->flags = old->flags;
    event->text_missing = texts->missing;
    memcpy(event->confidence, old->confidence, sizeof event->confidence);
}

convert_rc books_convert_write_reading(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame) {
    old_invoices_reading_t reading;
    invoices_reading_set event;
    books_convert_texts texts;
    books_convert_shape shape = {INVOICES_READING_SET, sizeof event, 4, CONVERT_TIME_RULES, 0, &event};
    code_slot slots[CODE_COUNT] = {{event.eik, &event.eik_len}, {event.bic, &event.bic_len}, {event.iban, &event.iban_len}};
    convert_rc result;
    memcpy(&reading, old, sizeof reading);
    (void)row;
    result = reading_checked(&reading, frame);
    if (result != CONVERT_OK) return result;
    books_convert_gather(books, BOOKS_CONVERT_HELD_READING, old, &texts);
    if (texts.pending != NULL) return books_convert_stop(frame, shape.kind, texts.pending, reading.invoice);
    reading_event(&event, &reading, &texts);
    codes_into(books, &texts, slots);
    return books_convert_finish(books, frame, &shape, &texts);
}

static convert_rc correction_checked(const old_invoices_reading_t *old, convert *frame) {
    uint16_t given = old->fields & CORRECTABLE_CODES;
    if (old->outcome != 0) return books_convert_stop(frame, INVOICES_CORRECTED, OUTCOME, old->outcome);
    if (old->review != 0) return books_convert_stop(frame, INVOICES_CORRECTED, REVIEW, old->review);
    if (!books_convert_zero(old->confidence, sizeof old->confidence)) {
        return books_convert_stop(frame, INVOICES_CORRECTED, CONFIDENCE, old->confidence[0]);
    }
    if (old->note_len != 0) return books_convert_stop(frame, INVOICES_CORRECTED, NOTE_LEN, old->note_len);
    if ((old->codes & (uint16_t)~given) != 0) return books_convert_stop(frame, INVOICES_CORRECTED, CODES, old->codes);
    return CONVERT_OK;
}

static void corrected_event(invoices_corrected *event, const old_invoices_reading_t *old, const books_convert_texts *texts) {
    memset(event, 0, sizeof *event);
    event->invoice = old->invoice;
    event->person = old->person;
    event->issued_day = old->issued_day;
    event->tax_day = old->tax_day;
    event->due_day = old->due_day;
    event->net_cents = old->net_cents;
    event->vat_cents = old->vat_cents;
    event->gross_cents = old->gross_cents;
    event->fields = old->fields;
    event->currency = old->currency;
    event->supplier_len = texts->length[0];
    event->number_len = texts->length[1];
    event->vat_no_len = texts->length[2];
    event->kind = old->kind;
    event->method = old->method;
    event->flags = old->flags;
    event->text_missing = texts->missing;
}

convert_rc books_convert_write_corrected(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame) {
    old_invoices_reading_t correction;
    invoices_corrected event;
    books_convert_texts texts;
    books_convert_shape shape = {INVOICES_CORRECTED, sizeof event, 3, CONVERT_TIME_WHEN, 0, &event};
    code_slot slots[CODE_COUNT] = {{event.eik, &event.eik_len}, {event.bic, &event.bic_len}, {event.iban, &event.iban_len}};
    convert_rc result;
    memcpy(&correction, old, sizeof correction);
    (void)row;
    result = correction_checked(&correction, frame);
    if (result != CONVERT_OK) return result;
    books_convert_gather(books, BOOKS_CONVERT_HELD_CORRECTED, old, &texts);
    if (texts.pending != NULL) return books_convert_stop(frame, shape.kind, texts.pending, correction.invoice);
    corrected_event(&event, &correction, &texts);
    codes_into(books, &texts, slots);
    shape.when = correction.decided_utc;
    return books_convert_finish(books, frame, &shape, &texts);
}

convert_rc books_convert_write_mark(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame) {
    old_invoices_mark_t mark;
    invoices_marked event;
    books_convert_texts texts;
    books_convert_shape shape = {INVOICES_MARKED, sizeof event, 1, CONVERT_TIME_WHEN, 0, &event};
    memcpy(&mark, old, sizeof mark);
    (void)row;
    if (mark.verdict != OLD_INVOICES_VERDICT_NOT_INVOICE) return books_convert_stop(frame, shape.kind, VERDICT, mark.verdict);
    if (!books_convert_zero(mark.reserved, sizeof mark.reserved)) return books_convert_stop(frame, shape.kind, RESERVED, mark.reserved[0]);
    books_convert_gather(books, BOOKS_CONVERT_HELD_MARKED, old, &texts);
    memset(&event, 0, sizeof event);
    event.invoice = mark.invoice;
    event.person = mark.person;
    event.note_len = texts.length[0];
    event.text_missing = texts.missing;
    shape.when = mark.decided_utc;
    return books_convert_finish(books, frame, &shape, &texts);
}

convert_rc books_convert_write_payment(books_convert *books, const books_convert_row *row, const unsigned char *old, convert *frame) {
    old_invoices_payment_t payment;
    invoices_payment_set event;
    books_convert_texts texts;
    books_convert_shape shape = {INVOICES_PAYMENT_SET, sizeof event, 1, CONVERT_TIME_WHEN, 0, &event};
    memcpy(&payment, old, sizeof payment);
    (void)row;
    if (!books_convert_zero(payment.reserved, sizeof payment.reserved)) {
        return books_convert_stop(frame, shape.kind, RESERVED, payment.reserved[0]);
    }
    books_convert_gather(books, BOOKS_CONVERT_HELD_PAYMENT, old, &texts);
    memset(&event, 0, sizeof event);
    memcpy(&event, &payment, offsetof(old_invoices_payment_t, paid_by));
    event.note_len = texts.length[0];
    event.paid_by = payment.paid_by;
    event.text_missing = texts.missing;
    shape.when = payment.decided_utc;
    return books_convert_finish(books, frame, &shape, &texts);
}

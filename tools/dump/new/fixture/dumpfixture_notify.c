#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "tools/convert/front/old/old_notify.h"
#include "tools/dump/new/fixture/dumpfixture.h"

enum {
    ID_BYTES = 16,
    FIRST_DAY = 20787,
    MONTH_TWO = 20819,
    DONE_LATER = 3600,
    KIND_SCHEDULE_UNAPPROVED = 0x0602,
    KIND_COVERAGE = 0x0603,
    KIND_LABOUR_FINDING = 0x0601,
    KIND_PAYMENT_OVERDUE = 0x0C01,
    KIND_INVOICE_UNPAID = 0x0E01,
    REASON_UNKNOWN = 2,
    REASON_NOT_DONE = 4
};

static const char long_note[] =
    "Called the supplier twice, caf\xc3\xa9 closed; waiting for the corrected invoice and the new delivery date, "
    "then payment goes out on the first working day.";

static void put_word(unsigned char *bytes, uint32_t offset, uint32_t value) {
    for (uint32_t index = 0; index < 4; index++) bytes[offset + index] = (uint8_t)(value >> (8u * index));
}

static void opened(uint16_t kind, int32_t night, const unsigned char *subject, const char *title) {
    old_notify_opened_t payload;
    size_t length = strlen(title);
    memset(&payload, 0, sizeof payload);
    payload.raised_utc = (int64_t)FIXTURE_FIRST_TIME + night;
    payload.amount_cents = 4128;
    memcpy(payload.subject, subject, ID_BYTES);
    memcpy(payload.title, title, length < sizeof payload.title ? length : sizeof payload.title);
    payload.night = night;
    payload.kind = kind;
    fixture_fact(OLD_NOTIFY_OPENED, &payload, sizeof payload);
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
    opened(KIND_SCHEDULE_UNAPPROVED, MONTH_TWO, month, "Schedule not approved");
    opened(KIND_COVERAGE, FIRST_DAY, night, "Staffing");
    opened(KIND_LABOUR_FINDING, FIRST_DAY - 1, finding, "Labour rule");
    opened(KIND_PAYMENT_OVERDUE, 0, other, "Other");
}

static void done(uint32_t notification, uint32_t person, uint32_t later, const char *note) {
    old_notify_done_t payload;
    core_str_t text = {note, strlen(note)};
    size_t count = textparts_count(text);
    memset(&payload, 0, sizeof payload);
    payload.notification = notification;
    payload.person = person;
    payload.done_utc = (int64_t)FIXTURE_FIRST_TIME + later;
    payload.note_len = (uint16_t)text.len;
    fixture_fact(OLD_NOTIFY_DONE, &payload, sizeof payload);
    for (size_t index = 0; index < count; index++) {
        textparts_part_t part;
        memset(&part, 0, sizeof part);
        textparts_make(text, index, &part);
        put_word(part.owner, 0, notification);
        part.field = OLD_NOTIFY_NOTE_FIELD;
        fixture_fact(OLD_NOTIFY_NOTE_SET, &part, sizeof part);
    }
}

static void rejected(uint32_t notification, uint16_t command, uint8_t reason) {
    old_notify_rejected_t payload;
    memset(&payload, 0, sizeof payload);
    payload.notification = notification;
    payload.command = command;
    payload.reason = reason;
    fixture_fact(OLD_NOTIFY_REJECTED, &payload, sizeof payload);
}

void fixture_notify_states(void) {
    unsigned char invoice[ID_BYTES] = {7};
    unsigned char other[ID_BYTES] = {1};
    opened(KIND_INVOICE_UNPAID, 0, invoice, "Invoice caf\xc3\xa9 unpaid");
    opened(KIND_PAYMENT_OVERDUE, 0, other, "Other again");
    done(2, 1, DONE_LATER, "");
    done(4, 2, DONE_LATER + 60, long_note);
    done(5, 1, DONE_LATER + 120, "Paid by transfer");
    done(2, 2, DONE_LATER + 180, "");
    rejected(9, OLD_NOTIFY_MARK_DONE, REASON_UNKNOWN);
    rejected(1, OLD_NOTIFY_PUT_NOTE, REASON_NOT_DONE);
}

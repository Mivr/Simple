#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "tools/convert/front/src/front_convert_internal.h"

enum { CONTROL_LAST = 0x1F, DELETE_BYTE = 0x7F };

static const uint16_t KINDS[] = {
    NOTIFY_KIND_LABOUR_FINDING, NOTIFY_KIND_SCHEDULE_UNAPPROVED, NOTIFY_KIND_COVERAGE,
    NOTIFY_KIND_PAYMENT_OVERDUE, NOTIFY_KIND_CARD_GAP, NOTIFY_KIND_ADAPTER_FAILING,
    NOTIFY_KIND_INVOICE_UNPAID, NOTIFY_KIND_STATEMENT_MISSING, NOTIFY_KIND_FISCAL_MISSING,
    NOTIFY_KIND_UNMATCHED, NOTIFY_KIND_MONTH_OPEN, NOTIFY_KIND_CLOSED_CHANGED,
};

static bool kind_known(uint16_t kind) {
    for (size_t index = 0; index < sizeof KINDS / sizeof KINDS[0]; index++) {
        if (KINDS[index] == kind) return true;
    }
    return false;
}

static uint32_t title_length(const old_notify_opened_t *old) {
    const char *zero = memchr(old->title, 0, OLD_NOTIFY_TITLE_BYTES);
    return zero == NULL ? OLD_NOTIFY_TITLE_BYTES : (uint32_t)(zero - old->title);
}

static bool printable(const char *text, uint32_t length) {
    const unsigned char *bytes = (const unsigned char *)text;
    uint32_t place = 0;
    while (place < length) {
        size_t sequence;
        if (bytes[place] <= CONTROL_LAST || bytes[place] == DELETE_BYTE) return false;
        sequence = json_utf8_seq_len(bytes + place, length - place);
        if (sequence == 0) return false;
        place += (uint32_t)sequence;
    }
    return true;
}

static bool title_fits(const old_notify_opened_t *old, uint32_t length) {
    const unsigned char *bytes = (const unsigned char *)old->title;
    if (length == 0 || !front_convert_zero(bytes + length, OLD_NOTIFY_TITLE_BYTES - length)) return false;
    return printable(old->title, length);
}

static const char *fault_of(const old_notify_opened_t *old, uint32_t length, uint64_t *value) {
    *value = old->reserved;
    if (old->reserved != 0) return "reserved";
    *value = old->kind;
    if (!kind_known(old->kind)) return "kind";
    *value = length;
    if (!title_fits(old, length)) return "title";
    *value = 0;
    if (front_convert_zero(old->subject, OLD_NOTIFY_SUBJECT_BYTES)) return "subject";
    return NULL;
}

static void fill(front_convert *front, const old_notify_opened_t *old, uint32_t length) {
    notify_opened event;
    memset(&event, 0, sizeof event);
    event.kind = old->kind;
    event.title_bytes = (uint16_t)length;
    event.night = old->night;
    event.amount_cents = old->amount_cents;
    memcpy(event.subject, old->subject, sizeof event.subject);
    memcpy(front->payload, &event, sizeof event);
    memcpy(front->payload + sizeof event, old->title, length);
}

convert_rc front_convert_opened(front_convert *front, const convert_old *record, convert *frame) {
    old_notify_opened_t old;
    front_convert_fault fault = {NOTIFY_OPENED, NULL, 0, false};
    front_convert_out out = {NOTIFY_OPENED, 0, CONVERT_TIME_WHEN, 0};
    uint32_t length;
    memcpy(&old, record->payload, sizeof old);
    length = title_length(&old);
    fault.field = fault_of(&old, length, &fault.value);
    if (fault.field == NULL && !front_convert_viva_room(front, &old)) {
        fault.field = "viva_failing_nights";
        fault.value = (uint64_t)FRONT_CONVERT_VIVA_NIGHTS + 1u;
    }
    if (fault.field != NULL) return front_convert_stop(front, frame, &fault);
    fill(front, &old, length);
    out.bytes = (uint32_t)sizeof(notify_opened) + length;
    out.when = old.raised_utc;
    return front_convert_emit(front, frame, &out);
}

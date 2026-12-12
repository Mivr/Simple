#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthchange/monthchange.h"
#include "tools/dump/new/money/src/dump_money_parts.h"

enum { FIRST_DAY = 10957, CLOSES_AT = 4, MONTH_BYTES = 4, BYTE_BITS = 8 };

static void put_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], int32_t month_day, uint32_t closes) {
    uint32_t bits = (uint32_t)month_day;
    memset(subject, 0, BOOKS_SUBJECT_BYTES);
    for (uint32_t index = 0; index < MONTH_BYTES; index++) subject[index] = (uint8_t)(bits >> (BYTE_BITS * index));
    subject[CLOSES_AT] = (uint8_t)closes;
}

static uint32_t print_month(dump_new_writer *writer, const monthchange_raises *raises, int32_t month_day) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    uint32_t raised = 0;
    for (uint32_t closes = 0; closes < MONTHCHANGE_CLOSES; closes++) {
        if (!monthchange_raised(raises, month_day, (uint8_t)closes)) continue;
        put_subject(subject, month_day, closes);
        dump_new_begin(writer, "monthchange.raised");
        dump_new_unsigned(writer, "kind", BOOKS_NOTIFY_CLOSED_CHANGED);
        dump_new_hex(writer, "subject", subject, BOOKS_SUBJECT_BYTES);
        dump_new_end(writer);
        raised++;
    }
    return raised;
}

static uint32_t pending_of(const monthchange_raises *raises) {
    uint32_t pending = 0;
    for (size_t index = 0; index < MONTHCHANGE_PENDING_CAP; index++) {
        if (raises->pending[index].used != 0) pending++;
    }
    return pending;
}

void dump_money_monthchange(dump_new_writer *writer) {
    const monthchange_raises *raises = dump_new_state_of(writer, "books.monthchange_raises", sizeof(monthchange_raises));
    int32_t month_day = eutime_month_first(FIRST_DAY);
    uint32_t raised = 0;
    if (raises == NULL) return;
    for (uint32_t index = 0; index < MONTHCHECK_MONTHS && dump_new_status(writer) == DUMP_NEW_OK; index++) {
        raised += print_month(writer, raises, month_day);
        month_day = eutime_month_next(month_day);
    }
    dump_new_begin(writer, "monthchange.counts");
    dump_new_unsigned(writer, "raised", raised);
    dump_new_unsigned(writer, "pending", pending_of(raises));
    dump_new_unsigned(writer, "pending_full", raises->n_pending_full);
    dump_new_unsigned(writer, "ignored", raises->n_ignored);
    dump_new_end(writer);
}

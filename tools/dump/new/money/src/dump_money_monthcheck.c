#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/monthcheck.h"
#include "tools/dump/new/money/src/dump_money_parts.h"

enum { FIRST_DAY = 10957, CLOSES_AT = 4, CLOSES_COUNT = 256, MONTH_BYTES = 4, BYTE_BITS = 8 };

typedef struct month_walk {
    dump_new_writer *writer;
    const monthcheck_raises *raises;
    uint16_t kind;
    uint32_t raised;
} month_walk;

static void put_month(uint8_t subject[BOOKS_SUBJECT_BYTES], uint32_t offset, int32_t month_day) {
    uint32_t bits = (uint32_t)month_day;
    for (uint32_t index = 0; index < MONTH_BYTES; index++) subject[offset + index] = (uint8_t)(bits >> (BYTE_BITS * index));
}

static void check_subject(month_walk *walk, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    if (!monthcheck_raised(walk->raises, walk->kind, subject)) return;
    dump_new_begin(walk->writer, "monthcheck.raised");
    dump_new_unsigned(walk->writer, "kind", walk->kind);
    dump_new_hex(walk->writer, "subject", subject, BOOKS_SUBJECT_BYTES);
    dump_new_end(walk->writer);
    walk->raised++;
}

static void check_numbered(month_walk *walk, int32_t month_day, uint32_t most) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    for (uint32_t number = 1; number <= most; number++) {
        memset(subject, 0, sizeof subject);
        subject[0] = (uint8_t)number;
        put_month(subject, 1, month_day);
        check_subject(walk, subject);
    }
}

static void check_month(month_walk *walk, int32_t month_day, uint32_t closes) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    for (uint32_t close = 0; close < closes; close++) {
        memset(subject, 0, sizeof subject);
        put_month(subject, 0, month_day);
        subject[CLOSES_AT] = (uint8_t)close;
        check_subject(walk, subject);
    }
}

static void check_kind(month_walk *walk) {
    int32_t month_day = eutime_month_first(FIRST_DAY);
    for (uint32_t index = 0; index < MONTHCHECK_MONTHS && dump_new_status(walk->writer) == DUMP_NEW_OK; index++) {
        if (walk->kind == BOOKS_NOTIFY_STATEMENT_MISSING) check_numbered(walk, month_day, BOOKS_ACCOUNTS_MAX);
        if (walk->kind == BOOKS_NOTIFY_FISCAL_MISSING) check_numbered(walk, month_day, BOOKS_DEVICES_MAX);
        if (walk->kind == BOOKS_NOTIFY_UNMATCHED || walk->kind == BOOKS_NOTIFY_MONTH_OPEN) check_month(walk, month_day, 1);
        if (walk->kind == BOOKS_NOTIFY_CLOSED_CHANGED) check_month(walk, month_day, CLOSES_COUNT);
        month_day = eutime_month_next(month_day);
    }
}

static uint32_t pending_of(const monthcheck_raises *raises) {
    uint32_t pending = 0;
    for (size_t index = 0; index < MONTHCHECK_PENDING_CAP; index++) {
        if (raises->pending[index].used != 0) pending++;
    }
    return pending;
}

void dump_money_monthcheck(dump_new_writer *writer) {
    const monthcheck_raises *raises = dump_new_state_of(writer, "books.monthcheck_raises", sizeof(monthcheck_raises));
    month_walk walk = {writer, raises, BOOKS_NOTIFY_STATEMENT_MISSING, 0};
    if (raises == NULL) return;
    for (; walk.kind <= BOOKS_NOTIFY_CLOSED_CHANGED; walk.kind++) check_kind(&walk);
    dump_new_begin(writer, "monthcheck.counts");
    dump_new_unsigned(writer, "raised", walk.raised);
    dump_new_unsigned(writer, "pending", pending_of(raises));
    dump_new_unsigned(writer, "pending_full", raises->n_pending_full);
    dump_new_unsigned(writer, "ignored", raises->n_ignored);
    dump_new_end(writer);
}

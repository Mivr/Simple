#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/books/src/books_convert_internal.h"

static const char INVOICES_POOL[] = "invoices_pool_bytes";
static const char BANKBOOK_POOL[] = "bankbook_pool_bytes";
static const char RECON_POOL[] = "recon_pool_bytes";
static const char TEXT_REFUSED[] = "text_refused";

bool books_convert_zero(const unsigned char *bytes, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

convert_rc books_convert_stop(convert *frame, uint16_t kind, const char *field, uint64_t value) {
    frame->report.system = BOOKS_CONVERT_SYSTEM;
    frame->report.kind = kind;
    frame->report.field = field;
    frame->report.in_tail = false;
    frame->report.value = value;
    return CONVERT_MAPPING;
}

static void fold_into(const ev_module *module, void *state, const ev_head *head, const unsigned char *payload) {
    for (uint16_t index = 0; index < module->selector_count; index++) {
        const ev_selector *selector = &module->selectors[index];
        for (uint16_t fold = 0; fold < selector->fold_count; fold++) {
            if (selector->folds[fold].kind != head->kind) continue;
            selector->folds[fold].fold((unsigned char *)state + selector->offset, head, payload);
        }
    }
}

static void shadow(books_convert *books, const ev_head *head) {
    uint16_t scope = (uint16_t)(head->kind / EV_SCOPE_KINDS);
    if (scope == INVOICES_SCOPE) fold_into(&money_invoices_module, &books->invoices, head, books->payload);
    if (scope != BOOKS_SCOPE) return;
    fold_into(&bankbook_module, &books->bankbook, head, books->payload);
    fold_into(&recon_module, &books->recon, head, books->payload);
}

static uint64_t refusals(const books_convert *books) {
    return (uint64_t)books->invoices.invoices.n_refused + books->bankbook.book.n_refused + books->recon.matches.n_refused;
}

static const char *pool_of(uint16_t kind) {
    if (kind / EV_SCOPE_KINDS == INVOICES_SCOPE) return INVOICES_POOL;
    return kind >= BOOKS_RECON_MEMBER_ADDED ? RECON_POOL : BANKBOOK_POOL;
}

static uint32_t room_of(const books_convert *books, uint16_t kind) {
    uint32_t used = books->recon.matches.pool_used;
    uint32_t cap = RECON_POOL_BYTES;
    if (kind / EV_SCOPE_KINDS == INVOICES_SCOPE) {
        used = books->invoices.invoices.text_used;
        cap = MONEY_INVOICES_POOL_BYTES;
    } else if (kind < BOOKS_RECON_MEMBER_ADDED) {
        used = books->bankbook.book.pool_used;
        cap = BANKBOOK_POOL_BYTES;
    }
    return used > cap ? 0 : cap - used;
}

static uint64_t pool_refusals(const books_convert *books, const books_convert_out *out) {
    uint32_t room = room_of(books, out->kind);
    uint64_t predicted = 0;
    if (out->kind / EV_SCOPE_KINDS != INVOICES_SCOPE) return out->text_bytes > room ? 1u : 0u;
    for (uint32_t index = 0; index < out->text_count; index++) {
        if (out->lengths[index] == 0) continue;
        if (out->lengths[index] > room) {
            predicted++;
            continue;
        }
        room -= out->lengths[index];
    }
    return predicted;
}

static convert_rc folded(books_convert *books, convert *frame, const books_convert_out *out, const ev_head *written) {
    uint64_t before = refusals(books);
    uint64_t predicted = pool_refusals(books, out);
    uint64_t rose;
    shadow(books, written);
    rose = refusals(books) - before;
    if (rose == 0) return CONVERT_OK;
    (void)books_convert_stop(frame, out->kind, rose == predicted ? pool_of(out->kind) : TEXT_REFUSED, out->text_bytes);
    frame->report.in_tail = true;
    return CONVERT_MAPPING;
}

convert_rc books_convert_emit(books_convert *books, convert *frame, const books_convert_out *out) {
    convert_event event = {BOOKS_CONVERT_SYSTEM, out->kind, out->bytes, books->payload, out->time, out->when};
    ev_head written;
    convert_rc result = convert_emit(frame, &event, &written);
    if (result != CONVERT_OK) return result;
    return folded(books, frame, out, &written);
}

convert_rc books_convert_rules(books_convert *books, convert *frame, uint16_t kind, uint32_t bytes) {
    books_convert_out out = {kind, bytes, CONVERT_TIME_RULES, 0, 0, NULL, 0};
    return books_convert_emit(books, frame, &out);
}

convert_rc books_convert_finish(books_convert *books, convert *frame, const books_convert_shape *shape, const books_convert_texts *texts) {
    books_convert_out out = {shape->kind, shape->fixed, shape->time, shape->when, texts->total, texts->length, shape->tail_rows};
    memcpy(books->payload, shape->event, shape->fixed);
    out.bytes += books_convert_append(books, books->payload + shape->fixed, texts, shape->tail_rows);
    return books_convert_emit(books, frame, &out);
}

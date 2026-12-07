#include <string.h>

#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/rules/tests/rules_model.h"
#include "systems/money/invoices/catalog/invoices_limits.h"

const char *const model_references[MODEL_TEXTS] = {
    NULL, "Monthly fee", "\xD0\xA2\xD0\x90\xD0\x9A\xD0\xA1\xD0\x90", "Payment of invoice 4711", "Goods 12 and 4712", "Transfer"};
const char *const model_parties[MODEL_PARTIES] = {NULL, "BG95EXMP12341012345678", "BG10EXMP55551012345678"};
const char *const model_numbers[MODEL_NUMBERS] = {NULL, "4711", "INV-4711", "12", "4712", "NO-NUMBER"};

bool rules_model_add(int64_t left, int64_t right, int64_t *sum) {
    if (right > 0 && left > INT64_MAX - right) return false;
    if (right < 0 && left < INT64_MIN - right) return false;
    *sum = left + right;
    return true;
}

int64_t model_gross(const model_invoice *invoice) {
    if (invoice->kind == INVOICES_KIND_CREDIT_NOTE && invoice->gross > 0) return -(int64_t)invoice->gross;
    return invoice->gross;
}

size_t model_linked(const model_world *world, uint8_t link, uint32_t ref, uint32_t *out) {
    size_t count = 0;
    for (uint32_t invoice = 1; invoice <= world->n_invoices && ref != 0; invoice++) {
        if (world->invoices[invoice - 1u].link != link || world->invoices[invoice - 1u].link_ref != ref) continue;
        if (out != NULL && count < MODEL_LINKED) out[count] = invoice;
        count++;
    }
    return count;
}

static int64_t model_signed(const model_entry *entry) {
    return entry->outgoing != 0 ? -(int64_t)entry->amount : (int64_t)entry->amount;
}

static int64_t model_known_base(const model_world *world, uint8_t kind, uint32_t ref) {
    if (ref == 0) return 0;
    if (kind == BOOKS_MEMBER_LINE) return ref <= world->n_lines ? world->lines[ref - 1u].cents : 0;
    if (kind == BOOKS_MEMBER_CASH) return ref <= world->n_entries ? model_signed(&world->entries[ref - 1u]) : 0;
    return ref <= world->n_invoices ? model_gross(&world->invoices[ref - 1u]) : 0;
}

static bool model_base(const model_world *world, uint8_t kind, uint32_t ref, int64_t *base) {
    *base = 0;
    if (kind == BOOKS_MEMBER_REQUEST) {
        if (ref == 0 || ref > world->n_requests || model_linked(world, INVOICES_PAID_BY_REQUEST, ref, NULL) != 0) {
            return false;
        }
        *base = world->requests[ref - 1u].amount;
        return true;
    }
    if (kind < BOOKS_MEMBER_LINE || kind > BOOKS_MEMBER_INVOICE) return false;
    *base = model_known_base(world, kind, ref);
    return true;
}

static int64_t model_allocated(const model_world *world, uint8_t kind, uint32_t ref) {
    if (ref == 0) return 0;
    if (kind == BOOKS_MEMBER_LINE) return ref <= world->n_lines ? world->lines[ref - 1u].allocated : 0;
    if (kind == BOOKS_MEMBER_CASH) return ref <= world->n_entries ? world->entries[ref - 1u].allocated : 0;
    if (kind == BOOKS_MEMBER_INVOICE) return ref <= world->n_invoices ? world->invoices[ref - 1u].allocated : 0;
    return ref <= world->n_requests ? world->requests[ref - 1u].allocated : 0;
}

static bool model_draft_sum(const model_world *world, uint8_t kind, uint32_t ref, int64_t *sum) {
    *sum = 0;
    if (!world->draft_used) return true;
    for (uint32_t place = 0; place < world->n_draft; place++) {
        if (world->draft[place].kind != kind || world->draft[place].ref != ref) continue;
        if (!rules_model_add(*sum, world->draft[place].cents, sum)) return false;
    }
    return true;
}

static bool model_subtract(int64_t left, int64_t right, int64_t *difference) {
    if (right != INT64_MIN) return rules_model_add(left, -right, difference);
    if (left >= 0) return false;
    *difference = left + INT64_MAX + 1;
    return true;
}

int64_t model_open(const model_world *world, uint8_t kind, uint32_t ref) {
    int64_t base = 0, drafted = 0, held = 0;
    if (!model_base(world, kind, ref, &base) || !model_draft_sum(world, kind, ref, &drafted)) return 0;
    if (!rules_model_add(model_allocated(world, kind, ref), drafted, &held)) return 0;
    if (!model_subtract(base, held, &base) || base == INT64_MIN) return 0;
    return base;
}

static bool model_line_settled(const model_world *world, uint32_t ref) {
    const model_line *line = &world->lines[ref - 1u];
    return line->voided != 0 || (line->allocated == line->cents && line->unbalanced == 0);
}

static bool model_entry_settled(const model_world *world, uint32_t ref) {
    const model_entry *entry = &world->entries[ref - 1u];
    return entry->voided != 0 || (entry->allocated == model_signed(entry) && entry->unbalanced == 0);
}

bool model_settled(const model_world *world, uint8_t kind, uint32_t ref) {
    if (ref == 0) return false;
    if (kind == BOOKS_MEMBER_LINE) return ref <= world->n_lines && model_line_settled(world, ref);
    return kind == BOOKS_MEMBER_CASH && ref <= world->n_entries && model_entry_settled(world, ref);
}

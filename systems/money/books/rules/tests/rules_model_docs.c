#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/rules/tests/rules_model.h"
#include "systems/money/invoices/catalog/invoices_limits.h"

typedef struct model_oldest {
    uint32_t ids[MODEL_OLDEST];
    int32_t days[MODEL_OLDEST];
    uint32_t count;
} model_oldest;

bool model_invoice_open(const model_world *world, uint32_t invoice, int64_t *open) {
    const model_invoice *held;
    if (invoice == 0 || invoice > world->n_invoices) return false;
    held = &world->invoices[invoice - 1u];
    if (model_gross(held) == 0 || held->kind == INVOICES_KIND_PROFORMA) return false;
    *open = model_open(world, BOOKS_MEMBER_INVOICE, invoice);
    return *open != 0 && (*open > 0) == (model_gross(held) > 0);
}

static bool model_request_fits(const model_world *world, const model_line *line, int64_t target, uint32_t request) {
    const model_request *held = &world->requests[request - 1u];
    int64_t day = eutime_local_day(held->utc, 7200);
    if (held->status != 1 && held->status != 2) return false;
    if ((int64_t)held->amount != target || held->iban != line->party || held->iban_len == MODEL_IBAN_BAD) return false;
    return day <= line->day && day >= (int64_t)line->day - 30 && held->matched != 1;
}

static bool model_request_rule(const model_world *world, model_item *item, int64_t target) {
    const model_line *line = &world->lines[item->item - 1u];
    model_candidate found;
    uint32_t seen = 0;
    memset(&found, 0, sizeof found);
    found.rule = 5;
    found.kind = BOOKS_MEMBER_REQUEST;
    found.ref_count = 1;
    for (uint32_t request = 1; request <= world->n_requests; request++) {
        if (!model_request_fits(world, line, target, request)) continue;
        found.refs[0] = request;
        model_keep(item, &found, &seen);
    }
    for (uint32_t place = 0; place < item->count; place++) item->candidates[place].certain = seen == 1 ? 1 : 0;
    return seen > 0;
}

static void model_oldest_add(const model_world *world, model_oldest *oldest, uint32_t invoice) {
    int32_t day = world->invoices[invoice - 1u].day;
    uint32_t place = oldest->count;
    if (place == MODEL_OLDEST && day >= oldest->days[MODEL_OLDEST - 1]) return;
    if (place == MODEL_OLDEST) place--;
    for (; place > 0 && oldest->days[place - 1u] > day; place--) {
        oldest->ids[place] = oldest->ids[place - 1u];
        oldest->days[place] = oldest->days[place - 1u];
    }
    oldest->ids[place] = invoice;
    oldest->days[place] = day;
    if (oldest->count < MODEL_OLDEST) oldest->count++;
}

typedef struct model_picks {
    uint32_t picks[MODEL_KEPT];
    uint32_t size;
    int64_t target;
} model_picks;

static bool model_picks_sum(const model_world *world, const model_oldest *oldest, const model_picks *chosen) {
    int64_t sum = 0, open = 0;
    for (uint32_t place = 0; place < chosen->size; place++) {
        if (!model_invoice_open(world, oldest->ids[chosen->picks[place]], &open) || !rules_model_add(sum, open, &sum)) return false;
    }
    return sum == chosen->target;
}

static bool model_advance(uint32_t *picks, uint32_t size, uint32_t count) {
    for (uint32_t place = size; place > 0; place--) {
        if (picks[place - 1u] >= count - size + place - 1u) continue;
        picks[place - 1u]++;
        for (uint32_t after = place; after < size; after++) picks[after] = picks[after - 1u] + 1u;
        return true;
    }
    return false;
}

static bool model_combine(const model_world *world, const model_oldest *oldest, int64_t target, model_candidate *found) {
    model_picks chosen = {.size = 0, .target = target};
    for (uint32_t size = 2; size <= MODEL_KEPT && size <= oldest->count; size++) {
        chosen.size = size;
        for (uint32_t place = 0; place < size; place++) chosen.picks[place] = place;
        do {
            if (!model_picks_sum(world, oldest, &chosen)) continue;
            for (uint32_t place = 0; place < size; place++) found->refs[place] = oldest->ids[chosen.picks[place]];
            found->ref_count = (uint8_t)size;
            return true;
        } while (model_advance(chosen.picks, size, oldest->count));
    }
    return false;
}

static bool model_iban_rule(const model_world *world, model_item *item, int64_t target) {
    static model_oldest oldest;
    model_candidate found;
    uint32_t seen = 0;
    int64_t open = 0;
    memset(&found, 0, sizeof found);
    oldest.count = 0;
    found.rule = 6;
    found.kind = BOOKS_MEMBER_INVOICE;
    for (uint32_t invoice = 1; invoice <= world->n_invoices; invoice++) {
        if (!model_invoice_open(world, invoice, &open)) continue;
        if (world->invoices[invoice - 1u].iban != world->lines[item->item - 1u].party) continue;
        model_oldest_add(world, &oldest, invoice);
        if (open != target) continue;
        found.refs[0] = invoice;
        found.ref_count = 1;
        model_keep(item, &found, &seen);
    }
    if (seen > 0 || !model_combine(world, &oldest, target, &found)) return seen > 0;
    model_keep(item, &found, &seen);
    return true;
}

static bool model_digits_in(const char *number, const char *reference) {
    char digits[49];
    size_t length = 0;
    for (size_t place = 0; number != NULL && number[place] != '\0'; place++) {
        if (number[place] < '0' || number[place] > '9') continue;
        if (length == 48) return false;
        digits[length++] = number[place];
    }
    digits[length] = '\0';
    return length > 0 && reference != NULL && strstr(reference, digits) != NULL;
}

static bool model_number_rule(const model_world *world, model_item *item, int64_t target) {
    const model_line *line = &world->lines[item->item - 1u];
    model_candidate found;
    uint32_t seen = 0;
    int64_t open = 0;
    memset(&found, 0, sizeof found);
    found.rule = 7;
    found.kind = BOOKS_MEMBER_INVOICE;
    found.ref_count = 1;
    for (uint32_t invoice = 1; invoice <= world->n_invoices; invoice++) {
        if (!model_invoice_open(world, invoice, &open) || open != target) continue;
        if (!model_digits_in(model_numbers[world->invoices[invoice - 1u].number], model_references[line->reference])) {
            continue;
        }
        found.refs[0] = invoice;
        model_keep(item, &found, &seen);
    }
    return seen > 0;
}

bool model_document_rules(const model_world *world, model_item *item) {
    const model_line *line = &world->lines[item->item - 1u];
    int64_t target = -model_open(world, BOOKS_MEMBER_LINE, item->item);
    if (line->party != 0 && model_request_rule(world, item, target)) return true;
    if (line->party != 0 && model_iban_rule(world, item, target)) return true;
    return line->reference != 0 && model_number_rule(world, item, target);
}

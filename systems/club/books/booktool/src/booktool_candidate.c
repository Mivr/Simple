#include "systems/club/books/booktool/src/booktool_match.h"

enum { RULE_CASH = 2, RULE_REQUEST = 5, RULE_LINKED = 8, RULE_CASH_ONLY = 9 };

static const char *const rule_words[] = {"",
                                         "own transfer",
                                         "cash deposit",
                                         "fee row",
                                         "card settlement",
                                         "payment request by IBAN",
                                         "invoice by IBAN",
                                         "invoice number in the reference",
                                         "cash entry linked to invoices",
                                         "cash correction"};

static size_t invoices_of(const booktool_run_t *run, const booktool_item_t *item,
                          const booktool_candidate_t *candidate, uint32_t *out) {
    size_t count, position;
    if (candidate->rule != RULE_LINKED) {
        for (position = 0; position < candidate->n_refs; position++) out[position] = candidate->refs[position];
        return candidate->n_refs;
    }
    count = booktool_linked_invoices(run, item->item, out, BOOKTOOL_LINKED_MAX);
    return count > BOOKTOOL_LINKED_MAX ? BOOKTOOL_LINKED_MAX : count;
}

void booktool_put_rule(core_buf_t *text, const booktool_run_t *run, const booktool_item_t *item,
                       const booktool_candidate_t *candidate) {
    core_buf_put_char(text, 'R');
    core_buf_put_u64(text, candidate->rule);
    core_buf_put_char(text, ' ');
    if (candidate->transit) {
        booktool_put(text, "in transit");
    } else if (candidate->rule == RULE_CASH && booktool_line_euro(run, item->item) < 0) {
        booktool_put(text, "cash withdrawal");
    } else if (candidate->rule == RULE_CASH_ONLY && candidate->reason != RECON_REASON_COUNT_DIFFERENCE) {
        booktool_put(text, "staff advance");
    } else if (candidate->rule < sizeof rule_words / sizeof rule_words[0]) {
        booktool_put(text, rule_words[candidate->rule]);
    }
}

static void put_invoices_what(core_buf_t *text, const booktool_run_t *run, const uint32_t *invoices, size_t count) {
    int64_t sum = 0;
    size_t position;
    booktool_put(text, count == 1 ? "invoice " : "invoices ");
    for (position = 0; position < count; position++) {
        if (position > 0) booktool_put(text, " + ");
        core_buf_put_u64(text, invoices[position]);
        sum += booktool_open(run, RECON_INVOICE, invoices[position]);
    }
    booktool_put(text, ", ");
    booktool_put_euro(text, sum);
    booktool_put(text, " open");
}

static booktool_why_t why_of(const booktool_candidate_t *candidate) {
    booktool_why_t why = {candidate->reason, candidate->undocumented, candidate->night, 0, {NULL, 0}};
    return why;
}

static void put_what(core_buf_t *text, const booktool_run_t *run, const booktool_item_t *item,
                     const booktool_candidate_t *candidate) {
    uint32_t invoices[BOOKTOOL_LINKED_MAX];
    booktool_why_t why = why_of(candidate);
    const bankbook_line_t *line;
    switch (candidate->kind) {
    case RECON_LINE:
        line = bankbook_line(run->book, candidate->refs[0]);
        booktool_put_item(text, run, RECON_LINE, candidate->refs[0]);
        booktool_put(text, " of ");
        booktool_put_label(text, run->book, line == NULL ? 0 : line->account);
        return;
    case RECON_CASH:
    case RECON_REQUEST: booktool_put_item(text, run, candidate->kind, candidate->refs[0]); return;
    case RECON_INVOICE: put_invoices_what(text, run, invoices, invoices_of(run, item, candidate, invoices)); return;
    default: booktool_put_why(text, run, &why); return;
    }
}

static void put_id_list(core_buf_t *text, const char *name, const uint32_t *ids, size_t count, bool *first) {
    size_t position;
    if (count == 0) return;
    booktool_put(text, *first ? "\"" : ",\"");
    *first = false;
    booktool_put(text, name);
    booktool_put(text, "\":[");
    for (position = 0; position < count; position++) {
        if (position > 0) core_buf_put_char(text, ',');
        core_buf_put_u64(text, ids[position]);
    }
    core_buf_put_char(text, ']');
}

static void put_word(core_buf_t *text, const char *name, core_str_t word, bool *first) {
    if (word.len == 0) return;
    booktool_put(text, *first ? "\"" : ",\"");
    *first = false;
    booktool_put(text, name);
    booktool_put(text, "\":\"");
    core_buf_put_str(text, word);
    core_buf_put_char(text, '"');
}

static size_t money_ids(const booktool_run_t *run, const booktool_item_t *item, const booktool_candidate_t *candidate,
                        uint8_t kind, uint32_t ids[2]) {
    const bankbook_line_t *mine = bankbook_line(run->book, item->item), *other;
    size_t count = 0;
    if ((item->source == BOOKTOOL_FROM_BANK) == (kind == RECON_LINE)) ids[count++] = item->item;
    if (candidate->kind != kind || candidate->n_refs == 0) return count;
    ids[count++] = candidate->refs[0];
    other = bankbook_line(run->book, candidate->refs[0]);
    if (kind == RECON_LINE && count == 2 && mine != NULL && other != NULL && other->booked_day < mine->booked_day) {
        ids[0] = candidate->refs[0];
        ids[1] = item->item;
    }
    return count;
}

static void put_arguments(core_buf_t *text, const booktool_run_t *run, const booktool_item_t *item,
                          const booktool_candidate_t *candidate) {
    uint32_t ids[BOOKTOOL_LINKED_MAX];
    booktool_why_t why = why_of(candidate);
    bool first = true;
    core_buf_put_char(text, '{');
    put_id_list(text, "line_ids", ids, money_ids(run, item, candidate, RECON_LINE, ids), &first);
    put_id_list(text, "cash_ids", ids, money_ids(run, item, candidate, RECON_CASH, ids), &first);
    if (candidate->kind == RECON_INVOICE) put_id_list(text, "invoice_ids", ids, invoices_of(run, item, candidate, ids),
                                                      &first);
    if (candidate->kind == RECON_REQUEST) put_id_list(text, "request_ids", candidate->refs, 1, &first);
    put_word(text, "reason", recon_reason_name(why.reason), &first);
    put_word(text, "class", recon_undocumented_name(why.undocumented), &first);
    if (why.night != 0) {
        booktool_put(text, first ? "\"night\":\"" : ",\"night\":\"");
        booktool_put_date(text, why.night);
        core_buf_put_char(text, '"');
    }
    core_buf_put_char(text, '}');
}

void booktool_put_candidate(core_buf_t *text, const booktool_run_t *run, const booktool_item_t *item,
                            const booktool_candidate_t *candidate) {
    booktool_put(text, candidate->certain ? "  -> certain: " : "  -> maybe: ");
    put_what(text, run, item, candidate);
    booktool_put(text, " (");
    booktool_put_rule(text, run, item, candidate);
    booktool_put(text, ") | match ");
    put_arguments(text, run, item, candidate);
    core_buf_put_char(text, '\n');
}

static bool add_request(const booktool_run_t *run, booktool_plan_t *plan, uint32_t request) {
    uint32_t invoices[BOOKTOOL_LINKED_MAX];
    size_t count = run->invoices == NULL ? 0 : invoices_of_request(run->invoices, request, invoices, BOOKTOOL_LINKED_MAX);
    size_t position;
    bool fits = count <= BOOKTOOL_LINKED_MAX;
    for (position = 0; position < count && position < BOOKTOOL_LINKED_MAX; position++) {
        fits = booktool_plan_add(run, plan, RECON_INVOICE, invoices[position]) && fits;
    }
    return booktool_plan_add(run, plan, RECON_REQUEST, request) && fits;
}

bool booktool_plan_candidate(const booktool_run_t *run, const booktool_item_t *item,
                             const booktool_candidate_t *candidate, booktool_plan_t *plan) {
    uint32_t ids[BOOKTOOL_LINKED_MAX];
    size_t count, position;
    bool fits = true;
    booktool_plan_reset(plan);
    plan->why = why_of(candidate);
    count = money_ids(run, item, candidate, RECON_LINE, ids);
    for (position = 0; position < count; position++) fits = booktool_plan_add(run, plan, RECON_LINE, ids[position]);
    count = money_ids(run, item, candidate, RECON_CASH, ids);
    for (position = 0; position < count; position++) fits = booktool_plan_add(run, plan, RECON_CASH, ids[position]);
    count = candidate->kind == RECON_INVOICE ? invoices_of(run, item, candidate, ids) : 0;
    for (position = 0; position < count && fits; position++) fits = booktool_plan_add(run, plan, RECON_INVOICE, ids[position]);
    if (candidate->kind == RECON_REQUEST && fits) fits = add_request(run, plan, candidate->refs[0]);
    if (candidate->kind == RECON_REASON && fits) fits = booktool_plan_add(run, plan, RECON_REASON, 0);
    return fits;
}

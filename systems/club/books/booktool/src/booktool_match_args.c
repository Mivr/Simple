#include "systems/club/books/booktool/src/booktool_match.h"

typedef struct {
    const char *name;
    const char *missing;
    uint8_t kind;
    uint32_t max_ref;
    uint32_t max_count;
} booktool_ids_t;

static const booktool_ids_t id_arrays[] = {
    {"line_ids", ": no line ", RECON_LINE, BANKBOOK_LINES_CAP, BOOKTOOL_LINE_IDS_MAX},
    {"cash_ids", ": no cash entry ", RECON_CASH, LEDGER_ENTRIES_CAP, BOOKTOOL_CASH_IDS_MAX},
    {"invoice_ids", ": no invoice ", RECON_INVOICE, INVOICES_CAP, BOOKTOOL_INVOICE_IDS_MAX},
    {"request_ids", ": no request ", RECON_REQUEST, PAYREQ_CAP, BOOKTOOL_REQUEST_IDS_MAX},
};

static const char amounts_message[] =
    "amounts: give euro above 0 with at most two decimals, at most 1000000, for keys line:<id>, cash:<id>, "
    "invoice:<id>, request:<id> or reason.";

static bool distinct_before(const json_value_t *array, size_t position, uint32_t id) {
    size_t earlier;
    uint32_t seen = 0;
    for (earlier = 0; earlier < position; earlier++) {
        if (booktool_whole_number(json_at(array, earlier), 1, BANKBOOK_LINES_CAP, &seen) && seen == id) return false;
    }
    return true;
}

static bool ids_well_formed(const json_value_t *array, const booktool_ids_t *ids) {
    size_t position;
    uint32_t id = 0;
    if (json_type(array) != JSON_ARRAY || json_len(array) > ids->max_count) return false;
    for (position = 0; position < json_len(array); position++) {
        if (!booktool_whole_number(json_at(array, position), 1, ids->max_ref, &id)) return false;
        if (!distinct_before(array, position, id)) return false;
    }
    return true;
}

static bool read_id_arrays(const json_value_t *args, core_buf_t *text) {
    size_t position;
    for (position = 0; position < sizeof id_arrays / sizeof id_arrays[0]; position++) {
        const json_value_t *array = booktool_arg(args, id_arrays[position].name);
        if (array == NULL || ids_well_formed(array, &id_arrays[position])) continue;
        booktool_put(text, id_arrays[position].name);
        booktool_put(text, ": give at most ");
        core_buf_put_u64(text, id_arrays[position].max_count);
        return booktool_fail(text, " different ids.");
    }
    return true;
}

static bool key_parts(core_str_t key, uint8_t *kind, uint32_t *ref) {
    static const char *const prefixes[] = {"", "line:", "cash:", "invoice:", "request:"};
    size_t position, length;
    uint64_t number = 0;
    *kind = RECON_REASON;
    *ref = 0;
    if (core_str_eq(key, core_str_from_cstr("reason"))) return true;
    for (position = 1; position < sizeof prefixes / sizeof prefixes[0]; position++) {
        core_str_t prefix = core_str_from_cstr(prefixes[position]);
        if (key.len > prefix.len && core_str_eq((core_str_t){key.ptr, prefix.len}, prefix)) break;
    }
    if (position == sizeof prefixes / sizeof prefixes[0]) return false;
    length = core_str_from_cstr(prefixes[position]).len;
    if (key.ptr[length] == '0' || key.len - length > BOOKTOOL_ID_DIGITS_MAX) return false;
    for (; length < key.len && key.ptr[length] >= '0' && key.ptr[length] <= '9'; length++) {
        number = number * 10u + (uint64_t)(key.ptr[length] - '0');
    }
    *kind = (uint8_t)position;
    *ref = (uint32_t)number;
    return length == key.len;
}

static bool read_amounts(const json_value_t *args, core_buf_t *text) {
    const json_value_t *amounts = booktool_arg(args, "amounts");
    size_t position;
    int64_t cents = 0;
    if (amounts == NULL) return true;
    if (json_type(amounts) != JSON_OBJECT) return booktool_fail(text, amounts_message);
    for (position = 0; position < json_len(amounts); position++) {
        uint8_t kind = 0;
        uint32_t ref = 0;
        if (!key_parts(json_key_at(amounts, position), &kind, &ref)) return booktool_fail(text, amounts_message);
        if (!booktool_cents(json_at(amounts, position), (int64_t)BOOKTOOL_ALLOCATION_UNITS * BOOKTOOL_CENTS_PER_UNIT,
                            &cents) ||
            cents <= 0) {
            return booktool_fail(text, amounts_message);
        }
    }
    return true;
}

static bool add_ids(const booktool_run_t *run, booktool_plan_t *plan, const json_value_t *args, size_t which,
                    bool *full) {
    const json_value_t *array = booktool_arg(args, id_arrays[which].name);
    size_t position;
    uint32_t id = 0;
    for (position = 0; array != NULL && position < json_len(array); position++) {
        if (!booktool_whole_number(json_at(array, position), 1, id_arrays[which].max_ref, &id)) continue;
        if (!booktool_plan_add(run, plan, id_arrays[which].kind, id)) *full = true;
    }
    return true;
}

static bool exists(const booktool_run_t *run, uint8_t kind, uint32_t ref) {
    switch (kind) {
    case RECON_LINE: return bankbook_line(run->book, ref) != NULL;
    case RECON_CASH: return run->ledger != NULL && ledger_entry(run->ledger, ref) != NULL;
    case RECON_INVOICE: return invoices_exists(run->invoices, ref);
    default: return run->requests != NULL && payreq_get(run->requests, ref) != NULL;
    }
}

static bool all_exist(const booktool_run_t *run, const json_value_t *args, core_buf_t *text) {
    size_t which, position;
    uint32_t id = 0;
    for (which = 0; which < sizeof id_arrays / sizeof id_arrays[0]; which++) {
        const json_value_t *array = booktool_arg(args, id_arrays[which].name);
        for (position = 0; array != NULL && position < json_len(array); position++) {
            if (!booktool_whole_number(json_at(array, position), 1, id_arrays[which].max_ref, &id)) continue;
            if (exists(run, id_arrays[which].kind, id)) continue;
            booktool_put(text, id_arrays[which].name);
            booktool_put(text, id_arrays[which].missing);
            core_buf_put_u64(text, id);
            return booktool_fail(text, ".");
        }
    }
    return true;
}

static bool planned(const booktool_run_t *run, const booktool_plan_t *plan, uint8_t kind, uint32_t ref) {
    size_t member;
    for (member = 0; member < plan->n_members; member++) {
        if (booktool_member_kind(run, member) == kind && booktool_member_ref(run, member) == ref) return true;
    }
    return false;
}

static void add_request_invoices(const booktool_run_t *run, booktool_plan_t *plan, const json_value_t *requests,
                                 bool *full) {
    uint32_t found[BOOKTOOL_LINKED_MAX], request = 0;
    size_t position, count, invoice;
    for (position = 0; requests != NULL && position < json_len(requests); position++) {
        if (!booktool_whole_number(json_at(requests, position), 1, PAYREQ_CAP, &request)) continue;
        count = invoices_of_request(run->invoices, request, found, BOOKTOOL_LINKED_MAX);
        if (count > BOOKTOOL_LINKED_MAX) *full = true;
        for (invoice = 0; invoice < count && invoice < BOOKTOOL_LINKED_MAX; invoice++) {
            if (planned(run, plan, RECON_INVOICE, found[invoice])) continue;
            if (!booktool_plan_add(run, plan, RECON_INVOICE, found[invoice])) *full = true;
        }
    }
}

static bool build_plan(const booktool_run_t *run, const json_value_t *args, booktool_plan_t *plan, core_buf_t *text) {
    bool full = false;
    plan->n_members = 0;
    (void)add_ids(run, plan, args, 0, &full);
    (void)add_ids(run, plan, args, 1, &full);
    (void)add_ids(run, plan, args, 2, &full);
    add_request_invoices(run, plan, booktool_arg(args, "request_ids"), &full);
    (void)add_ids(run, plan, args, 3, &full);
    if (plan->why.reason != 0 && !booktool_plan_add(run, plan, RECON_REASON, 0)) full = true;
    if (full) return booktool_fail(text, "line_ids: a match holds at most 32 items.");
    return true;
}

static bool has_ids(const json_value_t *array) {
    return array != NULL && json_len(array) > 0;
}

static bool each_rule(const json_value_t *args, const booktool_query_t *query, core_buf_t *text) {
    if (!query->each) return true;
    if (query->plan.why.reason != 0 && !has_ids(booktool_arg(args, "invoice_ids")) &&
        !has_ids(booktool_arg(args, "request_ids"))) {
        return true;
    }
    return booktool_fail(text, "each: give a reason and no invoice or request with each.");
}

static bool keys_named(const booktool_run_t *run, const booktool_plan_t *plan, const json_value_t *amounts,
                       core_buf_t *text) {
    size_t position;
    for (position = 0; amounts != NULL && position < json_len(amounts); position++) {
        core_str_t key = json_key_at(amounts, position);
        uint8_t kind = 0;
        uint32_t ref = 0;
        if (key_parts(key, &kind, &ref) && planned(run, plan, kind, ref)) continue;
        booktool_put(text, "amounts: ");
        booktool_put_arg_name(text, key);
        return booktool_fail(text, " is not an item of this match.");
    }
    return true;
}

static bool money_given(const json_value_t *args, core_buf_t *text) {
    if (has_ids(booktool_arg(args, "line_ids")) || has_ids(booktool_arg(args, "cash_ids"))) return true;
    return booktool_fail(text, "line_ids: give line_ids or cash_ids.");
}

static bool read_each(const json_value_t *args, bool *each, core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, "each");
    *each = false;
    if (given == NULL || json_get_bool(given, each)) return true;
    return booktool_fail(text, "each: give true or false.");
}

static bool read_formats(const booktool_run_t *run, const json_value_t *args, booktool_query_t *query,
                         core_buf_t *text) {
    if (!read_id_arrays(args, text) || !read_amounts(args, text)) return false;
    if (!booktool_read_why(run, args, &query->plan.why, text)) return false;
    return read_each(args, &query->each, text);
}

bool booktool_read_match(const booktool_run_t *run, const json_value_t *args, booktool_query_t *query,
                         core_buf_t *text) {
    static const char *const names[] = {"line_ids", "cash_ids", "invoice_ids", "request_ids", "amounts", "reason",
                                        "class",    "night",    "payee",       "note",        "each"};
    booktool_plan_reset(&query->plan);
    query->each = false;
    query->line_ids = booktool_arg(args, "line_ids");
    query->cash_ids = booktool_arg(args, "cash_ids");
    if (!booktool_args_object(args, text)) return false;
    if (!booktool_args_known(args, "", names, sizeof names / sizeof names[0], text)) return false;
    if (!read_formats(run, args, query, text) || !money_given(args, text) || !all_exist(run, args, text)) return false;
    if (!build_plan(run, args, &query->plan, text)) return false;
    if (!booktool_why_rules(args, &query->plan.why, text) || !each_rule(args, query, text)) return false;
    query->plan.amounts = booktool_arg(args, "amounts");
    return keys_named(run, &query->plan, query->plan.amounts, text);
}

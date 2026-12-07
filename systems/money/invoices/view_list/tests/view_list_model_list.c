#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/euro/euro.h"
#include "systems/money/invoices/view_list/tests/view_list_model.h"

typedef struct list_filter {
    uint8_t status;
    int32_t from_day;
    int32_t to_day;
    core_str_t supplier;
} list_filter;

typedef struct list_totals {
    int64_t euro_cents;
    uint32_t invoices;
    uint32_t other;
    uint32_t duplicates;
    uint32_t groups;
    uint32_t matched;
    model_group table[MODEL_GROUPS];
} list_totals;

static char fold(char letter) {
    return letter >= 'A' && letter <= 'Z' ? (char)(letter + 32) : letter;
}

static bool contains(core_str_t text, core_str_t part) {
    for (size_t offset = 0; offset + part.len <= text.len; offset++) {
        size_t position = 0;
        while (position < part.len && fold(text.ptr[offset + position]) == fold(part.ptr[position])) position++;
        if (position == part.len) return true;
    }
    return false;
}

static bool digits_only(core_str_t text) {
    for (size_t position = 0; position < text.len; position++) {
        if (text.ptr[position] < '0' || text.ptr[position] > '9') return false;
    }
    return true;
}

static bool in_window(const model_world *world, const list_filter *filter, uint32_t invoice) {
    int32_t day = money_invoices_date(world->invoices, invoice);
    if (filter->from_day != 0 && day < filter->from_day) return false;
    return filter->to_day == 0 || day <= filter->to_day;
}

static bool of_supplier(const model_world *world, const list_filter *filter, uint32_t invoice) {
    bool exact;
    if (filter->supplier.len == 0) return true;
    exact = core_str_eq(money_invoices_code(world->invoices, invoice, 2), filter->supplier);
    return digits_only(filter->supplier) ? exact : contains(model_slot_text(world, invoice, 1), filter->supplier);
}

static bool wanted(const model_world *world, const list_filter *filter, uint32_t invoice) {
    uint8_t pay;
    if (!in_window(world, filter, invoice) || !of_supplier(world, filter, invoice)) return false;
    if (filter->status == INVOICES_LIST_ALL) return true;
    if (filter->status == INVOICES_LIST_PROBLEMS) return money_invoices_problems(world->invoices, invoice) != 0;
    pay = model_pay_state(world, invoice);
    return filter->status == INVOICES_LIST_PAID ? pay == INVOICES_PAY_PAID : (pay == INVOICES_PAY_UNPAID || pay == INVOICES_PAY_REQUESTED);
}

static model_group *group_of(const model_world *world, list_totals *totals, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    for (uint32_t position = 0; position < totals->groups; position++) {
        const money_invoices_record *first = money_invoices_record_of(world->invoices, totals->table[position].first);
        if (first->iban == record->iban && memcmp(first->eik, record->eik, sizeof record->eik) == 0) return &totals->table[position];
    }
    if (totals->groups == MODEL_GROUPS) return NULL;
    totals->table[totals->groups] = (model_group){.first = invoice};
    return &totals->table[totals->groups++];
}

static void count_unpaid(const model_world *world, list_totals *totals, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    uint32_t twin = money_invoices_twin(world->invoices, invoice);
    model_group *group;
    int64_t euro = 0;
    if (!euro_from_cents(record->gross_cents, record->currency, &euro)) {
        totals->other++;
    } else if (twin != 0 && twin < invoice) {
        totals->duplicates++;
    } else {
        totals->euro_cents += euro;
        totals->invoices++;
        group = group_of(world, totals, invoice);
        if (group == NULL) return;
        group->invoices++;
        group->euro_cents += euro;
        if (model_pay_state(world, invoice) == INVOICES_PAY_REQUESTED) group->requested++;
    }
}

static void gather(const model_world *world, const list_filter *filter, list_totals *totals) {
    int64_t euro = 0;
    memset(totals, 0, sizeof *totals);
    for (uint32_t invoice = 1; invoice <= money_invoices_count(world->invoices); invoice++) {
        const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
        if (!wanted(world, filter, invoice)) continue;
        totals->matched++;
        if (filter->status == INVOICES_LIST_UNPAID) count_unpaid(world, totals, invoice);
        if (filter->status == INVOICES_LIST_PAID && euro_from_cents(record->gross_cents, record->currency, &euro)) {
            totals->euro_cents += euro;
            totals->invoices++;
        }
    }
}

static void put_group(model_text *text, const model_world *world, const model_group *group) {
    model_put_or(text, model_slot_text(world, group->first, 1), false, "(supplier not read)");
    view_list_model_put(text, " | EIK ");
    model_put_or(text, money_invoices_code(world->invoices, group->first, 2), false, "none");
    view_list_model_put(text, " | IBAN ");
    model_put_or(text, money_invoices_code(world->invoices, group->first, 4), false, "none");
    view_list_model_put(text, " | ");
    model_put_count(text, group->invoices, "invoice", "invoices");
    view_list_model_put(text, " | ");
    model_put_euro(text, group->euro_cents);
    if (group->requested > 0) {
        view_list_model_put(text, " | ");
        model_put_count(text, group->requested, "payment requested", "payments requested");
    }
    view_list_model_put(text, "\n");
}

static void put_unpaid_groups(model_text *text, const model_world *world, const list_totals *totals) {
    view_list_model_put(text, "To pay, by supplier and IBAN (");
    model_put_count(text, totals->groups, "group", "groups");
    view_list_model_put(text, "):\n");
    for (uint32_t position = 0; position < totals->groups && position < 30u; position++) put_group(text, world, &totals->table[position]);
    if (totals->groups > 30u) {
        model_put_count(text, totals->groups - 30u, "more group not shown.", "more groups not shown.");
        view_list_model_put(text, "\n");
    }
    view_list_model_put(text, "Total unpaid: ");
}

static void put_unpaid_notes(model_text *text, const list_totals *totals) {
    if (totals->other > 0) {
        view_list_model_put(text, "; ");
        model_put_u64(text, totals->other);
        view_list_model_put(text, " in other currencies not summed");
    }
    if (totals->duplicates > 0) {
        view_list_model_put(text, "; ");
        model_put_count(text, totals->duplicates, "possible duplicate not summed", "possible duplicates not summed");
    }
}

static void put_totals(model_text *text, const model_world *world, const list_filter *filter, const list_totals *totals) {
    if (totals->matched == 0 || (filter->status != INVOICES_LIST_UNPAID && filter->status != INVOICES_LIST_PAID)) return;
    if (filter->status == INVOICES_LIST_PAID) view_list_model_put(text, "Total paid: ");
    else put_unpaid_groups(text, world, totals);
    model_put_euro(text, totals->euro_cents);
    view_list_model_put(text, " in ");
    model_put_count(text, totals->invoices, "invoice", "invoices");
    if (filter->status == INVOICES_LIST_UNPAID) put_unpaid_notes(text, totals);
    view_list_model_put(text, ".\n");
}

static void put_header(model_text *text, const list_filter *filter, uint32_t matched) {
    static const char *const ones[] = {"", "unpaid invoice", "paid invoice", "file", "invoice with problems"};
    static const char *const manys[] = {"", "unpaid invoices", "paid invoices", "files", "invoices with problems"};
    if (matched == 0) {
        view_list_model_put(text, "No ");
        view_list_model_put(text, manys[filter->status]);
    } else {
        model_put_count(text, matched, ones[filter->status], manys[filter->status]);
    }
    if (filter->from_day != 0) {
        view_list_model_put(text, " from ");
        model_put_date(text, filter->from_day);
    }
    if (filter->to_day != 0) {
        view_list_model_put(text, " to ");
        model_put_date(text, filter->to_day);
    }
    if (filter->supplier.len > 0) {
        view_list_model_put(text, " of supplier \"");
        view_list_model_put_str(text, filter->supplier);
        view_list_model_put(text, "\"");
    }
    view_list_model_put(text, ".\n");
}

static size_t measure(const model_world *world, const list_filter *filter, const list_totals *totals) {
    static model_text scratch;
    scratch.len = 0;
    put_totals(&scratch, world, filter, totals);
    return scratch.len > 4096u ? scratch.len : 4096u;
}

static size_t warning_length(const model_world *world) {
    static model_text scratch;
    scratch.len = 0;
    model_put_warning(&scratch, world);
    return scratch.len;
}

typedef struct list_run {
    const model_call *call;
    list_filter filter;
    const list_totals *totals;
} list_run;

static int64_t page_limit(const list_run *run) {
    bool has_totals = run->totals->matched != 0 && (run->filter.status == INVOICES_LIST_UNPAID || run->filter.status == INVOICES_LIST_PAID);
    int64_t reserve = has_totals ? (int64_t)measure(run->call->world, &run->filter, run->totals) : 0;
    return (int64_t)MODEL_BUDGET - 128 - reserve - (int64_t)warning_length(run->call->world);
}

static uint64_t put_page(model_text *text, const list_run *run) {
    int64_t limit = page_limit(run);
    uint64_t index = 0;
    uint64_t shown = 0;
    for (uint32_t invoice = 1; invoice <= money_invoices_count(run->call->world->invoices); invoice++) {
        size_t before = text->len;
        if (run->call->answered->offset >= run->totals->matched) break;
        if (!wanted(run->call->world, &run->filter, invoice) || index++ < run->call->answered->offset) continue;
        model_put_invoice_line(text, run->call->world, invoice);
        if ((int64_t)text->len > limit) {
            text->len = before;
            break;
        }
        shown++;
    }
    return shown;
}

static void put_more(model_text *text, const list_run *run, uint64_t shown) {
    const invoices_answered_list *answered = run->call->answered;
    bool files = run->filter.status == INVOICES_LIST_ALL;
    if (answered->offset + shown >= run->totals->matched) return;
    model_put_count(text, run->totals->matched - answered->offset - shown, files ? "more file" : "more invoice",
                    files ? "more files" : "more invoices");
    view_list_model_put(text, " not shown; call again with offset ");
    model_put_u64(text, answered->offset + shown);
    view_list_model_put(text, " to see them.\n");
}

bool view_list_model_list(const model_call *call, model_text *text) {
    static list_totals totals;
    const invoices_answered_list *answered = call->answered;
    list_run run = {.call = call, .totals = &totals,
                    .filter = {.status = answered->status, .from_day = answered->from_day, .to_day = answered->to_day,
                               .supplier = {(const char *)call->tail + answered->text_bytes, answered->supplier_bytes}}};
    uint64_t shown;
    gather(call->world, &run.filter, &totals);
    put_header(text, &run.filter, totals.matched);
    shown = put_page(text, &run);
    put_more(text, &run, shown);
    put_totals(text, call->world, &run.filter, &totals);
    model_put_warning(text, call->world);
    return true;
}

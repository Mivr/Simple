#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/view_files/tests/view_files_model.h"

static uint32_t used_records(const fmodel_call *call) {
    uint32_t count = call->world->invoices->n_records;
    return count > MONEY_INVOICES_CAP ? MONEY_INVOICES_CAP : count;
}

static bool state_waits(const fmodel_call *call, uint32_t invoice) {
    return money_invoices_state_of(call->world->invoices, invoice) == INVOICES_NEW ||
           (call->answered->include_unreadable == 1 && money_invoices_state_of(call->world->invoices, invoice) == INVOICES_UNREADABLE);
}

static uint32_t matches(const fmodel_call *call) {
    uint32_t matched = 0;
    for (uint32_t invoice = 1; invoice <= used_records(call); invoice++) {
        if (state_waits(call, invoice)) matched++;
    }
    return matched;
}

static size_t warning_bytes(const fmodel_call *call) {
    static fmodel_text scratch;
    scratch.len = 0;
    fmodel_put_warning(&scratch, call->world);
    return scratch.len;
}

static uint32_t put_page(const fmodel_call *call, fmodel_text *text, size_t limit) {
    uint32_t seen = 0;
    uint32_t shown = 0;
    for (uint32_t invoice = 1; invoice <= used_records(call); invoice++) {
        size_t mark = text->len;
        if (!state_waits(call, invoice)) continue;
        if (seen++ < call->answered->offset) continue;
        fmodel_put_invoice_line(text, call->world, invoice);
        if (text->len > limit) {
            text->len = mark;
            break;
        }
        shown++;
    }
    return shown;
}

bool fmodel_waiting(const fmodel_call *call, fmodel_text *text) {
    uint32_t matched = matches(call);
    uint64_t offset = call->answered->offset;
    uint64_t shown = 0;
    size_t start = text->len;
    if (matched == 0) {
        fmodel_put(text, "No files waiting to be read.\n");
    } else {
        fmodel_put_count(text, matched, "file", "files");
        fmodel_put(text, " waiting to be read");
        fmodel_put(text, call->answered->include_unreadable == 1 ? " or read again.\n" : ".\n");
    }
    if (offset < matched) shown = put_page(call, text, start + FMODEL_BUDGET - 128 - warning_bytes(call));
    if (offset + shown < matched) {
        fmodel_put_count(text, matched - offset - shown, "more file", "more files");
        fmodel_put(text, " not shown; call again with offset ");
        fmodel_put_u64(text, offset + shown);
        fmodel_put(text, " to see them.\n");
    }
    fmodel_put_warning(text, call->world);
    return true;
}

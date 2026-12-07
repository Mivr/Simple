#include <string.h>

#include "systems/money/invoices/invoices/tests/invoices_model.h"

static const int64_t model_micros = 1000000;

typedef struct model_command {
    uint16_t kind;
    uint32_t least;
    void (*rule)(const model_run *run);
} model_command;

static const model_command model_commands[] = {
    {INVOICES_SUBMIT_FILE, sizeof(invoices_submit_file), model_file},
    {INVOICES_SUBMIT_READING, sizeof(invoices_submit_reading), model_reading},
    {INVOICES_CORRECT, sizeof(invoices_correct), model_correct},
    {INVOICES_LINK_PAYMENT, sizeof(invoices_link_payment), model_link},
    {INVOICES_UNLINK_PAYMENT, sizeof(invoices_unlink_payment), model_unlink},
    {INVOICES_MARK_NOT_INVOICE, sizeof(invoices_mark_not_invoice), invoices_model_mark},
    {INVOICES_SET_PAYMENT, sizeof(invoices_set_payment), model_set},
};

void invoices_model_handle(const model_world *world, const bench_record *request, int64_t time_us, model_output *output) {
    model_run run = {.world = world, .request = request, .output = output};
    run.seconds = time_us == INT64_MIN ? 0 : time_us / model_micros;
    memset(output, 0, sizeof *output);
    for (uint32_t index = 0; index < sizeof model_commands / sizeof model_commands[0]; index++) {
        if (model_commands[index].kind != request->kind) continue;
        if (request->length >= model_commands[index].least) model_commands[index].rule(&run);
        return;
    }
}

bool model_call_ok(const call_request *call) {
    bool ticket = call->ticket.tool <= CALL_TOOL_MAX && call->ticket.reserved == 0 && call->ticket.caller >= 1 &&
                  call->ticket.caller <= 3;
    bool address = call->address.system >= 1 && call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1 &&
                   call->address.slot <= CALL_SLOT_MAX;
    return ticket && address && call->args_bytes <= CALL_ARGS_MAX;
}

bool model_zero(const void *bytes, uint32_t count) {
    const unsigned char *byte = bytes;
    uint32_t sum = 0;
    for (uint32_t place = 0; place < count; place++) sum |= byte[place];
    return sum == 0;
}

model_text model_tail(const bench_record *request, uint32_t fixed, uint32_t skip, uint32_t length) {
    model_text text = {.bytes = request->bytes + fixed + skip, .length = length};
    return text;
}

bool model_tail_is(const bench_record *request, uint32_t fixed, uint32_t total) {
    return request->length - fixed == total;
}

bool invoices_model_day_ok(int32_t day) {
    return day == 0 || (day >= 10957 && day <= 47481);
}

bool model_cents_ok(int32_t cents) {
    return cents >= -100000000 && cents <= 100000000;
}

uint32_t model_clamp(uint32_t value, uint32_t most) {
    return value > most ? 0u : value;
}

void invoices_model_put(model_output *output, uint16_t kind, const void *fixed, uint32_t fixed_bytes) {
    bench_record *record;
    if (output->count >= BENCH_RECORDS) return;
    record = &output->record[output->count++];
    record->kind = kind;
    record->length = fixed_bytes;
    memcpy(record->bytes, fixed, fixed_bytes);
}

void invoices_model_put_text(model_output *output, model_text text) {
    bench_record *record = &output->record[output->count - 1u];
    if (text.length > 0u) memcpy(record->bytes + record->length, text.bytes, text.length);
    record->length += text.length;
}

void model_reject(model_output *output, uint32_t invoice, uint32_t reference, uint16_t command) {
    invoices_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.invoice = invoice;
    rejected.reference = reference;
    rejected.command = command;
    invoices_model_put(output, INVOICES_REJECTED, &rejected, sizeof rejected);
}

void model_reason(model_output *output, uint8_t reason) {
    bench_record *record = &output->record[output->count - 1u];
    invoices_rejected rejected;
    memcpy(&rejected, record->bytes, sizeof rejected);
    rejected.reason = reason;
    memcpy(record->bytes, &rejected, sizeof rejected);
}

#include <string.h>

#include "systems/money/books/monthcheck/src/monthcheck_glue.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

enum { COPY_BYTES = 256, READS = 9, WORLD_SYSTEM = 2 };

static world_output outputs[WORLD_OUTPUTS];
static world_output wake_output;
static uint32_t reserves;
static uint32_t commits;
static uint32_t wakes;
static bool wake_open;

static unsigned char *sink_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    uint32_t index;
    (void)out;
    wake_open = kind == BOOKS_CLOCK_WAKE;
    if (wake_open) return length <= WORLD_OUTPUT_BYTES ? wake_output.bytes : NULL;
    index = reserves;
    reserves++;
    if (index >= WORLD_OUTPUTS || length > WORLD_OUTPUT_BYTES) return NULL;
    outputs[index].kind = kind;
    outputs[index].length = length;
    memset(outputs[index].bytes, 0, sizeof outputs[index].bytes);
    return outputs[index].bytes;
}

static void sink_commit(ev_out *out) {
    (void)out;
    if (wake_open) {
        wake_open = false;
        wakes++;
        return;
    }
    commits++;
}

static void *sink_scratch(ev_out *out, uint32_t *bytes) {
    static _Alignas(8) unsigned char room[sizeof(monthcheck_raises)];
    (void)out;
    memset(room, 0, sizeof room);
    *bytes = sizeof room;
    return room;
}

uint32_t world_wakes(void) {
    return wakes;
}

static const ev_handler *handler_of(uint16_t kind) {
    for (uint16_t index = 0; index < monthcheck_module.handler_count; index++) {
        if (monthcheck_module.handlers[index].kind == kind) return &monthcheck_module.handlers[index];
    }
    return NULL;
}

static void view_reads(ev_view_read reads[READS]) {
    world_states *world = world_now();
    const void *states[READS] = {&world->mine.raises, &world->bankbook.book, &world->monthend.months,
                                 &world->recon.matches, &world->fiscal.book, &world->ledger.ledger,
                                 &world->invoices.invoices, &world->sales.sales, &world->venue.venue};
    for (uint32_t index = 0; index < READS; index++) {
        reads[index] = (ev_view_read){.state = states[index], .bytes = monthcheck_module.reads[index].bytes};
    }
}

uint32_t world_send(uint16_t kind, const void *payload, uint32_t length) {
    static _Alignas(8) unsigned char copy[COPY_BYTES];
    ev_view_read reads[READS];
    ev_view view = {.reads = reads, .read_count = READS, .system = WORLD_SYSTEM};
    ev_out out = {.reserve = sink_reserve, .commit = sink_commit, .scratch = sink_scratch, .host = NULL};
    ev_head head = {.len = length, .kind = kind, .seq = world_now()->next_seq, .time_us = world_time_us()};
    const ev_handler *handler = handler_of(kind);
    reserves = 0;
    commits = 0;
    wakes = 0;
    wake_open = false;
    world_now()->next_seq++;
    if (handler == NULL || length < handler->least || length > sizeof copy) return 0;
    view_reads(reads);
    memcpy(copy, payload, length);
    handler->handle(&view, &head, copy, &out);
    return commits < WORLD_OUTPUTS ? commits : WORLD_OUTPUTS;
}

const world_output *world_output_at(uint32_t index) {
    return index < commits && index < WORLD_OUTPUTS ? &outputs[index] : NULL;
}

uint32_t world_tick_alone(int64_t now_s) {
    clock_tick tick = {.missed = 0, .reserved = 0};
    world_time(now_s);
    return world_send(BOOKS_CLOCK_TICK, &tick, sizeof tick);
}

bool world_deliver(const world_output *output) {
    notify_raise raise;
    notify_opened opened;
    if (output == NULL || output->kind != MONTHCHECK_SLOT_NOTIFY_RAISE || output->length < sizeof raise) return false;
    memcpy(&raise, output->bytes, sizeof raise);
    if (!world_fold(WORLD_TO_MINE, MONTHCHECK_SLOT_NOTIFY_RAISE, output->bytes, output->length)) return false;
    memset(&opened, 0, sizeof opened);
    opened.kind = raise.kind;
    opened.night = raise.night;
    opened.amount_cents = raise.amount_cents;
    memcpy(opened.subject, raise.subject, sizeof opened.subject);
    world_now()->opened++;
    return world_fold(WORLD_TO_MINE, MONTHCHECK_SLOT_NOTIFY_OPENED, &opened, sizeof opened);
}

static void decode(const world_output *output, world_raise *raise) {
    notify_raise fixed;
    uint32_t title;
    memset(raise, 0, sizeof *raise);
    memcpy(&fixed, output->bytes, sizeof fixed);
    raise->kind = fixed.kind;
    raise->amount_cents = fixed.amount_cents;
    memcpy(raise->subject, fixed.subject, sizeof raise->subject);
    title = output->length - (uint32_t)sizeof fixed;
    if (title > WORLD_TITLE_BYTES) title = WORLD_TITLE_BYTES;
    memcpy(raise->title, output->bytes + sizeof fixed, title);
}

uint32_t world_tick(int64_t now_s, world_raise *raise) {
    uint32_t count = world_tick_alone(now_s);
    uint32_t raised = 0;
    if (raise != NULL) memset(raise, 0, sizeof *raise);
    for (uint32_t index = 0; index < count; index++) {
        const world_output *output = world_output_at(index);
        if (output->kind != MONTHCHECK_SLOT_NOTIFY_RAISE || output->length < sizeof(notify_raise)) continue;
        if (raise != NULL && raised == 0) decode(output, raise);
        if (world_deliver(output)) raised++;
    }
    return raised;
}

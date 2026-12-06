#include "systems/money/invoices/invoices_lines/tests/invoices_lines_bench.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { MICROSECONDS = 1000000, SHOWN_BYTES = ROWS_TEXT_MAX + 1, REPLY_BYTES = 70000, WORD_BYTES = 64 };

typedef struct ilb_scene {
    ilb_draw draw;
    invoices_lines_world world;
    uint32_t invoice;
    uint32_t reserved;
} ilb_scene;

static money_invoices_slice staged_invoices;
static money_ledger_shared_ledger staged_ledger;
static money_bank_bank staged_bank;
static money_venue_venue staged_venue;
static int64_t now_us;
static char shown_text[SHOWN_BYTES];
static _Alignas(8) unsigned char reply_bytes[REPLY_BYTES];

void ilb_clear(void) {
    memset(&staged_invoices, 0, sizeof staged_invoices);
    memset(&staged_ledger, 0, sizeof staged_ledger);
    memset(&staged_bank, 0, sizeof staged_bank);
    memset(&staged_venue, 0, sizeof staged_venue);
    now_us = 0;
}

money_invoices_slice *ilb_invoices(void) {
    return &staged_invoices;
}

money_ledger_shared_ledger *ilb_ledger(void) {
    return &staged_ledger;
}

money_bank_bank *ilb_bank(void) {
    return &staged_bank;
}

money_venue_venue *ilb_venue(void) {
    return &staged_venue;
}

int64_t ilb_time_us(void) {
    return now_us;
}

void ilb_set_now(int64_t seconds) {
    now_us = seconds * MICROSECONDS;
}

int32_t ilb_day(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return day;
}

int64_t ilb_local(const char *date, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(ilb_day(date), hour * ILB_HOUR_S + minute * ILB_MINUTE_S, MONEY_INVOICES_UTC_OFFSET_S);
}

invoices_lines_world ilb_world(void) {
    invoices_lines_world world = {.invoices = &staged_invoices, .ledger = &staged_ledger, .bank = &staged_bank,
                                  .venue = &staged_venue};
    world.today = eutime_local_day(now_us / MICROSECONDS, MONEY_INVOICES_UTC_OFFSET_S);
    return world;
}

static void scene_fill(rows *builder, const void *subject) {
    const ilb_scene *scene = subject;
    scene->draw(builder, &scene->world, scene->invoice);
}

static const char *render(const ilb_scene *scene) {
    call_reply fixed;
    core_buf_t buffer;
    rows_reply reply = {.fill = scene_fill, .subject = scene};
    uint32_t total = rows_prepare(&reply, 1, &fixed);
    shown_text[0] = 0;
    if (total == 0u || total > sizeof reply_bytes) return shown_text;
    rows_fill(&reply, reply_bytes, total);
    if (!core_buf_init(&buffer, shown_text, ROWS_TEXT_MAX)) return shown_text;
    if (rows_render(reply_bytes, total, &buffer) != ROWS_RENDERED) return shown_text;
    shown_text[core_buf_str(&buffer).len] = 0;
    return shown_text;
}

const char *ilb_shown_for(ilb_draw draw, uint32_t invoice) {
    ilb_scene scene = {.draw = draw, .world = ilb_world(), .invoice = invoice};
    return render(&scene);
}

const char *ilb_shown(ilb_draw draw) {
    return ilb_shown_for(draw, 0);
}

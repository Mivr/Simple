#include "systems/money/books/view_pnl/tests/view_pnl_fuzz_seed.h"

#include <string.h>

#include "systems/money/books/view_pnl/tests/view_pnl_bench.h"

enum { MONTHS = 4, EIKS = 8, NIGHTS = 5 };

static const int64_t extremes[] = {0, 1, -1, 100, -100, 123456, -123456, INT64_MAX, INT64_MIN, INT64_MIN + 1};
static const char *const months[MONTHS] = {"2026-10-01", "2026-11-01", "2026-12-01", "2026-11-01"};
static const char *const nights[NIGHTS] = {"2026-10-31", "2026-11-01", "2026-11-14", "2026-11-30", "2026-12-01"};
static const char *const eiks[EIKS] = {"204000028", "204000035", "204000010", "2040000280001", "204000042", "204000074",
                                       "204000050", ""};
static const char *const names[] = {NULL, "Example Ltd", "Other Co", "Ice;Ltd"};
static const uint16_t currencies[] = {VP_EUR, VP_EUR, VP_EUR, VP_BGN, VP_USD};
static const uint8_t reasons[] = {BOOKS_REASON_FEE, BOOKS_REASON_SALARY, BOOKS_REASON_CONTRIBUTIONS, BOOKS_REASON_OTHER_TAX,
                                  BOOKS_REASON_VAT, BOOKS_REASON_UNDOCUMENTED, BOOKS_REASON_UNDOCUMENTED};

fuzz_cursor view_pnl_fuzz_start(const uint8_t *data, size_t size) {
    fuzz_cursor source = {.data = data, .size = size, .state = 14695981039346656037u};
    for (size_t place = 0; place < size; place++) source.state = (source.state ^ data[place]) * 1099511628211u;
    return source;
}

uint8_t view_pnl_fuzz_byte(fuzz_cursor *source) {
    if (source->index < source->size) return source->data[source->index++];
    source->state ^= source->state << 13;
    source->state ^= source->state >> 7;
    source->state ^= source->state << 17;
    return (uint8_t)(source->state >> 24);
}

uint32_t view_pnl_fuzz_pick(fuzz_cursor *source, size_t count) {
    return (uint32_t)(view_pnl_fuzz_byte(source) % count);
}

uint32_t view_pnl_fuzz_word(fuzz_cursor *source) {
    uint32_t value = 0;
    for (int shift = 0; shift < 32; shift += 8) value |= (uint32_t)view_pnl_fuzz_byte(source) << shift;
    return value;
}

int64_t view_pnl_fuzz_wide(fuzz_cursor *source) {
    if (view_pnl_fuzz_byte(source) % 3u == 0) return extremes[view_pnl_fuzz_pick(source, sizeof extremes / sizeof extremes[0])];
    return (int64_t)((uint64_t)view_pnl_fuzz_word(source) << 32 | view_pnl_fuzz_word(source)) % 100000000;
}

int64_t view_pnl_fuzz_modest(fuzz_cursor *source) {
    return view_pnl_fuzz_byte(source) % 8u == 0 ? view_pnl_fuzz_wide(source) : (int64_t)(view_pnl_fuzz_word(source) % 200001u) - 100000;
}

const char *view_pnl_fuzz_month(fuzz_cursor *source) {
    return months[view_pnl_fuzz_pick(source, MONTHS)];
}

const char *fuzz_eik(fuzz_cursor *source) {
    return eiks[view_pnl_fuzz_pick(source, EIKS)];
}

static void seed_invoices(fuzz_cursor *source) {
    uint32_t total = view_pnl_fuzz_pick(source, 14);
    for (uint32_t place = 0; place < total; place++) {
        vp_invoice_seed seed = {.kind = (uint8_t)(view_pnl_fuzz_pick(source, 12) == 0u ? INVOICES_KIND_PROFORMA : 1u + view_pnl_fuzz_pick(source, 3)),
                                .currency = currencies[view_pnl_fuzz_pick(source, 5)], .net_cents = (int32_t)(view_pnl_fuzz_modest(source) % 90000),
                                .gross_cents = (int32_t)(view_pnl_fuzz_modest(source) % 90000),
                                .tax_day = view_pnl_fuzz_pick(source, 3) == 0u ? nights[view_pnl_fuzz_pick(source, NIGHTS)] : NULL,
                                .issued_day = view_pnl_fuzz_pick(source, 8) == 0u ? NULL : nights[view_pnl_fuzz_pick(source, NIGHTS)],
                                .eik = fuzz_eik(source), .supplier = names[view_pnl_fuzz_pick(source, 4)]};
        (void)vp_invoice(&seed);
    }
}

static void seed_classes(fuzz_cursor *source) {
    for (uint32_t place = 0; place < EIKS - 1u; place++) {
        if (view_pnl_fuzz_pick(source, 3) == 0u) (void)vp_class(eiks[place], (uint8_t)view_pnl_fuzz_pick(source, 10));
    }
}

static void seed_stored_class(fuzz_cursor *source) {
    monthend_months *held = vp_months();
    const char *eik = eiks[view_pnl_fuzz_pick(source, EIKS - 1u)];
    if (view_pnl_fuzz_pick(source, 16) != 0u || held->n_classes >= MONTHEND_CLASSES) return;
    memcpy(held->classes[held->n_classes].eik, eik, strlen(eik));
    held->classes[held->n_classes].supplier_class = (uint8_t)(10u + view_pnl_fuzz_pick(source, 200));
    held->n_classes++;
}

static void seed_closes(fuzz_cursor *source) {
    for (uint32_t place = 0; place < MONTHS - 1u; place++) {
        if (view_pnl_fuzz_pick(source, 3) == 0u) (void)vp_close(months[place], 1793966400 + (int64_t)view_pnl_fuzz_pick(source, 20) * 86400,
                view_pnl_fuzz_pick(source, 2) == 0u);
    }
}

static void seed_money(fuzz_cursor *source) {
    uint32_t total = view_pnl_fuzz_pick(source, 14);
    for (uint32_t place = 0; place < total; place++) {
        uint32_t which = view_pnl_fuzz_pick(source, 8);
        if (which == 7u) {
            (void)vp_invoice_member(view_pnl_fuzz_month(source), 1u + view_pnl_fuzz_pick(source, 16), view_pnl_fuzz_modest(source));
        } else {
            uint8_t reason = reasons[which];
            uint8_t kind = reason == BOOKS_REASON_UNDOCUMENTED ? (uint8_t)(BOOKS_UNDOCUMENTED_SHIFT_PAY + view_pnl_fuzz_pick(source, 4)) : 0u;
            (void)vp_reason(view_pnl_fuzz_month(source), reason, kind, view_pnl_fuzz_modest(source));
        }
    }
    for (uint32_t place = 0; place < vp_matches()->n_matches; place++) {
        if (view_pnl_fuzz_pick(source, 6) == 0u) vp_matches()->matches[place].flags = (uint8_t)view_pnl_fuzz_pick(source, 8);
    }
}

static void seed_reports(fuzz_cursor *source, uint8_t device) {
    for (uint32_t place = 0; place < 4u; place++) {
        int64_t amounts[BOOKS_AMOUNTS];
        vp_report_seed seed = {.device = device, .kind = (uint8_t)(1u + place % 2u), .source = (uint8_t)(1u + place / 2u),
                               .month = view_pnl_fuzz_month(source), .amounts = amounts};
        for (size_t slot = 0; slot < BOOKS_AMOUNTS; slot++) amounts[slot] = view_pnl_fuzz_modest(source);
        if (view_pnl_fuzz_pick(source, 3) != 0u) (void)vp_report(&seed);
    }
}

static void seed_fiscal(fuzz_cursor *source) {
    uint32_t total = view_pnl_fuzz_pick(source, 4);
    for (uint32_t place = 0; place < total; place++) {
        uint8_t device = vp_device((uint8_t)(1u + view_pnl_fuzz_pick(source, 3)), view_pnl_fuzz_pick(source, 2) == 0u ? BOOKS_MIRROR_POS : BOOKS_MIRROR_NONE,
                                   view_pnl_fuzz_pick(source, 4) == 0u ? "2026-11-20" : "2025-06-01");
        if (device != 0u) seed_reports(source, device);
    }
}

static void seed_nights(fuzz_cursor *source) {
    uint32_t total = view_pnl_fuzz_pick(source, 4);
    for (uint32_t place = 0; place < total; place++) {
        (void)vp_receipt(nights[view_pnl_fuzz_pick(source, NIGHTS)], (uint8_t)(1u + view_pnl_fuzz_pick(source, 3)),
                (int32_t)(view_pnl_fuzz_modest(source) % 90000),
                         (int32_t)(view_pnl_fuzz_modest(source) % 90000));
        if (view_pnl_fuzz_pick(source, 2) == 0u) (void)vp_shift(nights[view_pnl_fuzz_pick(source, NIGHTS)], 41,
                (int32_t)(view_pnl_fuzz_modest(source) % 90000));
        if (view_pnl_fuzz_pick(source, 2) == 0u) (void)vp_bank_night(nights[view_pnl_fuzz_pick(source, NIGHTS)], view_pnl_fuzz_modest(source),
                view_pnl_fuzz_modest(source));
    }
}

void view_pnl_fuzz_seed_world(fuzz_cursor *source) {
    seed_invoices(source);
    seed_classes(source);
    seed_stored_class(source);
    seed_money(source);
    seed_fiscal(source);
    seed_nights(source);
    seed_closes(source);
}

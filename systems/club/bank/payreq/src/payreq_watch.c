#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/bank/payreq/src/payreq_internal.h"

enum { WATCH_DIGITS_MAX = 10, WATCH_DECIMAL_BASE = 10 };

typedef struct {
    char text[NOTIFY_TITLE_BYTES];
    size_t len;
} watch_title_t;

typedef struct {
    const payreq_slice_t *payreq;
    const cardpay_slice_t *cardpay;
    const sales_slice_t *sales;
    const notify_slice_t *notify;
    const ev_t *tick;
    uint32_t now_utc;
    rx_emit_t *out;
} watch_t;

static void title_add(watch_title_t *title, const char *text, size_t len) {
    size_t room = sizeof title->text - title->len;
    size_t taken = len < room ? len : room;
    memcpy(title->text + title->len, text, taken);
    title->len += taken;
}

static void title_add_number(watch_title_t *title, uint32_t number) {
    char digits[WATCH_DIGITS_MAX];
    size_t count = 0;
    do {
        digits[WATCH_DIGITS_MAX - 1u - count] = (char)('0' + number % WATCH_DECIMAL_BASE);
        number /= WATCH_DECIMAL_BASE;
        count++;
    } while (number != 0 && count < WATCH_DIGITS_MAX);
    title_add(title, digits + WATCH_DIGITS_MAX - count, count);
}

static core_str_t title_str(const watch_title_t *title) {
    core_str_t text = {title->text, title->len};
    return text;
}

static bool raise_notice(const watch_t *watch, uint16_t kind, int32_t night, uint32_t subject_number, int64_t amount_cents,
                  const watch_title_t *title) {
    uint8_t subject[CLUB_ID_BYTES];
    ev_t event;
    club_id_from_u32(subject, subject_number);
    if (!notify_raise_make(&event, kind, night, watch->now_utc, subject, amount_cents, title_str(title))) return false;
    payreq_append(watch->out, watch->tick, &event);
    return true;
}

static bool raised_before(const watch_t *watch, uint16_t kind, uint32_t subject_number) {
    uint8_t subject[CLUB_ID_BYTES];
    club_id_from_u32(subject, subject_number);
    return notify_raised(watch->notify, kind, subject);
}

static bool raise_overdue(const watch_t *watch, uint32_t request) {
    static const char lead[] = "Payment ";
    static const char tail[] = " overdue";
    watch_title_t title = {{0}, 0};
    const payreq_record_t *record = payreq_get(watch->payreq, request);
    if (record == NULL) return false;
    title_add(&title, lead, sizeof lead - 1u);
    title_add_number(&title, request);
    title_add(&title, tail, sizeof tail - 1u);
    return raise_notice(watch, NOTIFY_KIND_PAYMENT_OVERDUE, 0, request, record->amount_cents, &title);
}

static bool watch_overdue(const watch_t *watch) {
    int32_t today = eutime_local_day(watch->now_utc, CLUB_UTC_OFFSET_S);
    uint32_t request = payreq_next_overdue(watch->payreq, today, 0);
    while (request != 0) {
        if (!raised_before(watch, NOTIFY_KIND_PAYMENT_OVERDUE, request)) return raise_overdue(watch, request);
        request = payreq_next_overdue(watch->payreq, today, request);
    }
    return false;
}

static bool raise_gap(const watch_t *watch, int32_t night, int64_t gap_cents) {
    static const char lead[] = "Card gap ";
    char day[EUTIME_DAY_TEXT_BYTES];
    watch_title_t title = {{0}, 0};
    size_t day_len = eutime_day_to_text(night, day, sizeof day);
    if (day_len == 0) return false;
    title_add(&title, lead, sizeof lead - 1u);
    title_add(&title, day, day_len);
    return raise_notice(watch, NOTIFY_KIND_CARD_GAP, night, (uint32_t)night, gap_cents, &title);
}

static void watch_gaps(const watch_t *watch) {
    int32_t tonight = eutime_night(watch->now_utc, CLUB_UTC_OFFSET_S);
    int32_t night;
    for (night = tonight - PAYREQ_GAP_LOOKBACK_NIGHTS; night < tonight; night++) {
        int64_t gap_cents = 0;
        if (!cardpay_gap(watch->cardpay, watch->sales, night, &gap_cents)) continue;
        if (raised_before(watch, NOTIFY_KIND_CARD_GAP, (uint32_t)night)) continue;
        if (raise_gap(watch, night, gap_cents)) return;
    }
}

static const ev_type_t *tick_row(void) {
    size_t row;
    for (row = 0; row < club_root_n_types; row++) {
        if (club_root_types[row].id == CLUB_TICK) return &club_root_types[row];
    }
    return NULL;
}

static bool tick_now(const ev_t *event, uint32_t *now_utc) {
    club_tick_t tick;
    if (!ev_get(event, tick_row(), &tick, sizeof tick)) return false;
    if (tick.now_utc <= 0 || tick.now_utc > (int64_t)UINT32_MAX) return false;
    *now_utc = (uint32_t)tick.now_utc;
    return true;
}

static bool slices_present(const void *const *slices) {
    return slices[0] != NULL && slices[1] != NULL && slices[2] != NULL && slices[3] != NULL;
}

void payreq_watch(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    watch_t watch;
    if (slices == NULL || event == NULL || out == NULL || !slices_present(slices)) return;
    memset(&watch, 0, sizeof watch);
    if (!tick_now(event, &watch.now_utc)) return;
    watch.payreq = slices[0];
    watch.cardpay = slices[1];
    watch.sales = slices[2];
    watch.notify = slices[3];
    watch.tick = event;
    watch.out = out;
    if (!watch_overdue(&watch)) watch_gaps(&watch);
}

#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/notify/alerts/alerts.h"
#include "systems/club/staff/contracts/src/contracts_internal.h"

enum {
    DIGITS_MAX = 10,
    DECIMAL_BASE = 10,
    BITS_PER_BYTE = 8,
    WORD_BYTES = 4,
    WEEK_AT = 4,
    RULE_AT = 8,
    MONTH_TEXT_BYTES = 7
};

typedef struct {
    char text[NOTIFY_TITLE_BYTES];
    size_t len;
} title_t;

typedef struct {
    const contracts_slice_t *slice;
    contracts_source_t source;
    const sales_slice_t *sales;
    const notify_slice_t *notify;
    const ev_t *tick;
    uint32_t now_utc;
    int32_t today;
    int32_t tonight;
    rx_emit_t *out;
} watch_t;

typedef struct {
    const watch_t *watch;
    bool found;
    contracts_finding_t best;
} pending_t;

static void title_add(title_t *title, const char *text, size_t len) {
    size_t room = sizeof title->text - title->len;
    size_t taken = len < room ? len : room;
    memcpy(title->text + title->len, text, taken);
    title->len += taken;
}

static void title_add_number(title_t *title, uint32_t number) {
    char digits[DIGITS_MAX];
    size_t count = 0;
    do {
        digits[DIGITS_MAX - 1u - count] = (char)('0' + number % DECIMAL_BASE);
        number /= DECIMAL_BASE;
        count++;
    } while (number != 0 && count < DIGITS_MAX);
    title_add(title, digits + DIGITS_MAX - count, count);
}

static void title_add_day(title_t *title, int32_t day) {
    char text[EUTIME_DAY_TEXT_BYTES];
    title_add(title, text, eutime_day_to_text(day, text, sizeof text));
}

static void subject_put(uint8_t *subject, size_t offset, uint32_t value) {
    size_t index;
    for (index = 0; index < WORD_BYTES; index++) subject[offset + index] = (uint8_t)(value >> (BITS_PER_BYTE * index));
}

static bool raise_notice(const watch_t *watch, uint16_t kind, int32_t night, const uint8_t *subject,
                         const title_t *title) {
    core_str_t text = {title->text, title->len};
    ev_t event;
    if (!notify_raise_make(&event, kind, night, watch->now_utc, subject, 0, text)) return false;
    event.h.corr = watch->tick->h.corr;
    event.h.mono_ms = watch->tick->h.mono_ms;
    if (watch->out->ev != NULL && watch->out->n < watch->out->cap) watch->out->ev[watch->out->n++] = event;
    return true;
}

static void labour_subject(const contracts_finding_t *finding, uint8_t *subject) {
    memset(subject, 0, CLUB_ID_BYTES);
    subject_put(subject, 0, finding->person);
    subject_put(subject, WEEK_AT, (uint32_t)eutime_week_monday(finding->night));
    subject[RULE_AT] = finding->rule;
}

static void consider(void *context, const contracts_finding_t *finding) {
    pending_t *pending = context;
    uint8_t subject[CLUB_ID_BYTES];
    labour_subject(finding, subject);
    if (notify_raised(pending->watch->notify, NOTIFY_KIND_LABOUR_FINDING, subject)) return;
    if (pending->found && !contracts_finding_before(finding, &pending->best)) return;
    pending->best = *finding;
    pending->found = true;
}

static bool watch_findings(const watch_t *watch) {
    static const char lead[] = "Labour rule ";
    pending_t pending = {watch, false, {0}};
    contracts_walk_t walk = {watch->slice, watch->source, watch->tonight - CONTRACTS_WATCH_NIGHTS,
                             watch->tonight - 1, true, consider, &pending};
    uint8_t subject[CLUB_ID_BYTES];
    title_t title = {{0}, 0};
    contracts_walk(&walk);
    if (!pending.found) return false;
    title_add(&title, lead, sizeof lead - 1u);
    title_add_number(&title, pending.best.rule);
    title_add(&title, " ", 1);
    title_add_day(&title, pending.best.night);
    labour_subject(&pending.best, subject);
    return raise_notice(watch, NOTIFY_KIND_LABOUR_FINDING, pending.best.night, subject, &title);
}

static bool watch_schedule(const watch_t *watch) {
    static const char lead[] = "Schedule ";
    static const char tail[] = " not approved";
    int32_t this_month = eutime_month_first(watch->today);
    int32_t next_month = eutime_month_next(this_month);
    uint8_t subject[CLUB_ID_BYTES] = {0};
    char month[MONTH_TEXT_BYTES];
    title_t title = {{0}, 0};
    if (this_month == 0 || watch->today - this_month + 1 < CONTRACTS_SCHEDULE_WARN_DAY) return false;
    if (!contracts_month_ok(next_month) || contracts_approval(watch->slice, next_month) != NULL) return false;
    subject_put(subject, 0, (uint32_t)next_month);
    if (notify_raised(watch->notify, NOTIFY_KIND_SCHEDULE_UNAPPROVED, subject)) return false;
    title_add(&title, lead, sizeof lead - 1u);
    title_add(&title, month, eutime_month_to_text(next_month, month, sizeof month));
    title_add(&title, tail, sizeof tail - 1u);
    return raise_notice(watch, NOTIFY_KIND_SCHEDULE_UNAPPROVED, next_month, subject, &title);
}

static bool night_fails(const watch_t *watch, int32_t night) {
    contracts_staffing_t staffing;
    contracts_verdict_t verdict;
    const sales_night_t *seen = sales_night(watch->sales, night);
    uint8_t reg;
    if (seen == NULL || !sales_night_final(watch->sales, night)) return false;
    contracts_staffing(watch->slice, &watch->source, night, &staffing);
    for (reg = 0; reg < CONTRACTS_REGISTERS; reg++) {
        contracts_judge(&staffing, seen, reg, &verdict);
        if (contracts_verdict_fails(&verdict)) return true;
    }
    return false;
}

static bool raise_staffing(const watch_t *watch, int32_t night) {
    static const char lead[] = "Staffing ";
    uint8_t subject[CLUB_ID_BYTES] = {0};
    title_t title = {{0}, 0};
    subject_put(subject, 0, (uint32_t)night);
    if (notify_raised(watch->notify, NOTIFY_KIND_COVERAGE, subject)) return false;
    if (!night_fails(watch, night)) return false;
    title_add(&title, lead, sizeof lead - 1u);
    title_add_day(&title, night);
    return raise_notice(watch, NOTIFY_KIND_COVERAGE, night, subject, &title);
}

static void watch_coverage(const watch_t *watch) {
    int32_t night;
    for (night = watch->tonight - CONTRACTS_WATCH_NIGHTS; night < watch->tonight; night++) {
        if (raise_staffing(watch, night)) return;
    }
}

static const ev_type_t *tick_row(void) {
    size_t row;
    for (row = 0; row < club_root_n_types; row++) {
        if (club_root_types[row].id == CLUB_TICK) return &club_root_types[row];
    }
    return NULL;
}

static bool tick_now(const ev_t *event, watch_t *watch) {
    club_tick_t tick;
    if (!ev_get(event, tick_row(), &tick, sizeof tick)) return false;
    if (tick.now_utc <= 0 || tick.now_utc > (int64_t)UINT32_MAX) return false;
    watch->now_utc = (uint32_t)tick.now_utc;
    watch->today = eutime_local_day(tick.now_utc, CLUB_UTC_OFFSET_S);
    watch->tonight = eutime_night(tick.now_utc, CLUB_UTC_OFFSET_S);
    return contracts_day_ok(watch->tonight - CONTRACTS_WATCH_NIGHTS) && contracts_day_ok(watch->today);
}

static bool slices_present(const void *const *slices) {
    size_t index;
    for (index = 0; index < CONTRACTS_WATCH_READ_SLICES; index++) {
        if (slices[index] == NULL) return false;
    }
    return true;
}

void contracts_watch(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    watch_t watch;
    if (slices == NULL || event == NULL || out == NULL || !slices_present(slices)) return;
    memset(&watch, 0, sizeof watch);
    if (!tick_now(event, &watch)) return;
    watch.slice = slices[0];
    watch.source.shifts = slices[1];
    watch.source.cal = slices[2];
    watch.sales = slices[3];
    watch.notify = slices[5];
    watch.tick = event;
    watch.out = out;
    if (watch_findings(&watch) || watch_schedule(&watch)) return;
    watch_coverage(&watch);
}

#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/notify/alerts/tests/nfx.h"

enum {
    MONTH_NOVEMBER = 20758,
    MONTH_DECEMBER = 20788,
    MONDAY_LAST = 20815,
    NIGHT_LAST = 20818,
    BYTE_LARGEST = 255,
    BITS_PER_BYTE = 8,
    KIND_CASES = 8,
    UNMATCHED_CENTS = 73415,
    LATER = 86400,
    MAKE_REFUSED = 0xFE
};

static const uint32_t person_largest = 4000000000u;

typedef void (*subject_fill_t)(uint8_t subject[CLUB_ID_BYTES]);

typedef struct {
    uint16_t kind;
    uint8_t subsystem;
    const char *words;
    const char *subject_words;
    const char *title;
    subject_fill_t subject;
} kind_case_t;

static nfx_store_t g_store;

static void put_u32(uint8_t *at, uint32_t value) {
    size_t byte;
    for (byte = 0; byte < sizeof value; byte++) at[byte] = (uint8_t)(value >> (BITS_PER_BYTE * byte));
}

static void month_of_account(uint8_t subject[CLUB_ID_BYTES]) {
    memset(subject, 0, CLUB_ID_BYTES);
    subject[0] = BYTE_LARGEST;
    put_u32(subject + 1, MONTH_DECEMBER);
}

static void month_only(uint8_t subject[CLUB_ID_BYTES]) {
    memset(subject, 0, CLUB_ID_BYTES);
    put_u32(subject, MONTH_DECEMBER);
}

static void month_and_closes(uint8_t subject[CLUB_ID_BYTES]) {
    month_only(subject);
    subject[4] = BYTE_LARGEST;
}

static void person_week_rule(uint8_t subject[CLUB_ID_BYTES]) {
    memset(subject, 0, CLUB_ID_BYTES);
    put_u32(subject, person_largest);
    put_u32(subject + 4, MONDAY_LAST);
    subject[8] = BYTE_LARGEST;
}

static void night_only(uint8_t subject[CLUB_ID_BYTES]) {
    memset(subject, 0, CLUB_ID_BYTES);
    put_u32(subject, NIGHT_LAST);
}

static const kind_case_t kind_cases[KIND_CASES] = {
    {NOTIFY_KIND_STATEMENT_MISSING, 0x10, "statement missing", "account", "Statement 255 2026-12", month_of_account},
    {NOTIFY_KIND_FISCAL_MISSING, 0x10, "fiscal reports missing", "device", "Fiscal 255 2026-12", month_of_account},
    {NOTIFY_KIND_UNMATCHED, 0x10, "unmatched money", "month", "Unmatched money 2026-12", month_only},
    {NOTIFY_KIND_MONTH_OPEN, 0x10, "month not closed", "month", "Month 2026-12 not closed", month_only},
    {NOTIFY_KIND_CLOSED_CHANGED, 0x10, "closed month changed", "month", "Closed month 2026-12 changed",
     month_and_closes},
    {NOTIFY_KIND_LABOUR_FINDING, 0x06, "labour rule broken", "person", "Labour rule 255 2026-12-28",
     person_week_rule},
    {NOTIFY_KIND_SCHEDULE_UNAPPROVED, 0x06, "schedule not approved", "month", "Schedule 2026-12 not approved",
     month_only},
    {NOTIFY_KIND_COVERAGE, 0x06, "staffing rule failed", "night", "Staffing 2026-12-31", night_only},
};

static bool made_raise(const kind_case_t *wanted, uint32_t raised_utc, notify_raise_t *raise) {
    uint8_t subject[CLUB_ID_BYTES];
    ev_t event;
    int64_t amount = wanted->kind == NOTIFY_KIND_UNMATCHED ? UNMATCHED_CENTS : 0;
    wanted->subject(subject);
    if (!notify_raise_make(&event, wanted->kind, 0, raised_utc, subject, amount, nfx_str(wanted->title))) {
        return false;
    }
    memcpy(raise, event.p.b, sizeof *raise);
    return true;
}

static uint8_t send_case(const kind_case_t *wanted, uint32_t raised_utc) {
    notify_raise_t raise;
    if (!made_raise(wanted, raised_utc, &raise)) return MAKE_REFUSED;
    return nfx_send(&g_store, NOTIFY_RAISE, &raise, sizeof raise);
}

static bool raise_all(void) {
    size_t position;
    nfx_reset(&g_store);
    for (position = 0; position < KIND_CASES; position++) {
        if (send_case(&kind_cases[position], NFX_NOW) != NFX_ACCEPTED) return false;
        if (g_store.records.n_records != position + 1u) return false;
    }
    return true;
}

static bool record_is(const notify_record_t *record, const kind_case_t *wanted) {
    uint8_t subject[CLUB_ID_BYTES];
    int64_t amount = wanted->kind == NOTIFY_KIND_UNMATCHED ? UNMATCHED_CENTS : 0;
    wanted->subject(subject);
    if (record == NULL || record->kind != wanted->kind || record->state != NOTIFY_STATE_OPEN) return false;
    if (record->raised_utc != NFX_NOW || record->night != 0 || record->amount_cents != amount) return false;
    if (memcmp(record->subject, subject, CLUB_ID_BYTES) != 0) return false;
    return nfx_str_is(notify_title(record), wanted->title);
}

static void t_each_close_and_labour_kind_is_known_with_its_words(ctest_t *t) {
    size_t position;
    for (position = 0; position < KIND_CASES; position++) {
        const kind_case_t *wanted = &kind_cases[position];
        CHECK(t, notify_kind_known(wanted->kind));
        CHECK(t, nfx_str_is(notify_kind_words(wanted->kind), wanted->words));
        CHECK(t, nfx_str_is(notify_subject_words(wanted->kind), wanted->subject_words));
    }
}

static void t_each_kind_value_is_its_subsystem_base_plus_a_number(ctest_t *t) {
    CHECK_EQ_U64(t, NOTIFY_KIND_STATEMENT_MISSING, 0x1001);
    CHECK_EQ_U64(t, NOTIFY_KIND_FISCAL_MISSING, 0x1002);
    CHECK_EQ_U64(t, NOTIFY_KIND_UNMATCHED, 0x1003);
    CHECK_EQ_U64(t, NOTIFY_KIND_MONTH_OPEN, 0x1004);
    CHECK_EQ_U64(t, NOTIFY_KIND_CLOSED_CHANGED, 0x1005);
    CHECK_EQ_U64(t, NOTIFY_KIND_LABOUR_FINDING, 0x0601);
    CHECK_EQ_U64(t, NOTIFY_KIND_SCHEDULE_UNAPPROVED, 0x0602);
    CHECK_EQ_U64(t, NOTIFY_KIND_COVERAGE, 0x0603);
    CHECK(t, !notify_kind_known(CLUB_BASE_BOOKS + 0x06));
    CHECK(t, !notify_kind_known(CLUB_BASE_STAFF + 0x04));
    CHECK(t, !notify_kind_known(CLUB_BASE_BOOKS));
}

static void t_each_kind_is_raised_with_its_fields_and_the_next_id(ctest_t *t) {
    size_t position;
    CHECK(t, raise_all());
    CHECK_EQ_U64(t, notify_count(&g_store.records), KIND_CASES);
    CHECK_EQ_U64(t, notify_open_count(&g_store.records), KIND_CASES);
    for (position = 0; position < KIND_CASES; position++) {
        const kind_case_t *wanted = &kind_cases[position];
        uint8_t subject[CLUB_ID_BYTES];
        wanted->subject(subject);
        CHECK(t, record_is(notify_get(&g_store.records, (uint32_t)position + 1u), wanted));
        CHECK(t, notify_raised(&g_store.records, wanted->kind, subject));
    }
}

static void t_a_raise_carries_the_subsystem_byte_of_its_kind(ctest_t *t) {
    size_t position;
    for (position = 0; position < KIND_CASES; position++) {
        notify_raise_t raise;
        CHECK(t, made_raise(&kind_cases[position], NFX_NOW, &raise));
        CHECK_EQ_U64(t, raise.subsystem, kind_cases[position].subsystem);
        CHECK(t, notify_raise_ok(&raise));
        raise.subsystem = CLUB_BASE_NOTIFY >> BITS_PER_BYTE;
        CHECK(t, !notify_raise_ok(&raise));
    }
}

static void t_a_repeated_kind_and_subject_is_dropped_open_or_done(ctest_t *t) {
    size_t position;
    CHECK(t, raise_all());
    for (position = 0; position < KIND_CASES; position++) {
        CHECK_EQ_U64(t, send_case(&kind_cases[position], NFX_NOW + LATER), NFX_NO_FACT);
    }
    CHECK(t, nfx_mark(&g_store, 3, 0) == NFX_ACCEPTED && nfx_mark(&g_store, 8, 0) == NFX_ACCEPTED);
    CHECK_EQ_U64(t, send_case(&kind_cases[2], NFX_NOW + LATER), NFX_NO_FACT);
    CHECK_EQ_U64(t, send_case(&kind_cases[7], NFX_NOW + LATER), NFX_NO_FACT);
    CHECK_EQ_U64(t, notify_count(&g_store.records), KIND_CASES);
    CHECK_EQ_U64(t, notify_open_count(&g_store.records), KIND_CASES - 2);
    CHECK_EQ_U64(t, g_store.records.n_ignored, 0);
}

static uint32_t raise_month(uint16_t kind, int32_t month) {
    uint8_t subject[CLUB_ID_BYTES];
    ev_t event;
    memset(subject, 0, sizeof subject);
    put_u32(subject, (uint32_t)month);
    if (!notify_raise_make(&event, kind, 0, NFX_NOW, subject, 0, nfx_str("Month 2026-11 not closed"))) return 0;
    if (nfx_send(&g_store, NOTIFY_RAISE, event.p.b, sizeof(notify_raise_t)) != NFX_ACCEPTED) return 0;
    return g_store.records.n_records;
}

static void t_another_month_or_kind_is_a_new_notification(ctest_t *t) {
    CHECK(t, raise_all());
    CHECK_EQ_U64(t, raise_month(NOTIFY_KIND_MONTH_OPEN, MONTH_NOVEMBER), KIND_CASES + 1);
    CHECK_EQ_U64(t, raise_month(NOTIFY_KIND_UNMATCHED, MONTH_NOVEMBER), KIND_CASES + 2);
    CHECK_EQ_U64(t, raise_month(NOTIFY_KIND_SCHEDULE_UNAPPROVED, MONTH_NOVEMBER), KIND_CASES + 3);
    CHECK_EQ_U64(t, raise_month(NOTIFY_KIND_COVERAGE, MONTH_DECEMBER), KIND_CASES + 4);
    CHECK_EQ_U64(t, raise_month(NOTIFY_KIND_MONTH_OPEN, MONTH_NOVEMBER), 0);
    CHECK_EQ_U64(t, notify_count(&g_store.records), KIND_CASES + 4);
}

static void t_the_list_shows_each_kind_newest_first_with_its_words_and_title(ctest_t *t) {
    notify_filter_t all;
    uint32_t ids[KIND_CASES + 1];
    size_t matched = 0;
    size_t position;
    memset(&all, 0, sizeof all);
    all.show = NOTIFY_SHOW_ALL;
    all.to_day = INT32_MAX;
    CHECK(t, raise_all());
    CHECK_EQ_U64(t, notify_list(&g_store.records, &all, 0, ids, KIND_CASES + 1, &matched), KIND_CASES);
    CHECK_EQ_U64(t, matched, KIND_CASES);
    for (position = 0; position < KIND_CASES; position++) {
        const kind_case_t *wanted = &kind_cases[KIND_CASES - 1 - position];
        const notify_record_t *record = notify_get(&g_store.records, ids[position]);
        CHECK_EQ_U64(t, ids[position], KIND_CASES - position);
        CHECK(t, record_is(record, wanted));
        CHECK(t, record != NULL && nfx_str_is(notify_kind_words(record->kind), wanted->words));
        CHECK(t, record != NULL && nfx_str_is(notify_subject_words(record->kind), wanted->subject_words));
    }
}

static void t_each_longest_title_fits_and_is_kept_whole(ctest_t *t) {
    size_t position;
    for (position = 0; position < KIND_CASES; position++) {
        const kind_case_t *wanted = &kind_cases[position];
        notify_raise_t raise;
        size_t length = strlen(wanted->title);
        CHECK(t, length <= NOTIFY_TITLE_BYTES);
        CHECK(t, made_raise(wanted, NFX_NOW, &raise));
        CHECK_EQ_MEM(t, raise.title, length, wanted->title, length);
        CHECK(t, length == NOTIFY_TITLE_BYTES || raise.title[length] == 0);
    }
    CHECK_EQ_U64(t, strlen(kind_cases[6].title), 29);
}

static void t_a_title_past_32_bytes_is_cut_to_32(ctest_t *t) {
    uint8_t subject[CLUB_ID_BYTES];
    notify_raise_t raise;
    ev_t event;
    const char *longer = "Schedule 2026-12 not approved yet";
    month_only(subject);
    CHECK(t, notify_raise_make(&event, NOTIFY_KIND_SCHEDULE_UNAPPROVED, 0, NFX_NOW, subject, 0, nfx_str(longer)));
    memcpy(&raise, event.p.b, sizeof raise);
    CHECK_EQ_MEM(t, raise.title, NOTIFY_TITLE_BYTES, longer, NOTIFY_TITLE_BYTES);
    CHECK(t, notify_raise_ok(&raise));
}

CTEST_SUITE("alerts_close_labour_kinds",
    {"each_close_and_labour_kind_is_known_with_its_words", t_each_close_and_labour_kind_is_known_with_its_words},
    {"each_kind_value_is_its_subsystem_base_plus_a_number", t_each_kind_value_is_its_subsystem_base_plus_a_number},
    {"each_kind_is_raised_with_its_fields_and_the_next_id", t_each_kind_is_raised_with_its_fields_and_the_next_id},
    {"a_raise_carries_the_subsystem_byte_of_its_kind", t_a_raise_carries_the_subsystem_byte_of_its_kind},
    {"a_repeated_kind_and_subject_is_dropped_open_or_done",
     t_a_repeated_kind_and_subject_is_dropped_open_or_done},
    {"another_month_or_kind_is_a_new_notification",
     t_another_month_or_kind_is_a_new_notification},
    {"the_list_shows_each_kind_newest_first_with_its_words_and_title",
     t_the_list_shows_each_kind_newest_first_with_its_words_and_title},
    {"each_longest_title_fits_and_is_kept_whole", t_each_longest_title_fits_and_is_kept_whole},
    {"a_title_past_32_bytes_is_cut_to_32", t_a_title_past_32_bytes_is_cut_to_32})

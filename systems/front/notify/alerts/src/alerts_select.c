#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/front/notify/alerts/src/alerts_glue.h"

bool alerts_raised(const alerts_list *list, uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    if (list == NULL || subject == NULL) return false;
    return alerts_index_find(list, kind, subject) != 0u;
}

const alerts_record *alerts_get(const alerts_list *list, uint32_t notification) {
    if (list == NULL || notification == 0u || notification > list->n_records || notification > NOTIFY_CAP) return NULL;
    return &list->records[notification - 1u];
}

core_str_t alerts_title(const alerts_record *record) {
    if (record == NULL) return (core_str_t){NULL, 0};
    return (core_str_t){record->title, record->title_bytes <= NOTIFY_TITLE_MAX ? record->title_bytes : 0u};
}

core_str_t alerts_note(const alerts_list *list, uint32_t notification) {
    const alerts_record *record = alerts_get(list, notification);
    if (record == NULL || record->note_bytes == 0u) return (core_str_t){NULL, 0};
    if (record->note_at > ALERTS_NOTE_POOL || record->note_bytes > ALERTS_NOTE_POOL - record->note_at) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){list->pool + record->note_at, record->note_bytes};
}

uint32_t alerts_count(const alerts_list *list) {
    return list == NULL ? 0u : list->n_records;
}

uint32_t alerts_open_count(const alerts_list *list) {
    return list == NULL ? 0u : list->n_open;
}

uint32_t alerts_free(const alerts_list *list) {
    if (list == NULL || list->n_records >= NOTIFY_CAP) return 0;
    return NOTIFY_CAP - list->n_records;
}

uint32_t alerts_note_room(const alerts_list *list) {
    if (list == NULL || list->note_used >= ALERTS_NOTE_POOL) return 0;
    return ALERTS_NOTE_POOL - list->note_used;
}

static bool alerts_filter_ok(const alerts_filter *filter) {
    if (filter->show < NOTIFY_SHOW_OPEN || filter->show > NOTIFY_SHOW_ALL) return false;
    if (!alerts_all_zero(filter->reserved, sizeof filter->reserved)) return false;
    return filter->from_day <= filter->to_day;
}

static bool alerts_matches(const alerts_record *record, const alerts_filter *filter) {
    int32_t day;
    if ((filter->show & record->state) == 0u) return false;
    day = eutime_local_day(record->raised_utc, ALERTS_UTC_OFFSET_S);
    return day >= filter->from_day && day <= filter->to_day;
}

static void alerts_collect(const alerts_list *list, const alerts_filter *filter, alerts_page *page) {
    uint32_t notification = list->n_records < NOTIFY_CAP ? list->n_records : NOTIFY_CAP;
    for (; notification >= 1u; notification--) {
        if (!alerts_matches(&list->records[notification - 1u], filter)) continue;
        if (page->matched >= page->skip && page->written < page->cap) page->ids[page->written++] = notification;
        page->matched++;
    }
}

bool alerts_list_page(const alerts_list *list, const alerts_filter *filter, alerts_page *page) {
    if (page == NULL) return false;
    page->matched = 0;
    page->written = 0;
    if (list == NULL || filter == NULL || !alerts_filter_ok(filter)) return false;
    if (page->ids == NULL && page->cap != 0u) return false;
    alerts_collect(list, filter, page);
    return true;
}

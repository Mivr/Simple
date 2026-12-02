#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcat/src/evcat_internal.h"

typedef evcat_rc (*entry_rule)(const ev_entry *entry, const evcat_place *place, evcat_report *report);

static evcat_rc arg_rule(const ev_entry *entry, const evcat_place *place, evcat_report *report) {
    (void)place;
    (void)report;
    if (entry == NULL || !evcat_lists_present(entry)) return EVCAT_ARG;
    return EVCAT_OK;
}

static evcat_rc count_rule(const ev_entry *entry, const evcat_place *place, evcat_report *report) {
    (void)place;
    if (entry->field_count > EV_MAX_FIELDS) return EVCAT_TOO_MANY;
    if (entry->tail_field_count <= EV_MAX_FIELDS) return EVCAT_OK;
    evcat_report_set(report, EVCAT_TOO_MANY, EVCAT_NO_INDEX, true);
    return EVCAT_TOO_MANY;
}

static bool named_earlier(const ev_entry *entry, const evcat_place *place) {
    for (uint16_t earlier = 0; earlier < place->index; earlier++) {
        if (evcat_same_name(place->catalog->entries[earlier]->name, entry->name)) return true;
    }
    return false;
}

static evcat_rc name_rule(const ev_entry *entry, const evcat_place *place, evcat_report *report) {
    (void)report;
    if (evcat_name_words(entry->name) < 2) return EVCAT_ENTRY_NAME;
    if (place->form == EVCAT_FORM_RUNTIME && !evcat_has_prefix(entry->name, place)) return EVCAT_ENTRY_NAME;
    if (place->catalog != NULL && named_earlier(entry, place)) return EVCAT_ENTRY_TWICE;
    return EVCAT_OK;
}

static evcat_rc border_rule(const ev_entry *entry, const evcat_place *place, evcat_report *report) {
    bool listed_only = place->form == EVCAT_FORM_FOREIGN || place->form == EVCAT_FORM_LIBRARY;
    (void)report;
    if (entry->border != EV_INTERNAL && entry->border != EV_EXTERNAL) return EVCAT_BORDER;
    if (entry->use != EV_CONSUMED && entry->use != EV_RECORDED_ONLY) return EVCAT_BORDER;
    if (listed_only && entry->border == EV_INTERNAL) return EVCAT_BORDER;
    return EVCAT_OK;
}

static evcat_rc field_names(const ev_entry *entry, const evcat_place *place, evcat_report *report) {
    (void)place;
    return evcat_each_field(entry, evcat_field_name_rule, report);
}

static evcat_rc field_scalars(const ev_entry *entry, const evcat_place *place, evcat_report *report) {
    (void)place;
    return evcat_each_field(entry, evcat_field_scalar_rule, report);
}

static evcat_rc field_alignments(const ev_entry *entry, const evcat_place *place, evcat_report *report) {
    (void)place;
    return evcat_each_field(entry, evcat_field_alignment_rule, report);
}

static evcat_rc fixed_rule(const ev_entry *entry, const evcat_place *place, evcat_report *report) {
    (void)place;
    (void)report;
    if (entry->fixed_bytes > EV_MAX_FIXED_BYTES) return EVCAT_FIXED_TOO_LARGE;
    return EVCAT_OK;
}

static evcat_rc field_roles(const ev_entry *entry, const evcat_place *place, evcat_report *report) {
    (void)place;
    return evcat_each_field(entry, evcat_field_role_rule, report);
}

static evcat_rc field_ranges(const ev_entry *entry, const evcat_place *place, evcat_report *report) {
    (void)place;
    return evcat_each_field(entry, evcat_field_range_rule, report);
}

static evcat_rc size_rule(const ev_entry *entry, const evcat_place *place, evcat_report *report) {
    uint64_t total = (uint64_t)EV_HEAD_BYTES + entry->fixed_bytes + entry->tail_max_bytes;
    (void)place;
    (void)report;
    if (total > EV_MAX_EVENT_BYTES) return EVCAT_TOO_LARGE;
    return EVCAT_OK;
}

static const entry_rule ENTRY_RULES[] = {
    arg_rule,     count_rule,          name_rule,  border_rule,   field_names,   field_scalars,    field_alignments,
    evcat_padding_rule, fixed_rule, field_roles, field_ranges, evcat_tail_rule, size_rule, evcat_library_rule,
};

evcat_rc evcat_entry_rules(const ev_entry *entry, const evcat_place *place, evcat_report *report) {
    report->entry = place->index;
    for (size_t step = 0; step < sizeof ENTRY_RULES / sizeof ENTRY_RULES[0]; step++) {
        evcat_report_set(report, EVCAT_OK, EVCAT_NO_INDEX, false);
        evcat_rc verdict = ENTRY_RULES[step](entry, place, report);
        if (verdict != EVCAT_OK) {
            report->result = verdict;
            return verdict;
        }
    }
    return EVCAT_OK;
}

evcat_rc evcat_entry_check(const ev_entry *entry, evcat_report *report) {
    evcat_place place = {.catalog = NULL, .prefix = NULL, .prefix_bytes = 0, .form = EVCAT_FORM_ALONE,
                         .index = EVCAT_NO_INDEX};
    evcat_report local;
    evcat_rc result = evcat_entry_rules(entry, &place, &local);
    if (report != NULL) *report = local;
    return result;
}

uint32_t evcat_payload_max(const ev_entry *entry) {
    uint64_t total;
    if (entry == NULL) return 0;
    total = (uint64_t)entry->fixed_bytes + entry->tail_max_bytes;
    if (total > UINT32_MAX) return UINT32_MAX;
    return (uint32_t)total;
}

#include <string.h>

#include "systems/money/foreign/money_foreign.h"
#include "systems/money/shared/money_venue/tests/money_venue_model.h"

enum { ID_BYTES = 16, ROWS = 16, LINES = 12, SERIES = 64, ENTRIES = 704, FREE = 0, OPEN = 1, FROZEN = 2 };

static int64_t current_time_us;

void money_venue_model_set_time(int64_t time_us) {
    current_time_us = time_us;
}

static void unapplied(money_venue_roster *model) {
    if (model->n_unapplied != UINT32_MAX) model->n_unapplied += 1;
}

static int find_entry(const money_venue_roster *model, const uint8_t *identity) {
    for (int slot = 0; slot < ENTRIES; slot++) {
        if (model->event[slot].state != FREE && memcmp(model->event[slot].identity, identity, ID_BYTES) == 0) return slot;
    }
    return -1;
}

static int claim_entry(money_venue_roster *model, const uint8_t *identity) {
    for (int slot = 0; slot < ENTRIES; slot++) {
        if (model->event[slot].state != FREE) continue;
        memset(&model->event[slot], 0, sizeof model->event[slot]);
        memcpy(model->event[slot].identity, identity, ID_BYTES);
        model->event[slot].state = OPEN;
        if (model->n_events != UINT32_MAX) model->n_events += 1;
        return slot;
    }
    return -1;
}

static int find_row(const money_venue_held *entry, uint8_t position, uint8_t slot) {
    for (int index = 0; index < entry->n_rows && index < ROWS; index++) {
        if (entry->row[index].position == position && entry->row[index].slot == slot) return index;
    }
    return -1;
}

static void apply_position(money_venue_roster *model, const unsigned char *payload) {
    staff_position fact;
    memcpy(&fact, payload, sizeof fact);
    if (fact.position == 0 || fact.position > 32) {
        unapplied(model);
        return;
    }
    memset(&model->position[fact.position - 1], 0, sizeof model->position[0]);
    model->position[fact.position - 1].number = fact.position;
    model->position[fact.position - 1].pay_cents = fact.pay_cents;
    memcpy(model->position[fact.position - 1].name, fact.name, sizeof fact.name);
}

static int find_series(const money_venue_roster *model, const uint8_t *identity) {
    for (int slot = 0; slot < SERIES; slot++) {
        if (model->series[slot].n_lines != 0 && memcmp(model->series[slot].series, identity, ID_BYTES) == 0) return slot;
    }
    return -1;
}

static int series_slot(money_venue_roster *model, const uint8_t *identity) {
    int slot = find_series(model, identity);
    if (slot >= 0) return slot;
    for (slot = 0; slot < SERIES; slot++) {
        if (model->series[slot].n_lines != 0) continue;
        memset(&model->series[slot], 0, sizeof model->series[slot]);
        model->series[slot].since_utc = current_time_us == INT64_MIN ? INT64_MIN : current_time_us / 1000000;
        if (model->n_series != UINT32_MAX) model->n_series += 1;
        return slot;
    }
    return -1;
}

static void write_series(money_venue_defaults *target, const staff_defaults *head, const unsigned char *tail, unsigned heads) {
    int64_t since = target->since_utc;
    memset(target, 0, sizeof *target);
    memcpy(target->series, head->series, ID_BYTES);
    target->since_utc = since;
    target->n_lines = (uint8_t)head->line_count;
    target->n_heads = (uint8_t)heads;
    memcpy(target->line, tail, (size_t)head->line_count * sizeof target->line[0]);
}

static void apply_defaults(money_venue_roster *model, const unsigned char *payload, uint32_t length) {
    staff_defaults head;
    money_venue_line lines[LINES];
    unsigned heads = 0;
    int slot;
    memcpy(&head, payload, sizeof head);
    if (head.line_count == 0) {
        slot = find_series(model, head.series);
        if (slot < 0) return;
        memset(&model->series[slot], 0, sizeof model->series[slot]);
        if (model->n_series > 0) model->n_series -= 1;
        return;
    }
    if (head.line_count > LINES || (uint64_t)head.line_count * 6u > length - sizeof head) {
        unapplied(model);
        return;
    }
    memcpy(lines, payload + sizeof head, (size_t)head.line_count * sizeof lines[0]);
    for (unsigned index = 0; index < head.line_count; index++) heads += lines[index].count;
    slot = heads == 0 || heads > LINES ? -1 : series_slot(model, head.series);
    if (slot < 0) unapplied(model);
    else write_series(&model->series[slot], &head, payload + sizeof head, heads);
}

static void apply_row(money_venue_roster *model, const unsigned char *payload) {
    staff_shift_row fact;
    money_venue_row row = {0};
    int slot = -1;
    int index;
    memcpy(&fact, payload, sizeof fact);
    if (fact.position != 0 && fact.slot != 0) {
        slot = find_entry(model, fact.event);
        if (slot < 0) slot = claim_entry(model, fact.event);
    }
    index = slot < 0 ? -1 : find_row(&model->event[slot], fact.position, fact.slot);
    if (slot < 0 || (index < 0 && model->event[slot].n_rows >= ROWS)) {
        unapplied(model);
        return;
    }
    row.position = fact.position;
    row.slot = fact.slot;
    row.flags = fact.flags;
    row.person = fact.person;
    row.start_offset = fact.start_offset;
    row.end_offset = fact.end_offset;
    row.pay_cents = fact.pay_cents;
    if (index < 0) index = model->event[slot].n_rows++;
    model->event[slot].row[index] = row;
}

static void apply_drop(money_venue_roster *model, const unsigned char *payload) {
    staff_row_drop fact;
    money_venue_held *entry;
    int slot;
    int index;
    memcpy(&fact, payload, sizeof fact);
    slot = find_entry(model, fact.event);
    if (slot < 0) return;
    entry = &model->event[slot];
    index = find_row(entry, fact.position, fact.slot);
    if (index < 0) return;
    for (int next = index; next + 1 < entry->n_rows && next + 1 < ROWS; next++) entry->row[next] = entry->row[next + 1];
    entry->n_rows -= 1;
    memset(&entry->row[entry->n_rows], 0, sizeof entry->row[0]);
    if (entry->state == OPEN && entry->n_rows == 0) {
        memset(entry, 0, sizeof *entry);
        if (model->n_events > 0) model->n_events -= 1;
    }
}

static int32_t position_pay(const money_venue_roster *model, uint8_t number) {
    if (number == 0 || number > 32 || model->position[number - 1].number != number) return -1;
    return model->position[number - 1].pay_cents;
}

static bool head_at(const money_venue_defaults *defaults, unsigned head, money_venue_row *out) {
    unsigned first = 0;
    for (unsigned index = 0; index < defaults->n_lines && index < LINES; index++) {
        const money_venue_line *line = &defaults->line[index];
        unsigned before = 0;
        if (head >= first + line->count) {
            first += line->count;
            continue;
        }
        for (unsigned earlier = 0; earlier < index; earlier++) {
            if (defaults->line[earlier].position == line->position) before += defaults->line[earlier].count;
        }
        memset(out, 0, sizeof *out);
        out->position = line->position;
        out->slot = (uint8_t)(1u + before + (head - first));
        out->start_offset = line->start_offset;
        out->end_offset = line->end_offset;
        return true;
    }
    return false;
}

static const money_venue_line *line_of(const money_venue_defaults *defaults, uint8_t position, uint8_t slot) {
    unsigned seen = 0;
    for (unsigned index = 0; defaults != NULL && index < defaults->n_lines && index < LINES; index++) {
        const money_venue_line *line = &defaults->line[index];
        if (line->position != position) continue;
        if (slot > seen && slot <= seen + line->count) return line;
        seen += line->count;
    }
    return NULL;
}

static bool shown_row(const money_venue_roster *model, const money_venue_defaults *defaults, const money_venue_row *row,
                      money_venue_row *out) {
    const money_venue_line *line = line_of(defaults, row->position, row->slot);
    bool added = (row->flags & MODEL_ROW_ADDED) != 0;
    *out = *row;
    out->flags = (uint8_t)(MODEL_ROW_TIMES_FIXED | MODEL_ROW_PAY_FIXED | (added ? MODEL_ROW_ADDED : 0));
    out->reserved = 0;
    if ((row->flags & MODEL_ROW_PAY_FIXED) == 0) out->pay_cents = position_pay(model, row->position);
    if (line != NULL && (row->flags & MODEL_ROW_REMOVED) != 0) return false;
    if (line != NULL && (row->flags & MODEL_ROW_TIMES_FIXED) == 0) {
        out->start_offset = line->start_offset;
        out->end_offset = line->end_offset;
    }
    return line != NULL || added || row->person != 0;
}

static void sort_rows(money_venue_held *entry) {
    for (int index = 1; index < entry->n_rows && index < ROWS; index++) {
        money_venue_row moved = entry->row[index];
        int place = index;
        while (place > 0 && (moved.position < entry->row[place - 1].position ||
                             (moved.position == entry->row[place - 1].position && moved.slot < entry->row[place - 1].slot))) {
            entry->row[place] = entry->row[place - 1];
            place--;
        }
        entry->row[place] = moved;
    }
}

static unsigned open_heads(const money_venue_held *entry, const money_venue_defaults *defaults) {
    unsigned open = 0;
    money_venue_row head;
    for (unsigned index = 0; defaults != NULL && index < defaults->n_heads && index < ROWS; index++) {
        if (!head_at(defaults, index, &head)) break;
        if (find_row(entry, head.position, head.slot) < 0) open |= 1u << index;
    }
    return open;
}

static unsigned keep_rows(const money_venue_roster *model, const money_venue_defaults *defaults, money_venue_held *entry) {
    unsigned count = 0;
    for (int index = 0; index < entry->n_rows && index < ROWS; index++) {
        money_venue_row row = entry->row[index];
        if (shown_row(model, defaults, &row, &entry->row[count])) count++;
    }
    memset(&entry->row[count], 0, sizeof entry->row - count * sizeof entry->row[0]);
    return count;
}

static unsigned add_heads(const money_venue_roster *model, const money_venue_defaults *defaults, money_venue_held *entry,
                          unsigned open) {
    unsigned count = entry->n_rows;
    money_venue_row head;
    for (unsigned index = 0; defaults != NULL && index < defaults->n_heads && count < ROWS; index++) {
        if (index >= ROWS || (open & (1u << index)) == 0 || !head_at(defaults, index, &head)) continue;
        head.flags = MODEL_ROW_TIMES_FIXED | MODEL_ROW_PAY_FIXED;
        head.pay_cents = position_pay(model, head.position);
        entry->row[count++] = head;
    }
    return count;
}

static void freeze(money_venue_roster *model, money_venue_held *entry, const staff_frozen *fact) {
    int slot = find_series(model, fact->series);
    const money_venue_defaults *defaults = NULL;
    unsigned open;
    if (slot >= 0 && fact->start_utc >= model->series[slot].since_utc) defaults = &model->series[slot];
    open = open_heads(entry, defaults);
    entry->n_rows = (uint8_t)keep_rows(model, defaults, entry);
    entry->n_rows = (uint8_t)add_heads(model, defaults, entry, open);
    sort_rows(entry);
    entry->start_utc = fact->start_utc;
    entry->end_utc = fact->end_utc;
    entry->state = FROZEN;
}

static void apply_frozen(money_venue_roster *model, const unsigned char *payload) {
    staff_frozen fact;
    int slot;
    memcpy(&fact, payload, sizeof fact);
    slot = find_entry(model, fact.event);
    if (slot >= 0 && model->event[slot].state == FROZEN) return;
    if (slot < 0) slot = claim_entry(model, fact.event);
    if (slot < 0) unapplied(model);
    else freeze(model, &model->event[slot], &fact);
}

void model_roster_apply(money_venue_roster *model, uint16_t kind, const unsigned char *payload, uint32_t length) {
    if (kind == MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET) apply_position(model, payload);
    if (kind == MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET) apply_defaults(model, payload, length);
    if (kind == MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET) apply_row(model, payload);
    if (kind == MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED) apply_drop(model, payload);
    if (kind == MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN) apply_frozen(model, payload);
}

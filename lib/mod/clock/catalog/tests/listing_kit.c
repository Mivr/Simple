#include "lib/mod/clock/catalog/tests/listing_kit.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { LISTING_LINE_BYTES = 160, LISTING_HEX_BYTES = 2 * EVCAT_HASH_BYTES + 1 };

static char problem[LISTING_LINE_BYTES];

static const char *found(const char *what, const char *line) {
    (void)snprintf(problem, sizeof problem, "%s: %s", what, line);
    return problem;
}

static bool hash_text(const ev_entry *entry, char text[LISTING_HEX_BYTES]) {
    uint8_t hash[EVCAT_HASH_BYTES];
    if (entry == NULL || !evcat_entry_hash(entry, hash)) return false;
    for (size_t index = 0; index < EVCAT_HASH_BYTES; index++) (void)snprintf(text + 2 * index, 3, "%02x", hash[index]);
    return true;
}

static size_t next_line(listing_text text, size_t start, char line[LISTING_LINE_BYTES]) {
    size_t end = start;
    while (end < text.length && text.bytes[end] != '\n') end++;
    size_t length = end - start < LISTING_LINE_BYTES - 1 ? end - start : LISTING_LINE_BYTES - 1;
    memcpy(line, text.bytes + start, length);
    line[length] = '\0';
    return end + 1;
}

static const char *entry_line_moved(const ev_catalog *catalog, const char *line) {
    unsigned index = 0;
    char name[EV_MAX_NAME_BYTES + 1];
    char digest[LISTING_HEX_BYTES];
    char now[LISTING_HEX_BYTES];
    if (sscanf(line, "%u %47s %64s", &index, name, digest) != 3) return found("unreadable", line);
    const ev_entry *entry = evcat_entry(catalog, (uint16_t)(catalog->scope * EV_SCOPE_KINDS + index));
    if (entry == NULL || strcmp(entry->name, name) != 0) return found("moved", line);
    if (strcmp(name, "clock.tick") == 0) return entry == &clock_tick_entry ? "" : found("not the tick", line);
    if (!hash_text(entry, now) || strcmp(now, digest) != 0) return found("changed", line);
    return "";
}

const char *listing_kinds_moved(const ev_catalog *catalog, listing_text before) {
    char line[LISTING_LINE_BYTES];
    size_t entries = 0;
    for (size_t start = 0; start < before.length;) {
        start = next_line(before, start, line);
        if (line[0] < '0' || line[0] > '9') continue;
        const char *moved = entry_line_moved(catalog, line);
        if (moved[0] != '\0') return moved;
        entries++;
    }
    return entries == 0 ? found("no entry line", "") : "";
}

static bool has_line(listing_text text, const char *wanted, size_t compared) {
    char line[LISTING_LINE_BYTES];
    for (size_t start = 0; start < text.length;) {
        start = next_line(text, start, line);
        if (strncmp(line, wanted, compared) == 0) return true;
    }
    return false;
}

static const char *entry_listed(listing_text lock, const ev_catalog *catalog, const ev_entry *entry) {
    char digest[LISTING_HEX_BYTES];
    char wanted[LISTING_LINE_BYTES];
    uint16_t index = 0;
    while (index < catalog->entry_count && catalog->entries[index] != entry) index++;
    if (index == catalog->entry_count || !hash_text(entry, digest)) return found("not listed", entry->name);
    (void)snprintf(wanted, sizeof wanted, "%u %s %s", (unsigned)index, entry->name, digest);
    return has_line(lock, wanted, sizeof wanted) ? "" : found("no line", wanted);
}

const char *listing_lock_stale(const ev_catalog *catalog, listing_text lock, uint16_t wake_kind) {
    evcat_lock_report report;
    char head[LISTING_LINE_BYTES];
    if (evcat_entry(catalog, wake_kind) != &clock_wake_entry) return found("the wake kind", catalog->name);
    const char *tick = entry_listed(lock, catalog, &clock_tick_entry);
    if (tick[0] != '\0') return tick;
    const char *wake = entry_listed(lock, catalog, &clock_wake_entry);
    if (wake[0] != '\0') return wake;
    if (evcat_lock_check(catalog, lock.bytes, lock.length, &report) != EVCAT_LOCK_OK) return found("lock", report.expected);
    (void)snprintf(head, sizeof head, "head %u ", (unsigned)catalog->entry_count);
    return has_line(lock, head, strlen(head)) ? "" : found("no head", head);
}

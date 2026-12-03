#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_venue/tests/money_venue_bench.h"

static void pack(money_venue_bench_sample *sample, uint16_t kind, const void *fixed, uint32_t length) {
    memset(sample, 0, sizeof *sample);
    sample->kind = kind;
    memcpy(sample->bytes, fixed, length);
    sample->length = length;
}

static void tail(money_venue_bench_sample *sample, const char *text) {
    memcpy(sample->bytes + sample->length, text, strlen(text));
    sample->length += (uint32_t)strlen(text);
}

static void event_sample(money_venue_bench_sample *sample, unsigned number) {
    calendar_event_set core = {.start_utc = money_venue_bench_start(number), .brand = 1, .status = 1, .kind = 1};
    core.end_utc = core.start_utc + 7 * BENCH_HOUR;
    money_venue_bench_id(core.event_id, number);
    pack(sample, MONEY_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core);
}

static void text_sample(money_venue_bench_sample *sample, uint16_t kind, const char *text) {
    calendar_put_name head = {.text_bytes = (uint16_t)strlen(text)};
    money_venue_bench_id(head.event_id, 1);
    pack(sample, kind, &head, sizeof head);
    tail(sample, text);
}

static void calendar_sample(money_venue_bench_sample *sample, unsigned index) {
    calendar_put_event_series link;
    calendar_drop_event gone;
    switch (index) {
    case 0: event_sample(sample, 1); break;
    case 1: event_sample(sample, 2); break;
    case 2: text_sample(sample, MONEY_FOREIGN_CALENDAR_EVENT_NAMED, "Velvet Night"); break;
    case 3: text_sample(sample, MONEY_FOREIGN_CALENDAR_EVENT_SLUGGED, "velvet-night"); break;
    case 4:
        money_venue_bench_id(link.event_id, 1);
        money_venue_bench_series_id(link.series_id, 3);
        pack(sample, MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link, sizeof link);
        break;
    default:
        money_venue_bench_id(gone.event_id, 2);
        pack(sample, MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, &gone, sizeof gone);
    }
}

static void people_sample(money_venue_bench_sample *sample, unsigned index) {
    people_added added = {.person = 1, .name_bytes = 11, .email_bytes = 15};
    people_named named = {.person = 1, .name_bytes = 3};
    people_email_set email = {.person = 1, .email_bytes = 15};
    people_removed removed = {.person = 1};
    switch (index) {
    case 6: pack(sample, MONEY_FOREIGN_PEOPLE_ADDED, &added, sizeof added); tail(sample, "Ana Example"); tail(sample, "ana@example.com"); break;
    case 7: pack(sample, MONEY_FOREIGN_PEOPLE_NAMED, &named, sizeof named); tail(sample, "Eva"); break;
    case 8: pack(sample, MONEY_FOREIGN_PEOPLE_EMAIL_SET, &email, sizeof email); tail(sample, "eva@example.com"); break;
    default: pack(sample, MONEY_FOREIGN_PEOPLE_REMOVED, &removed, sizeof removed);
    }
}

static void position_sample(money_venue_bench_sample *sample) {
    staff_position fact = {.position = BENCH_BARMAN, .pay_cents = 7000};
    memcpy(fact.name, "barman", 6);
    pack(sample, MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &fact, sizeof fact);
}

static void defaults_sample(money_venue_bench_sample *sample) {
    staff_defaults fact = {.line_count = 1};
    money_venue_line line = {BENCH_BARMAN, 2, -60, 60};
    money_venue_bench_series_id(fact.series, 3);
    pack(sample, MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET, &fact, sizeof fact);
    memcpy(sample->bytes + sample->length, &line, sizeof line);
    sample->length += (uint32_t)sizeof line;
}

static void roster_sample(money_venue_bench_sample *sample, unsigned index) {
    money_venue_bench_place first = {BENCH_BARMAN, 1};
    money_venue_bench_place second = {BENCH_BARMAN, 2};
    staff_shift_row row = money_venue_bench_row_fact(1, index == 12 ? first : second, 0, index == 12 ? 5u : 6u);
    staff_row_drop drop = {.position = BENCH_BARMAN, .slot = 2};
    staff_frozen frozen = {.start_utc = money_venue_bench_start(1), .end_utc = money_venue_bench_start(1) + 7 * BENCH_HOUR};
    money_venue_bench_id(drop.event, 1);
    money_venue_bench_id(frozen.event, 1);
    money_venue_bench_series_id(frozen.series, 3);
    if (index == 14) pack(sample, MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED, &drop, sizeof drop);
    else if (index == 15) pack(sample, MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN, &frozen, sizeof frozen);
    else pack(sample, MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &row, sizeof row);
}

void money_venue_bench_sample_of(unsigned index, money_venue_bench_sample *sample) {
    if (index < 6) calendar_sample(sample, index);
    else if (index < 10) people_sample(sample, index);
    else if (index == 10) position_sample(sample);
    else if (index == 11) defaults_sample(sample);
    else roster_sample(sample, index);
}

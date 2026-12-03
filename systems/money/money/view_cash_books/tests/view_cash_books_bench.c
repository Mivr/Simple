#include "systems/money/money/view_cash_books/tests/view_cash_books_bench.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/foreign/money_foreign.h"

enum {
    AREA_BYTES = 262144,
    JOURNAL_BYTES = 4194304,
    SENT_BYTES = MONEY_ANSWERED_BOOKS_BYTES + BOOKS_TEXT_BYTES + 16,
    REPEAT_BYTES = 32768,
    SHARED_COUNT = 3,
    INPUT_COUNT = 14,
    HOUR_SECONDS = 3600,
    MINUTE_SECONDS = 60
};

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(view_cash_books_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static char repeated[REPEAT_BYTES];
static money_ledger_shared_state ledger_live;
static money_sales_shared_state sales_live;
static money_venue_state venue_live;
static money_ledger_shared_ledger ledger_seed;
static money_sales_shared_sales sales_seed;
static money_venue_venue venue_seed;
static evtest_kit kit;
static bool opened;

static const ev_instance shared[SHARED_COUNT] = {
    {.module = &money_ledger_shared_module, .state = &ledger_live, .state_bytes = sizeof ledger_live},
    {.module = &money_sales_shared_module, .state = &sales_live, .state_bytes = sizeof sales_live},
    {.module = &money_venue_module, .state = &venue_live, .state_bytes = sizeof venue_live},
};

static const ev_instance instances[] = {{.module = &view_cash_books_module}};

static const ev_subsystem subsystem = {.name = "money", .catalog = &money_catalog, .instances = instances, .instance_count = 1};

static const ev_kind_ref inputs[INPUT_COUNT] = {
    {MONEY_FOREIGN_CALENDAR_EVENT_SET, &calendar_event_set_entry},
    {MONEY_FOREIGN_CALENDAR_EVENT_NAMED, &calendar_event_named_entry},
    {MONEY_FOREIGN_CALENDAR_EVENT_SLUGGED, &calendar_event_slugged_entry},
    {MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, &calendar_event_removed_entry},
    {MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, &calendar_event_series_set_entry},
    {MONEY_FOREIGN_PEOPLE_ADDED, &people_added_entry},
    {MONEY_FOREIGN_PEOPLE_NAMED, &people_named_entry},
    {MONEY_FOREIGN_PEOPLE_EMAIL_SET, &people_email_set_entry},
    {MONEY_FOREIGN_PEOPLE_REMOVED, &people_removed_entry},
    {MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET, &staff_shifts_position_set_entry},
    {MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET, &staff_shifts_defaults_set_entry},
    {MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, &staff_shifts_row_set_entry},
    {MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED, &staff_shifts_row_dropped_entry},
    {MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN, &staff_shifts_event_frozen_entry},
};

static bool open_kit(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .foreign = &money_foreign, .shared = shared,
                            .shared_count = SHARED_COUNT, .module = "money.view_cash_books", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = 2};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = INPUT_COUNT};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool books_open(void) {
    memset(&ledger_seed, 0, sizeof ledger_seed);
    memset(&sales_seed, 0, sizeof sales_seed);
    memset(&venue_seed, 0, sizeof venue_seed);
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    books_default_people();
    return opened;
}

evtest_kit *books_kit(void) {
    return &kit;
}

money_ledger_shared_ledger *books_ledger(void) {
    return &ledger_seed;
}

money_sales_shared_sales *books_sales(void) {
    return &sales_seed;
}

money_venue_venue *books_venue(void) {
    return &venue_seed;
}

int32_t books_day(const char *date) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return day;
}

int64_t books_local(const char *date, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(books_day(date), hour * HOUR_SECONDS + minute * MINUTE_SECONDS, BOOKS_UTC_OFFSET);
}

void books_person(uint32_t number, const char *name, bool active) {
    money_venue_person *person = &venue_seed.people.person[number - 1u];
    memset(person, 0, sizeof *person);
    person->number = number;
    person->active = active ? 1u : 0u;
    memcpy(person->name, name, strlen(name));
    if (venue_seed.people.n_people < number) venue_seed.people.n_people = number;
}

void books_default_people(void) {
    books_person(BOOKS_ANA, "Ana Petrova", true);
    books_person(BOOKS_BORIS, "Boris Kolev", true);
    books_person(BOOKS_VERA, "Vera Ivanova", true);
    books_person(BOOKS_NAMELESS, "", true);
}

const char *books_repeat(const char *piece, uint32_t times) {
    size_t length = strlen(piece);
    size_t used = 0;
    for (uint32_t index = 0; index < times && used + length < sizeof repeated; index++) {
        memcpy(repeated + used, piece, length);
        used += length;
    }
    repeated[used] = '\0';
    return repeated;
}

const char *books_line(const char *text, size_t index) {
    static char line[BOOKS_TEXT_BYTES];
    const char *cursor = text;
    size_t length;
    for (size_t skipped = 0; skipped < index && cursor != NULL; skipped++) {
        cursor = strchr(cursor, '\n');
        if (cursor != NULL) cursor++;
    }
    if (cursor == NULL) return "";
    length = strcspn(cursor, "\n");
    if (length >= sizeof line) length = sizeof line - 1u;
    memcpy(line, cursor, length);
    line[length] = 0;
    return line;
}

int64_t books_cents_after(const char *line, const char *label) {
    const char *found = strstr(line, label);
    int64_t sign = 1;
    int64_t euros = 0;
    if (found == NULL) return INT64_MIN;
    found += strlen(label);
    if (*found == '-' || *found == '+') sign = *found++ == '-' ? -1 : 1;
    while (*found >= '0' && *found <= '9') euros = euros * 10 + (*found++ - '0');
    if (*found != '.') return INT64_MIN;
    return sign * (euros * 100 + (found[1] - '0') * 10 + (found[2] - '0'));
}

money_answered_cash_books books_answered(uint16_t tool) {
    money_answered_cash_books answered = {
        .call = {.ticket = {.conn = 0x2233445566778899u, .person = 0x0a0b0c0du, .tool = tool, .caller = CALL_CALLER_PERSON},
                 .starts = 0x1112131415161718u, .address = {.system = 2, .slot = 3}},
        .outcome = MONEY_BOOKS_READ};
    return answered;
}

money_answered_cash_books books_range(uint16_t tool, const char *from, const char *until) {
    money_answered_cash_books answered = books_answered(tool);
    answered.first_night = books_day(from);
    answered.last_night = books_day(until);
    return answered;
}

evtest_rc books_publish(void) {
    evtest_rc result;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    result = evtest_kit_preset(&kit, "money.ledger_shared", &ledger_seed, sizeof ledger_seed);
    if (result != EVTEST_OK) return result;
    result = evtest_kit_preset(&kit, "money.sales_shared", &sales_seed, sizeof sales_seed);
    if (result != EVTEST_OK) return result;
    return evtest_kit_preset(&kit, "money.venue", &venue_seed, sizeof venue_seed);
}

evtest_rc books_deliver_bytes(const money_answered_cash_books *answered, const unsigned char *tail, uint32_t length) {
    money_answered_cash_books fixed = *answered;
    evtest_event event = {.kind = MONEY_ANSWERED_CASH_BOOKS, .len = MONEY_ANSWERED_BOOKS_BYTES + length, .payload = sent,
                          .time_us = 1000, .stored = true};
    evtest_rc result = books_publish();
    if (result != EVTEST_OK) return result;
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    if (length > 0) memcpy(sent + sizeof fixed, tail, length);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc books_deliver(const money_answered_cash_books *answered, const char *tail, bool stored) {
    uint32_t length = (uint32_t)strlen(tail);
    money_answered_cash_books fixed = *answered;
    evtest_event event = {.kind = MONEY_ANSWERED_CASH_BOOKS, .len = MONEY_ANSWERED_BOOKS_BYTES + length, .payload = sent,
                          .time_us = 1000, .stored = stored};
    evtest_rc result = books_publish();
    if (result != EVTEST_OK) return result;
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    memcpy(sent + sizeof fixed, tail, length);
    return evtest_kit_deliver(&kit, &event);
}

bool books_render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error) {
    call_reply fixed;
    core_buf_t buffer;
    if (bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != 0x2233445566778899u || fixed.overflow != 0u || fixed.bytes != bytes - CALL_REPLY_BYTES) return false;
    if (!core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    *text = core_buf_str(&buffer);
    rendered[text->len] = 0;
    *is_error = fixed.is_error != 0u;
    return true;
}

bool books_rendered(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != MONEY_CALL_REPLY) return false;
    return books_render_payload(payload, head.len, text, is_error);
}

const char *books_text(const money_answered_cash_books *answered, bool *is_error) {
    core_str_t text;
    if (books_deliver(answered, "", false) != EVTEST_OK || !books_rendered(&text, is_error)) return "(no reply)";
    return rendered;
}

bool books_says(const money_answered_cash_books *answered, const char *expected) {
    bool is_error = true;
    const char *text = books_text(answered, &is_error);
    return !is_error && strcmp(text, expected) == 0;
}

bool books_refuses(const money_answered_cash_books *answered, const char *tail, const char *expected) {
    money_answered_cash_books fixed = *answered;
    core_str_t text;
    bool is_error = false;
    fixed.outcome = MONEY_BOOKS_BAD_ARGUMENTS;
    if (books_deliver(&fixed, tail, false) != EVTEST_OK || !books_rendered(&text, &is_error)) return false;
    return is_error && strcmp(rendered, expected) == 0;
}

bool books_broken_reply(const money_answered_cash_books *answered, const char *tail, bool stored) {
    core_str_t text;
    bool is_error = false;
    if (books_deliver(answered, tail, stored) != EVTEST_OK || !books_rendered(&text, &is_error)) return false;
    return is_error && strcmp(rendered, "the cash ledger is not available.\n") == 0;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    books_book *book = out->host;
    book->reserves++;
    if (len > sizeof book->bytes) return NULL;
    book->reserved_kind = kind;
    book->reserved_bytes = len;
    return book->bytes;
}

static void direct_commit(ev_out *out) {
    books_book *book = out->host;
    book->commits++;
}

static bool direct_without_scratch;

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = direct_without_scratch ? 0 : (uint32_t)sizeof scratch;
    return direct_without_scratch ? NULL : scratch;
}

void books_direct_run(const money_answered_cash_books *answered, const books_direct *given, books_book *book) {
    const ev_view_read reads[SHARED_COUNT] = {
        {.state = given->without_ledger ? NULL : &ledger_seed, .bytes = sizeof ledger_seed},
        {.state = given->without_sales ? NULL : &sales_seed, .bytes = sizeof sales_seed},
        {.state = given->without_venue ? NULL : &venue_seed, .bytes = sizeof venue_seed}};
    ev_view view = {.tail = (const unsigned char *)given->tail, .tail_bytes = given->tail_bytes, .reads = reads,
                    .read_count = SHARED_COUNT};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book, .scratch = direct_scratch};
    unsigned char payload[MONEY_ANSWERED_BOOKS_BYTES];
    ev_head head = {.len = MONEY_ANSWERED_BOOKS_BYTES + given->tail_bytes, .kind = MONEY_ANSWERED_CASH_BOOKS, .seq = 1,
                    .time_us = 1};
    memcpy(payload, answered, sizeof payload);
    memset(book, 0, sizeof *book);
    direct_without_scratch = given->without_scratch;
    view_cash_books_module.handlers[0].handle(&view, &head, payload, &out);
}

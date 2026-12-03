#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "systems/club/calendar/cal/cal.h"
#include "systems/club/people/people/people.h"
#include "systems/club/reservations/resv/resv.h"
#include "tools/parity/old/src/old_internal.h"

enum {
    SEED_BRAND = 1,
    SEED_EVENT_HOURS = 6,
    SEED_DAY = 86400,
    SEED_HOUR = 3600,
    SEED_EVENT_BASE = 0x10000,
    SEED_RESERVATION_BASE = 0x20000,
    SEED_TABLES = 100,
    SEED_PARTIES = 5,
    SEED_ARRIVAL_FIRST = 1200,
    SEED_ARRIVAL_STEP = 15,
    SEED_ARRIVALS = 8,
    SEED_WORD_BYTES = 72
};

static const char email_domain[] = "@example.org";

static const ev_type_t *row_of(uint16_t type) {
    const ev_type_t *rows = type < PEOPLE_ADD ? cal_types : resv_types;
    size_t count = type < PEOPLE_ADD ? cal_n_types : resv_n_types;
    if (type >= PEOPLE_ADD && type < RESV_PUT) {
        return people_type(type);
    }
    for (size_t index = 0; index < count; index++) {
        if (rows[index].id == type) {
            return &rows[index];
        }
    }
    return NULL;
}

static parity_old_rc import_command(parity_old_runner *runner, uint16_t type, const void *payload, size_t size) {
    ev_t command;
    app_import_t counts = {0, 0, 0};
    memset(&command, 0, sizeof command);
    if (!ev_put(&command, row_of(type), payload, size)) {
        return PARITY_OLD_E_SEED;
    }
    if (app_import(&runner->app, &command, sizeof command, &counts) != APP_OK || counts.rejected != 0) {
        return PARITY_OLD_E_SEED;
    }
    return PARITY_OLD_OK;
}

static core_str_t numbered(char *room, const char *word, uint64_t number, size_t digits) {
    core_buf_t out;
    uint64_t scale = 1;
    if (!core_buf_init(&out, room, SEED_WORD_BYTES)) {
        return (core_str_t){NULL, 0};
    }
    core_buf_put_str(&out, core_str_from_cstr(word));
    for (size_t index = 1; index < digits; index++) {
        scale *= 10u;
    }
    for (; scale > 1u && number < scale; scale /= 10u) {
        core_buf_put_char(&out, '0');
    }
    core_buf_put_u64(&out, number);
    return core_buf_overflow(&out) ? (core_str_t){NULL, 0} : core_buf_str(&out);
}

static void copy_text(char *into, size_t capacity, core_str_t text) {
    memcpy(into, text.ptr, text.len < capacity ? text.len : capacity);
}

static parity_old_rc seed_brand(parity_old_runner *runner) {
    cal_brand_t brand;
    memset(&brand, 0, sizeof brand);
    brand.brand = SEED_BRAND;
    copy_text(brand.name, sizeof brand.name, core_str_from_cstr("Club Example"));
    copy_text(brand.url_base, sizeof brand.url_base, core_str_from_cstr("https://club.example.com/"));
    return import_command(runner, CAL_PUT_BRAND, &brand, sizeof brand);
}

static parity_old_rc seed_event_text(parity_old_runner *runner, uint16_t type, uint32_t event, core_str_t text) {
    cal_event_text_t payload;
    memset(&payload, 0, sizeof payload);
    club_id_from_u32(payload.id, SEED_EVENT_BASE + event);
    copy_text(payload.text, sizeof payload.text, text);
    return import_command(runner, type, &payload, sizeof payload);
}

static parity_old_rc seed_event(parity_old_runner *runner, uint32_t event) {
    cal_event_core_t core;
    char room[SEED_WORD_BYTES];
    parity_old_rc result;
    memset(&core, 0, sizeof core);
    club_id_from_u32(core.id, SEED_EVENT_BASE + event);
    core.start_utc = (int64_t)PARITY_OLD_SEED_FIRST_NIGHT + (int64_t)event * SEED_DAY;
    core.end_utc = core.start_utc + (int64_t)SEED_EVENT_HOURS * SEED_HOUR;
    core.brand = SEED_BRAND;
    core.status = 1;
    core.kind = 1;
    result = import_command(runner, CAL_PUT_EVENT, &core, sizeof core);
    if (result == PARITY_OLD_OK) {
        result = seed_event_text(runner, CAL_PUT_NAME, event, numbered(room, "Night ", event + 1u, 2));
    }
    return result == PARITY_OLD_OK ? seed_event_text(runner, CAL_PUT_SLUG, event, numbered(room, "night-", event + 1u, 2))
                                   : result;
}

static parity_old_rc seed_person(parity_old_runner *runner, uint32_t person) {
    people_add_t add;
    char name_room[SEED_WORD_BYTES];
    char email_room[SEED_WORD_BYTES];
    bool caller = person <= PARITY_OLD_SEED_CALLERS;
    core_str_t name = numbered(name_room, caller ? "Caller " : "Person ", person, caller ? 2 : 3);
    core_str_t email = numbered(email_room, caller ? "caller" : "person", person, caller ? 2 : 3);
    size_t domain = sizeof email_domain - 1u;
    memset(&add, 0, sizeof add);
    if (name.len + email.len + domain > sizeof add.text) {
        return PARITY_OLD_E_SEED;
    }
    memcpy(add.text, name.ptr, name.len);
    memcpy(add.text + name.len, email.ptr, email.len);
    memcpy(add.text + name.len + email.len, email_domain, domain);
    add.name_len = (uint8_t)name.len;
    add.email_len = (uint8_t)(email.len + domain);
    return import_command(runner, PEOPLE_ADD, &add, sizeof add);
}

static void fill_reservation(resv_core_t *core, uint32_t number) {
    char room[SEED_WORD_BYTES];
    memset(core, 0, sizeof *core);
    club_id_from_u32(core->id, SEED_RESERVATION_BASE + number);
    club_id_from_u32(core->event, SEED_EVENT_BASE + (number - 1u) / SEED_TABLES);
    copy_text(core->table, sizeof core->table, numbered(room, "T", (number - 1u) % SEED_TABLES + 1u, 3));
    core->created_utc = (int64_t)PARITY_OLD_SEED_TIME - SEED_DAY + (int64_t)number;
    core->updated_utc = core->created_utc;
    core->arrival_min = (uint16_t)(SEED_ARRIVAL_FIRST + (number % SEED_ARRIVALS) * SEED_ARRIVAL_STEP);
    core->party = (uint8_t)(RESV_PARTY_MIN + number % SEED_PARTIES);
    core->status = RESV_ACTIVE;
    memcpy(core->lang, "en", sizeof core->lang);
    core->texts = RESV_T_NAME;
}

static parity_old_rc seed_reservation(parity_old_runner *runner, uint32_t number) {
    resv_core_t core;
    textparts_part_t part;
    char room[SEED_WORD_BYTES];
    parity_old_rc result;
    fill_reservation(&core, number);
    result = import_command(runner, RESV_PUT, &core, sizeof core);
    if (result != PARITY_OLD_OK || !textparts_make(numbered(room, "Guest ", number, 4), 0, &part)) {
        return result == PARITY_OLD_OK ? PARITY_OLD_E_SEED : result;
    }
    memcpy(part.owner, core.id, sizeof part.owner);
    part.field = RESV_TEXT_NAME;
    return import_command(runner, RESV_PUT_TEXT, &part, sizeof part);
}

static parity_old_rc seed_all(parity_old_runner *runner) {
    parity_old_rc result = seed_brand(runner);
    for (uint32_t event = 0; event < PARITY_OLD_SEED_EVENTS && result == PARITY_OLD_OK; event++) {
        result = seed_event(runner, event);
    }
    for (uint32_t person = 1; person <= PARITY_OLD_SEED_PEOPLE && result == PARITY_OLD_OK; person++) {
        result = seed_person(runner, person);
    }
    for (uint32_t number = 1; number <= PARITY_OLD_SEED_RESERVATIONS && result == PARITY_OLD_OK; number++) {
        result = seed_reservation(runner, number);
    }
    return result;
}

parity_old_rc parity_old_seed(parity_old_runner *runner) {
    parity_old_rc result;
    if (runner == NULL || runner->files.ops == NULL) {
        return PARITY_OLD_E_ARG;
    }
    runner->file = NULL;
    runner->queued = 0;
    result = old_start(runner, PARITY_OLD_SEED_TIME);
    return result == PARITY_OLD_OK ? seed_all(runner) : result;
}

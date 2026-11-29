#include "systems/club/staff/shifttool/tests/stfx.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/people/people/people.h"

enum { MEMORY_BYTES = 524288, FACTS_CAP = 8, BRAND = 1 };

static hub_t g_hub;
static _Alignas(64) unsigned char g_memory[MEMORY_BYTES];
static hub_t g_hub_saved;
static _Alignas(64) unsigned char g_memory_saved[MEMORY_BYTES];
static hub_sink_t g_sink;
static club_call_t g_call;
static shifttool_ctx_t g_ctx;
static ev_t g_facts[FACTS_CAP];
static ev_t g_log[STFX_LOG_CAP];
static size_t g_n_log;
static const club_module_t *const g_modules[] = {&people_module, &cal_module, &shifts_module};

static bool keep_facts(void *ctx, const ev_t *facts, size_t n) {
    size_t i;
    (void)ctx;
    for (i = 0; i < n; i++) {
        if (g_n_log < STFX_LOG_CAP) g_log[g_n_log++] = facts[i];
    }
    return true;
}

static void drop_signal(void *ctx, const ev_t *signal) {
    (void)ctx;
    (void)signal;
}

club_env_t stfx_env(void) {
    club_env_t env;
    env.slices = hub_slices(&g_hub);
    env.sink = hub_sink(&g_sink);
    env.call = &g_call;
    return env;
}

static bool is_rejection(uint16_t type) {
    return type == CAL_REJECTED || type == PEOPLE_REJECTED || type == SHIFTS_REJECTED;
}

static bool run(const ev_t *command) {
    club_env_t env = stfx_env();
    size_t n = 0, i;
    if (club_submit(&env, command, g_facts, FACTS_CAP, &n) != CLUB_SUBMIT_OK) return false;
    for (i = 0; i < n; i++) {
        if (is_rejection(g_facts[i].h.type)) return false;
    }
    return true;
}

bool stfx_submit(uint16_t type, const void *payload, size_t bytes) {
    ev_t command;
    memset(&command, 0, sizeof command);
    return ev_put(&command, hub_type(&g_hub, type), payload, bytes) && run(&command);
}

static bool put_brand(void) {
    cal_brand_t brand;
    memset(&brand, 0, sizeof brand);
    brand.brand = BRAND;
    memcpy(brand.name, "Invented House", 14);
    return stfx_submit(CAL_PUT_BRAND, &brand, sizeof brand);
}

bool stfx_open(int64_t now_utc) {
    club_env_t env;
    g_sink.hub = &g_hub;
    g_sink.out.ctx = NULL;
    g_sink.out.facts = keep_facts;
    g_sink.out.signal = drop_signal;
    g_call.person = 0;
    g_call.now_utc = now_utc;
    g_n_log = 0;
    if (hub_open(&g_hub, g_modules, 3, g_memory, sizeof g_memory, NULL) != HUB_OK) return false;
    env = stfx_env();
    return shifttool_toolset.bind(&g_ctx, &env) && put_brand();
}

void stfx_set_now(int64_t now_utc) {
    g_call.now_utc = now_utc;
}

void stfx_set_caller(uint32_t person) {
    g_call.person = person;
}

int64_t stfx_now(void) {
    return g_call.now_utc;
}

int64_t stfx_local(const char *date, int32_t hour, int32_t minute) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(date), &day)) return 0;
    return eutime_local_to_utc(day, hour * 3600 + minute * 60, CLUB_UTC_OFFSET_S);
}

uint32_t stfx_person(const char *name, const char *email) {
    ev_t command;
    people_text_t added;
    if (!people_make_add(&command, core_str_from_cstr(email), core_str_from_cstr(name)) || !run(&command)) return 0;
    if (g_facts[0].h.type != PEOPLE_ADDED) return 0;
    if (!ev_get(&g_facts[0], hub_type(&g_hub, PEOPLE_ADDED), &added, sizeof added)) return 0;
    return added.person;
}

bool stfx_remove_person(uint32_t person) {
    ev_t command;
    return people_make_remove(&command, person) && run(&command);
}

static bool uuid(const char *text, uint8_t id[CLUB_ID_BYTES]) {
    return club_id_from_uuid_text(id, text, strlen(text));
}

bool stfx_series(const char *text, const char *name) {
    cal_series_t series;
    memset(&series, 0, sizeof series);
    memcpy(series.name, name, strlen(name) < sizeof series.name ? strlen(name) : sizeof series.name);
    return uuid(text, series.id) && stfx_submit(CAL_PUT_SERIES, &series, sizeof series);
}

bool stfx_drop_series(const char *text) {
    cal_series_id_t series;
    return uuid(text, series.id) && stfx_submit(CAL_DROP_SERIES, &series, sizeof series);
}

static bool put_core(const char *text, const char *date, int32_t hour, int32_t minute, int32_t minutes_long,
                     uint8_t status) {
    cal_event_core_t core;
    memset(&core, 0, sizeof core);
    core.start_utc = stfx_local(date, hour, minute);
    core.end_utc = core.start_utc + (int64_t)minutes_long * 60;
    core.brand = BRAND;
    core.status = status;
    core.kind = 1;
    return uuid(text, core.id) && stfx_submit(CAL_PUT_EVENT, &core, sizeof core);
}

static bool put_name(const char *text, const char *name) {
    cal_event_text_t named;
    memset(&named, 0, sizeof named);
    memcpy(named.text, name, strlen(name) < sizeof named.text ? strlen(name) : sizeof named.text);
    return name[0] == 0 || (uuid(text, named.id) && stfx_submit(CAL_PUT_NAME, &named, sizeof named));
}

static bool put_series_of(const char *text, const char *series) {
    cal_event_series_t link;
    if (series == NULL) return true;
    return uuid(text, link.id) && uuid(series, link.series) &&
           stfx_submit(CAL_PUT_EVENT_SERIES, &link, sizeof link);
}

bool stfx_event(const char *text, const char *date, int32_t hour, int32_t minute, int32_t minutes_long,
                const char *name, const char *series) {
    return put_core(text, date, hour, minute, minutes_long, 1) && put_name(text, name) && put_series_of(text, series);
}

bool stfx_cancel(const char *text, const char *date, int32_t hour, int32_t minute, int32_t minutes_long) {
    return put_core(text, date, hour, minute, minutes_long, 3);
}

bool stfx_drop_event(const char *text) {
    cal_event_id_t event;
    return uuid(text, event.id) && stfx_submit(CAL_DROP_EVENT, &event, sizeof event);
}

bool stfx_position(const char *name, int32_t pay_cents) {
    shifts_position_t p;
    memset(&p, 0, sizeof p);
    p.pay_cents = pay_cents;
    memcpy(p.name, name, strlen(name) < sizeof p.name ? strlen(name) : sizeof p.name);
    return stfx_submit(SHIFTS_PUT_POSITION, &p, sizeof p);
}

static bool stage(const uint8_t series[CLUB_ID_BYTES], const shifts_line_t *lines, uint8_t n, uint8_t first) {
    shifts_stage_t st;
    uint8_t i;
    memset(&st, 0, sizeof st);
    memcpy(st.series, series, CLUB_ID_BYTES);
    st.first = first;
    st.total = n;
    st.n = (uint8_t)(n - first < SHIFTS_STAGE_LINES ? n - first : SHIFTS_STAGE_LINES);
    for (i = 0; i < st.n; i++) st.line[i] = lines[first + i];
    return stfx_submit(SHIFTS_STAGE_DEFAULTS, &st, sizeof st);
}

bool stfx_defaults(const char *text, const shifts_line_t *lines, uint8_t n) {
    shifts_commit_t commit;
    uint8_t first;
    memset(&commit, 0, sizeof commit);
    if (!uuid(text, commit.series)) return false;
    for (first = 0; first < n; first = (uint8_t)(first + SHIFTS_STAGE_LINES)) {
        if (!stage(commit.series, lines, n, first)) return false;
    }
    commit.total = n;
    commit.since_utc = g_call.now_utc;
    return stfx_submit(SHIFTS_COMMIT_DEFAULTS, &commit, sizeof commit);
}

size_t stfx_tick(int64_t now_utc) {
    club_tick_t tick = {now_utc, 1000};
    size_t before = g_n_log;
    if (!stfx_submit(CLUB_TICK, &tick, sizeof tick)) return 0;
    return g_n_log - before;
}

size_t stfx_log_len(void) {
    return g_n_log;
}

uint16_t stfx_log_type(size_t at) {
    return at < g_n_log ? g_log[at].h.type : 0;
}

bool stfx_log_get(size_t at, void *out, size_t bytes) {
    return at < g_n_log && ev_get(&g_log[at], hub_type(&g_hub, g_log[at].h.type), out, bytes);
}

const shifts_slice_t *stfx_staff(void) {
    return hub_slice(&g_hub, SHIFTS_SLICE);
}

shifttool_ctx_t *stfx_ctx(void) {
    return &g_ctx;
}

bool stfx_save(void) {
    g_hub_saved = g_hub;
    memcpy(g_memory_saved, g_memory, sizeof g_memory);
    return true;
}

bool stfx_restore(void) {
    g_hub = g_hub_saved;
    memcpy(g_memory, g_memory_saved, sizeof g_memory);
    g_n_log = 0;
    return true;
}

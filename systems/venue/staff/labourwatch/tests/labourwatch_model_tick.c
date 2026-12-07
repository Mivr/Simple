#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/labourwatch/tests/labourwatch_model.h"

enum { PENDING = 32, RAISED = 2048, LOOKBACK = 14, WARN_DAY = 25, OFFSET_S = 7200, FIRST_DAY = 10957,
       LAST_DAY = 47481, MICROSECONDS = 1000000 };

typedef struct model_scene {
    const model_world *world;
    shifts_reader reader;
    contracts_world contracts;
    int32_t today;
    int32_t tonight;
} model_scene;

static contracts_finding found_items[MODEL_FINDINGS_CAP];

static bool held(const labourwatch_raises *raises, uint16_t kind, const uint8_t *subject) {
    uint32_t count = raises->n_raised > RAISED ? RAISED : raises->n_raised;
    for (uint32_t index = 0; index < count; index++) {
        if (raises->raised[index].kind == kind && memcmp(raises->raised[index].subject, subject, 16) == 0) return true;
    }
    for (uint32_t slot = 0; slot < PENDING; slot++) {
        const labourwatch_pending *pending = &raises->pending[slot];
        if (pending->used != 0 && pending->pair.kind == kind && memcmp(pending->pair.subject, subject, 16) == 0) {
            return true;
        }
    }
    return false;
}

static bool room(const labourwatch_raises *raises) {
    for (uint32_t slot = 0; slot < PENDING; slot++) {
        if (raises->pending[slot].used == 0) return true;
    }
    return false;
}

static void put_le(uint8_t *subject, uint32_t offset, uint32_t value) {
    subject[offset] = (uint8_t)value;
    subject[offset + 1u] = (uint8_t)(value >> 8);
    subject[offset + 2u] = (uint8_t)(value >> 16);
    subject[offset + 3u] = (uint8_t)(value >> 24);
}

static bool day_valid(int32_t day) {
    return day >= FIRST_DAY && day <= LAST_DAY;
}

static bool scene_of(const model_world *world, int64_t time_us, model_scene *scene) {
    int64_t now_s;
    if (time_us == INT64_MIN || time_us < MICROSECONDS || !room(world->raises)) return false;
    now_s = time_us / MICROSECONDS;
    if (now_s > (int64_t)UINT32_MAX) return false;
    scene->world = world;
    scene->reader = (shifts_reader){world->roster, world->calendar};
    scene->contracts = (contracts_world){world->book, &scene->reader};
    scene->today = eutime_local_day(now_s, OFFSET_S);
    scene->tonight = eutime_night(now_s, OFFSET_S);
    return day_valid(scene->today) && day_valid(scene->tonight - LOOKBACK);
}

static void finding_subject(const contracts_finding *finding, uint8_t *subject) {
    memset(subject, 0, NOTIFY_SUBJECT_BYTES);
    put_le(subject, 0, finding->person);
    put_le(subject, 4, (uint32_t)eutime_week_monday(finding->night));
    subject[8] = finding->rule;
}

static bool pick_finding(const model_scene *scene, model_raise *raise) {
    contracts_range range = {scene->tonight - LOOKBACK, scene->tonight - 1};
    contracts_found found = {.items = found_items, .cap = MODEL_FINDINGS_CAP};
    size_t count = contracts_findings(&scene->contracts, &range, &found);
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    char day[16];
    if (found.matched > MODEL_FINDINGS_CAP) abort();
    for (size_t index = 0; index < count; index++) {
        const contracts_finding *finding = &found_items[index];
        finding_subject(finding, subject);
        if (!contracts_blocking(finding->rule) || held(scene->world->raises, 0x0601, subject)) continue;
        memcpy(raise->subject, subject, sizeof subject);
        day[eutime_day_to_text(finding->night, day, sizeof day - 1u)] = 0;
        raise->title_bytes = (uint32_t)snprintf(raise->title, sizeof raise->title, "Labour rule %u %s",
                                                (unsigned)finding->rule, day);
        raise->raised = true;
        raise->kind = 0x0601;
        raise->night = finding->night;
        return true;
    }
    return false;
}

static bool pick_schedule(const model_scene *scene, model_raise *raise) {
    int32_t first = eutime_month_first(scene->today);
    int32_t next;
    char month[16];
    if (first == 0 || scene->today - first + 1 < WARN_DAY) return false;
    next = eutime_month_next(first);
    if (!day_valid(next) || eutime_month_first(next) != next) return false;
    if (contracts_approval_of(scene->world->book, next) != NULL) return false;
    memset(raise->subject, 0, sizeof raise->subject);
    put_le(raise->subject, 0, (uint32_t)next);
    if (held(scene->world->raises, 0x0602, raise->subject)) return false;
    month[eutime_month_to_text(next, month, sizeof month - 1u)] = 0;
    raise->title_bytes = (uint32_t)snprintf(raise->title, sizeof raise->title, "Schedule %s not approved", month);
    raise->raised = true;
    raise->kind = 0x0602;
    raise->night = next;
    return true;
}

static bool fails(const model_scene *scene, int32_t night) {
    const venue_money_night *figures = venue_money_night_of(scene->world->money, night);
    contracts_staffing staffing;
    contracts_verdict verdict;
    if (figures == NULL || !venue_money_night_final(scene->world->money, night)) return false;
    contracts_staff_night(&scene->contracts, night, &staffing);
    for (uint8_t reg = 0; reg < 2; reg++) {
        contracts_judge(&staffing, figures, reg, &verdict);
        if (contracts_verdict_fails(&verdict)) return true;
    }
    return false;
}

static bool pick_coverage(const model_scene *scene, model_raise *raise) {
    char day[16];
    for (int32_t night = scene->tonight - LOOKBACK; night <= scene->tonight - 1; night++) {
        memset(raise->subject, 0, sizeof raise->subject);
        put_le(raise->subject, 0, (uint32_t)night);
        if (held(scene->world->raises, 0x0603, raise->subject) || !fails(scene, night)) continue;
        day[eutime_day_to_text(night, day, sizeof day - 1u)] = 0;
        raise->title_bytes = (uint32_t)snprintf(raise->title, sizeof raise->title, "Staffing %s", day);
        raise->raised = true;
        raise->kind = 0x0603;
        raise->night = night;
        return true;
    }
    return false;
}

model_raise model_tick(const model_world *world, int64_t time_us) {
    static model_scene scene;
    model_raise raise;
    memset(&raise, 0, sizeof raise);
    if (!scene_of(world, time_us, &scene)) return raise;
    if (pick_finding(&scene, &raise) || pick_schedule(&scene, &raise) || pick_coverage(&scene, &raise)) return raise;
    memset(&raise, 0, sizeof raise);
    return raise;
}

#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/labourwatch/src/labourwatch_inner.h"

typedef struct labourwatch_pick {
    const labourwatch_scene *scene;
    bool found;
    contracts_finding best;
} labourwatch_pick;

static labourwatch_scene_state now_of(int64_t time_us, int64_t *now_s) {
    *now_s = 0;
    if (time_us == INT64_MIN) return LABOURWATCH_SCENE_UNKNOWN;
    if (time_us < LABOURWATCH_MICROSECONDS) return LABOURWATCH_SCENE_NONE;
    *now_s = time_us / LABOURWATCH_MICROSECONDS;
    return *now_s <= (int64_t)UINT32_MAX ? LABOURWATCH_SCENE_OPEN : LABOURWATCH_SCENE_NONE;
}

labourwatch_scene_state labourwatch_scene_of(const labourwatch_world *world, int64_t time_us,
                                             labourwatch_scene *scene) {
    labourwatch_scene_state state;
    memset(scene, 0, sizeof *scene);
    scene->raises = world->raises;
    scene->money = world->money;
    scene->reader = (shifts_reader){.roster = world->roster, .calendar = world->calendar};
    scene->world = (contracts_world){.book = world->contracts, .reader = &scene->reader};
    if (scene->raises == NULL || scene->money == NULL || !contracts_world_ok(&scene->world)) {
        return LABOURWATCH_SCENE_NONE;
    }
    if (!labourwatch_pending_room(scene->raises)) return LABOURWATCH_SCENE_NONE;
    state = now_of(time_us, &scene->now_s);
    if (state != LABOURWATCH_SCENE_OPEN) return state;
    scene->today = eutime_local_day(scene->now_s, LABOURWATCH_UTC_OFFSET_S);
    scene->tonight = eutime_night(scene->now_s, LABOURWATCH_UTC_OFFSET_S);
    if (!contracts_day_ok(scene->tonight - LABOURWATCH_NIGHTS) || !contracts_day_ok(scene->today)) {
        return LABOURWATCH_SCENE_NONE;
    }
    return LABOURWATCH_SCENE_OPEN;
}

static void consider(void *context, const contracts_finding *finding) {
    labourwatch_pick *pick = context;
    labourwatch_pair pair = {.kind = NOTIFY_KIND_LABOUR_FINDING};
    labourwatch_finding_subject(finding, pair.subject);
    if (!labourwatch_pair_free(pick->scene->raises, &pair)) return;
    if (pick->found && !contracts_finding_before(finding, &pick->best)) return;
    pick->best = *finding;
    pick->found = true;
}

static bool plan_finding(const labourwatch_scene *scene, labourwatch_plan *plan) {
    static const char lead[] = "Labour rule ";
    labourwatch_pick pick = {.scene = scene, .found = false};
    contracts_walk walk = {.world = &scene->world,
                           .range = {scene->tonight - LABOURWATCH_NIGHTS, scene->tonight - 1},
                           .blocking_only = true, .visit = consider, .context = &pick};
    contracts_walk_all(&walk);
    if (!pick.found) return false;
    plan->pair.kind = NOTIFY_KIND_LABOUR_FINDING;
    labourwatch_finding_subject(&pick.best, plan->pair.subject);
    plan->night = pick.best.night;
    labourwatch_title_add(&plan->title, lead, sizeof lead - 1u);
    labourwatch_title_number(&plan->title, pick.best.rule);
    labourwatch_title_add(&plan->title, " ", 1);
    labourwatch_title_day(&plan->title, pick.best.night);
    return true;
}

static bool plan_schedule(const labourwatch_scene *scene, labourwatch_plan *plan) {
    static const char lead[] = "Schedule ";
    static const char rest[] = " not approved";
    int32_t this_month = eutime_month_first(scene->today);
    int32_t next_month;
    if (this_month == 0 || scene->today - this_month + 1 < LABOURWATCH_SCHEDULE_WARN_DAY) return false;
    next_month = eutime_month_next(this_month);
    if (!contracts_month_ok(next_month) || contracts_approval_of(scene->world.book, next_month) != NULL) return false;
    plan->pair.kind = NOTIFY_KIND_SCHEDULE_UNAPPROVED;
    labourwatch_day_subject(next_month, plan->pair.subject);
    if (!labourwatch_pair_free(scene->raises, &plan->pair)) return false;
    plan->night = next_month;
    labourwatch_title_add(&plan->title, lead, sizeof lead - 1u);
    labourwatch_title_month(&plan->title, next_month);
    labourwatch_title_add(&plan->title, rest, sizeof rest - 1u);
    return true;
}

static bool night_fails(const labourwatch_scene *scene, int32_t night) {
    contracts_staffing staffing;
    contracts_verdict verdict;
    const venue_money_night *figures = venue_money_night_of(scene->money, night);
    if (figures == NULL || figures->final == 0) return false;
    contracts_staff_night(&scene->world, night, &staffing);
    for (uint8_t reg = 0; reg < CONTRACTS_REGISTERS; reg++) {
        contracts_judge(&staffing, figures, reg, &verdict);
        if (contracts_verdict_fails(&verdict)) return true;
    }
    return false;
}

static bool plan_coverage(const labourwatch_scene *scene, labourwatch_plan *plan) {
    static const char lead[] = "Staffing ";
    plan->pair.kind = NOTIFY_KIND_COVERAGE;
    for (int32_t night = scene->tonight - LABOURWATCH_NIGHTS; night < scene->tonight; night++) {
        labourwatch_day_subject(night, plan->pair.subject);
        if (!labourwatch_pair_free(scene->raises, &plan->pair) || !night_fails(scene, night)) continue;
        plan->night = night;
        labourwatch_title_add(&plan->title, lead, sizeof lead - 1u);
        labourwatch_title_day(&plan->title, night);
        return true;
    }
    return false;
}

bool labourwatch_next_raise(const labourwatch_scene *scene, labourwatch_plan *plan) {
    memset(plan, 0, sizeof *plan);
    if (plan_finding(scene, plan) || plan_schedule(scene, plan)) return true;
    memset(plan, 0, sizeof *plan);
    return plan_coverage(scene, plan);
}

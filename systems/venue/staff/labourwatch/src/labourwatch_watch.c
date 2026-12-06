#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/labourwatch/src/labourwatch_inner.h"

typedef struct labourwatch_pick {
    const labourwatch_scene *scene;
    bool found;
    contracts_finding best;
} labourwatch_pick;

static bool now_of(const ev_head *head, int64_t *now_s) {
    *now_s = 0;
    if (!ev_time_known(head) || head->time_us < LABOURWATCH_MICROSECONDS) return false;
    *now_s = head->time_us / LABOURWATCH_MICROSECONDS;
    return *now_s <= (int64_t)UINT32_MAX;
}

bool labourwatch_open_scene(const ev_view *view, const ev_head *head, labourwatch_scene *scene) {
    int64_t now_s = 0;
    memset(scene, 0, sizeof *scene);
    scene->raises = labourwatch_read_raises(view);
    scene->money = labourwatch_read_money(view);
    scene->reader = (shifts_reader){.roster = labourwatch_read_roster(view), .calendar = labourwatch_read_calendar(view)};
    scene->world = (contracts_world){.book = labourwatch_read_contracts(view), .reader = &scene->reader};
    if (scene->raises == NULL || scene->money == NULL || !contracts_world_ok(&scene->world)) return false;
    if (!labourwatch_pending_room(scene->raises) || !now_of(head, &now_s)) return false;
    scene->today = eutime_local_day(now_s, LABOURWATCH_UTC_OFFSET_S);
    scene->tonight = eutime_night(now_s, LABOURWATCH_UTC_OFFSET_S);
    return contracts_day_ok(scene->tonight - LABOURWATCH_NIGHTS) && contracts_day_ok(scene->today);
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

static bool watch_findings(const labourwatch_scene *scene, ev_out *out) {
    static const char lead[] = "Labour rule ";
    labourwatch_pick pick = {.scene = scene, .found = false};
    contracts_walk walk = {.world = &scene->world,
                           .range = {scene->tonight - LABOURWATCH_NIGHTS, scene->tonight - 1},
                           .blocking_only = true, .visit = consider, .context = &pick};
    labourwatch_pair pair = {.kind = NOTIFY_KIND_LABOUR_FINDING};
    labourwatch_title title = {{0}, 0};
    contracts_walk_all(&walk);
    if (!pick.found) return false;
    labourwatch_title_add(&title, lead, sizeof lead - 1u);
    labourwatch_title_number(&title, pick.best.rule);
    labourwatch_title_add(&title, " ", 1);
    labourwatch_title_day(&title, pick.best.night);
    labourwatch_finding_subject(&pick.best, pair.subject);
    labourwatch_raise(out, &pair, pick.best.night, &title);
    return true;
}

static bool watch_schedule(const labourwatch_scene *scene, ev_out *out) {
    static const char lead[] = "Schedule ";
    static const char rest[] = " not approved";
    int32_t this_month = eutime_month_first(scene->today);
    int32_t next_month;
    labourwatch_pair pair = {.kind = NOTIFY_KIND_SCHEDULE_UNAPPROVED};
    labourwatch_title title = {{0}, 0};
    if (this_month == 0 || scene->today - this_month + 1 < LABOURWATCH_SCHEDULE_WARN_DAY) return false;
    next_month = eutime_month_next(this_month);
    if (!contracts_month_ok(next_month) || contracts_approval_of(scene->world.book, next_month) != NULL) return false;
    labourwatch_day_subject(next_month, pair.subject);
    if (!labourwatch_pair_free(scene->raises, &pair)) return false;
    labourwatch_title_add(&title, lead, sizeof lead - 1u);
    labourwatch_title_month(&title, next_month);
    labourwatch_title_add(&title, rest, sizeof rest - 1u);
    labourwatch_raise(out, &pair, next_month, &title);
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

static void watch_coverage(const labourwatch_scene *scene, ev_out *out) {
    static const char lead[] = "Staffing ";
    labourwatch_pair pair = {.kind = NOTIFY_KIND_COVERAGE};
    for (int32_t night = scene->tonight - LABOURWATCH_NIGHTS; night < scene->tonight; night++) {
        labourwatch_title title = {{0}, 0};
        labourwatch_day_subject(night, pair.subject);
        if (!labourwatch_pair_free(scene->raises, &pair) || !night_fails(scene, night)) continue;
        labourwatch_title_add(&title, lead, sizeof lead - 1u);
        labourwatch_title_day(&title, night);
        labourwatch_raise(out, &pair, night, &title);
        return;
    }
}

void labourwatch_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    labourwatch_scene scene;
    (void)event;
    if (!labourwatch_open_scene(view, head, &scene)) return;
    if (watch_findings(&scene, out) || watch_schedule(&scene, out)) return;
    watch_coverage(&scene, out);
}

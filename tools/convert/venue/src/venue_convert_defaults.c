#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/venue/src/venue_convert_internal.h"

_Static_assert(sizeof(old_shifts_line_t) == sizeof(staff_default_line), "an old line is a new line");
_Static_assert(sizeof(((venue_convert_staging *)0)->lines[0]) == sizeof(staff_default_line), "a staged line is a line");
_Static_assert(OLD_STAFF_LINES_CAP == STAFF_LINES_MAX, "the lines of a default set");
_Static_assert(OLD_STAFF_LINES_CAP == VENUE_CONVERT_LINES, "the staging holds a default set");
_Static_assert(OLD_STAFF_ID_BYTES == sizeof(((venue_convert_staging *)0)->series), "the staging holds a series");

static bool stage_fits(const old_shifts_stage_t *stage) {
    if (stage->count == 0 || stage->count > OLD_STAFF_STAGE_LINES) return false;
    if (stage->total == 0 || stage->total > OLD_STAFF_LINES_CAP) return false;
    return (uint32_t)stage->first + stage->count <= stage->total;
}

static bool stage_clean(const old_shifts_stage_t *stage) {
    const unsigned char *bytes = (const unsigned char *)stage->line;
    uint32_t used = (uint32_t)stage->count * (uint32_t)sizeof stage->line[0];
    if (stage->reserved != 0 || !venue_convert_zero(stage->reserved2, sizeof stage->reserved2)) return false;
    return venue_convert_zero(bytes + used, (uint32_t)sizeof stage->line - used);
}

static void stage_into(venue_convert_staging *staging, const old_shifts_stage_t *stage) {
    if (stage->first == 0 || !venue_convert_same(staging->series, stage->series) || staging->total != stage->total) {
        memset(staging, 0, sizeof *staging);
        memcpy(staging->series, stage->series, sizeof staging->series);
        staging->total = stage->total;
    }
    for (uint32_t index = 0; index < stage->count; index++) {
        memcpy(staging->lines[stage->first + index], &stage->line[index], sizeof stage->line[index]);
        staging->have = (uint16_t)(staging->have | (1u << (stage->first + index)));
    }
}

convert_rc venue_convert_stage_defaults(venue_convert *venue, const convert_old *record) {
    old_shifts_stage_t stage;
    memcpy(&stage, record->payload, sizeof stage);
    if (!stage_fits(&stage) || !stage_clean(&stage)) return CONVERT_MAPPING;
    stage_into(&venue->staging, &stage);
    return CONVERT_OK;
}

static bool commit_fits(const venue_convert_staging *staging, const old_shifts_commit_t *commit) {
    uint32_t all;
    uint32_t heads = 0;
    if (commit->total > OLD_STAFF_LINES_CAP || !venue_convert_zero(commit->reserved, sizeof commit->reserved)) return false;
    if (!venue_convert_same(staging->series, commit->series) || staging->total != commit->total) return false;
    all = (1u << commit->total) - 1u;
    if ((staging->have & all) != all) return false;
    for (uint32_t index = 0; index < commit->total; index++) heads += staging->lines[index][1];
    return heads > 0 && heads <= STAFF_LINE_SHIFTS_MAX;
}

static convert_rc emit_defaults(venue_convert *venue, convert *frame, const old_shifts_commit_t *commit, uint32_t lines) {
    staff_defaults event;
    venue_convert_out out = {STAFF_SHIFTS_DEFAULTS_SET, sizeof event, CONVERT_TIME_WHEN, commit->since_utc};
    memset(&event, 0, sizeof event);
    memcpy(event.series, commit->series, sizeof event.series);
    event.line_count = (uint16_t)lines;
    memcpy(venue->payload, &event, sizeof event);
    for (uint32_t index = 0; index < lines; index++) {
        memcpy(venue->payload + sizeof event + index * sizeof(staff_default_line), venue->staging.lines[index],
               sizeof(staff_default_line));
    }
    out.bytes += lines * (uint32_t)sizeof(staff_default_line);
    return venue_convert_emit(venue, frame, &out);
}

convert_rc venue_convert_commit_defaults(venue_convert *venue, const convert_old *record, convert *frame) {
    old_shifts_commit_t commit;
    memcpy(&commit, record->payload, sizeof commit);
    if (commit.total == 0 && venue_convert_zero(commit.reserved, sizeof commit.reserved)) {
        return emit_defaults(venue, frame, &commit, 0);
    }
    if (!commit_fits(&venue->staging, &commit)) return CONVERT_MAPPING;
    return emit_defaults(venue, frame, &commit, commit.total);
}

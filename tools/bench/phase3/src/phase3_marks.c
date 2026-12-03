#include "tools/bench/phase3/phase3_new.h"

static uint64_t slack(void) {
    return 2u * (uint64_t)club_host.block_bytes;
}

static uint64_t group_with_commit(void) {
    return (uint64_t)club_host.group_bytes + RAWFILE_COMMIT_BYTES + slack();
}

static uint64_t floor_mark(void) {
    uint64_t floor = RAWFILE_CUT_HEAD_BYTES + group_with_commit() + RAWFILE_FIRST_GROUP_MAX + slack();
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        floor += (uint64_t)club_application.systems[system]->step_bytes + RAWFILE_COMMIT_BYTES + slack();
    }
    return floor;
}

static uint64_t drain_mark(void) {
    uint64_t drain = 0;
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        const ev_system *declared = club_application.systems[system];
        drain += (uint64_t)declared->inbox_inputs * declared->step_bytes;
    }
    return drain;
}

phase3_marks phase3_marks_of(void) {
    phase3_marks marks;
    marks.floor = floor_mark();
    marks.step = marks.floor + group_with_commit();
    marks.drain = drain_mark();
    marks.push = marks.step + marks.drain;
    return marks;
}

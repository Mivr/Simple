#include <string.h>

#include "systems/club/icash/icashwire/src/icashwire_internal.h"

static const char made_a_new_one[] = "the POS made a new category instead of changing this one";

_Static_assert(sizeof made_a_new_one - 1u <= POS_REASON_BYTES, "the fixed refusal fits a reason");

bool icash_issue_failure(icash_walk_t *walk, uint16_t type, const char *reason, size_t len) {
    pos_failure_t failure;
    memset(&failure, 0, sizeof failure);
    failure.change = walk->arg.id;
    failure.rev = walk->arg.rev;
    memcpy(failure.reason, reason, len < sizeof failure.reason ? len : sizeof failure.reason);
    return icash_issue(walk, type, &failure, sizeof failure);
}

static uint8_t issue_done(icash_walk_t *walk, uint32_t group) {
    pos_category_done_t done;
    memset(&done, 0, sizeof done);
    done.change = walk->arg.id;
    done.rev = walk->arg.rev;
    done.group = group;
    if (!icash_issue(walk, POS_CATEGORY_DONE, &done, sizeof done)) return ICASH_ANSWER_MALFORMED;
    return ICASH_ANSWER_CHANGE_DONE;
}

static uint8_t add_answer(icash_walk_t *walk, const icash_survey_t *survey) {
    if (survey->mode != ICASH_MODE_CREATED || survey->group_id == 0) return ICASH_ANSWER_MALFORMED;
    walk->done.pos_id = survey->group_id;
    return issue_done(walk, survey->group_id);
}

static uint8_t made_new_instead(icash_walk_t *walk) {
    if (!icash_issue_failure(walk, POS_CATEGORY_REFUSED, made_a_new_one, sizeof made_a_new_one - 1u)) {
        return ICASH_ANSWER_MALFORMED;
    }
    return ICASH_ANSWER_CHANGE_REFUSED;
}

static uint8_t update_answer(icash_walk_t *walk, const icash_survey_t *survey) {
    if (survey->mode == ICASH_MODE_CREATED) return made_new_instead(walk);
    if (survey->mode != ICASH_MODE_UPDATED || survey->group_id == 0) return ICASH_ANSWER_MALFORMED;
    if (survey->group_id != walk->arg.group) return ICASH_ANSWER_MALFORMED;
    return issue_done(walk, 0);
}

uint8_t icash_group_answer(icash_walk_t *walk, uint16_t operation, const icash_survey_t *survey) {
    if (operation == ICASH_OP_GROUP_ADD) return add_answer(walk, survey);
    if (operation == ICASH_OP_GROUP_UPDATE) return update_answer(walk, survey);
    return ICASH_ANSWER_MALFORMED;
}

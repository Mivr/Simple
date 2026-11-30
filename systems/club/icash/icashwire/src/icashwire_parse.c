#include <stddef.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "systems/club/icash/icashwire/src/icashwire_internal.h"

enum { HTTP_OK = 200, HTTP_UNAUTHORIZED = 401, HTTP_FORBIDDEN = 403, HTTP_TOO_MANY = 429 };

typedef struct {
    uint8_t answer;
    club_net_outcome_t outcome;
} icash_verdict_t;

static icash_verdict_t verdict(uint8_t answer, club_net_outcome_t outcome) {
    icash_verdict_t result = {answer, outcome};
    return result;
}

static icash_verdict_t malformed(void) {
    return verdict(ICASH_ANSWER_MALFORMED, CLUB_NET_BAD_ANSWER);
}

static icash_verdict_t http_verdict(uint16_t http_status) {
    if (http_status == HTTP_TOO_MANY) return verdict(ICASH_ANSWER_HTTP_ERROR, CLUB_NET_LIMITED);
    if (http_status == HTTP_UNAUTHORIZED || http_status == HTTP_FORBIDDEN) {
        return verdict(ICASH_ANSWER_HTTP_ERROR, CLUB_NET_UNAUTHORIZED);
    }
    return verdict(ICASH_ANSWER_HTTP_ERROR, CLUB_NET_BAD_ANSWER);
}

static bool change_operation(uint16_t operation) {
    return operation == ICASH_OP_ADD || operation == ICASH_OP_UPDATE;
}

static icash_verdict_t refuse_change(icash_walk_t *walk, uint16_t type, const icash_survey_t *survey) {
    if (!icash_issue_failure(walk, type, survey->reason, survey->reason_len)) return malformed();
    return verdict(ICASH_ANSWER_CHANGE_REFUSED, CLUB_NET_REFUSED);
}

static void bump_nonce(icash_session_t *session) {
    if (session->last_nonce > INT64_MAX - ICASH_NONCE_BUMP_S) session->last_nonce = INT64_MAX;
    else session->last_nonce += ICASH_NONCE_BUMP_S;
}

static icash_verdict_t error_verdict(icash_walk_t *walk, uint16_t operation, bool login, const icash_survey_t *survey) {
    switch (survey->message) {
    case ICASH_MESSAGE_SESSION_LOST:
        walk->session->state = ICASH_SESSION_NONE;
        return verdict(ICASH_ANSWER_SESSION_LOST, CLUB_NET_REFUSED);
    case ICASH_MESSAGE_ACCESS_DENIED: return verdict(ICASH_ANSWER_ACCESS_DENIED, CLUB_NET_UNAUTHORIZED);
    case ICASH_MESSAGE_BAD_SIGNATURE:
        bump_nonce(walk->session);
        return verdict(ICASH_ANSWER_BAD_SIGNATURE, CLUB_NET_UNAUTHORIZED);
    default: break;
    }
    if (!login && operation == ICASH_OP_ITEMS && survey->message == ICASH_MESSAGE_SORT_REFUSED) {
        return verdict(ICASH_ANSWER_SORT_REFUSED, CLUB_NET_REFUSED);
    }
    if (!login && change_operation(operation)) return refuse_change(walk, POS_CHANGE_REFUSED, survey);
    if (!login && icash_group_write(operation)) return refuse_change(walk, POS_CATEGORY_REFUSED, survey);
    return verdict(ICASH_ANSWER_API_ERROR, CLUB_NET_REFUSED);
}

static icash_verdict_t login_verdict(icash_session_t *session, const icash_survey_t *survey) {
    if (survey->ses_len == 0) return malformed();
    memset(session->ses, 0, sizeof session->ses);
    memcpy(session->ses, survey->ses, survey->ses_len);
    session->ses_len = survey->ses_len;
    session->state = ICASH_SESSION_OPEN;
    return verdict(ICASH_ANSWER_LOGGED_IN, CLUB_NET_OK);
}

static icash_verdict_t change_done(icash_walk_t *walk, uint16_t operation, const icash_survey_t *survey) {
    pos_change_done_t done;
    memset(&done, 0, sizeof done);
    done.change = walk->arg.id;
    done.rev = walk->arg.rev;
    if (operation == ICASH_OP_ADD) {
        if (survey->sale_item_id == 0) return malformed();
        done.pos_id = survey->sale_item_id;
        walk->done.pos_id = done.pos_id;
    }
    if (!icash_issue(walk, POS_CHANGE_DONE, &done, sizeof done)) return malformed();
    return verdict(ICASH_ANSWER_CHANGE_DONE, CLUB_NET_OK);
}

static bool list_shape(const icash_survey_t *survey) {
    return survey->data == ICASH_SHAPE_OBJECT && survey->list == ICASH_SHAPE_ARRAY;
}

static bool data_pass(icash_walk_t *walk, uint16_t operation, const icash_survey_t *survey) {
    if (operation != ICASH_OP_RECEIPT && !list_shape(survey)) return false;
    walk->done.last_id = walk->arg.prev_id;
    walk->done.total = survey->total_ok ? survey->total : 0;
    switch (operation) {
    case ICASH_OP_ITEMS: return icash_parse_items(walk, survey);
    case ICASH_OP_COMPLETED: return icash_parse_completed(walk, survey);
    case ICASH_OP_DELETED: return icash_parse_deleted(walk, survey);
    case ICASH_OP_OPEN: return icash_parse_open(walk, survey);
    case ICASH_OP_GROUPS: return icash_parse_groups(walk, survey);
    default: return icash_parse_receipt(walk, survey->data == ICASH_SHAPE_OBJECT);
    }
}

static icash_verdict_t group_verdict(icash_walk_t *walk, uint16_t operation, const icash_survey_t *survey) {
    uint8_t answer = icash_group_answer(walk, operation, survey);
    if (answer == ICASH_ANSWER_CHANGE_DONE) return verdict(answer, CLUB_NET_OK);
    if (answer == ICASH_ANSWER_CHANGE_REFUSED) return verdict(answer, CLUB_NET_REFUSED);
    return malformed();
}

static icash_verdict_t data_verdict(icash_walk_t *walk, uint16_t operation, const icash_survey_t *survey) {
    if (change_operation(operation)) return change_done(walk, operation, survey);
    if (icash_group_write(operation)) return group_verdict(walk, operation, survey);
    if (!data_pass(walk, operation, survey)) return malformed();
    return verdict(ICASH_ANSWER_DATA, CLUB_NET_OK);
}

typedef struct {
    icash_walk_t walk;
    icash_survey_t survey;
    char scratch[ICASH_STRING_MAX_BYTES];
} icash_work_t;

static icash_verdict_t judge(icash_work_t *work, uint16_t operation, bool login, core_str_t body) {
    icash_walk_t *walk = &work->walk;
    if (!icash_survey(&walk->reader, body, work->scratch, &work->survey)) return malformed();
    if (work->survey.status == ICASH_TOP_STATUS_ZERO) return error_verdict(walk, operation, login, &work->survey);
    if (work->survey.status != ICASH_TOP_STATUS_ONE) return malformed();
    if (login) return login_verdict(walk->session, &work->survey);
    if (!icash_reader_open(&walk->reader, body, work->scratch)) return malformed();
    return data_verdict(walk, operation, &work->survey);
}

static bool wanted_ok(const club_net_wanted_t *wanted) {
    return wanted->adapter == CLUB_ADAPTER_ICASH && wanted->op >= ICASH_OP_ITEMS && wanted->op <= ICASH_OP_GROUP_UPDATE;
}

static icash_verdict_t judge_in_arena(icash_work_t *work, const club_net_wanted_t *wanted, bool login, core_str_t body,
                                      uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]) {
    icash_verdict_t result = judge(work, wanted->op, login, body);
    memcpy(done_arg, &work->walk.done, sizeof work->walk.done);
    return result;
}

static icash_verdict_t run(icash_session_t *session, const club_net_wanted_t *wanted, core_str_t body,
                           core_arena_t *arena, const club_commands_t *out, uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]) {
    bool login = session->state == ICASH_SESSION_LOGIN_SENT;
    size_t mark = core_arena_mark(arena);
    icash_work_t *work;
    icash_verdict_t result = malformed();
    if (!wanted_ok(wanted)) return result;
    work = core_arena_alloc(arena, sizeof *work, sizeof(uint64_t));
    if (work == NULL) return result;
    memset(&work->walk, 0, sizeof work->walk);
    work->walk.session = session;
    work->walk.out = out;
    work->walk.arena = arena;
    memcpy(&work->walk.arg, wanted->arg, sizeof work->walk.arg);
    result = judge_in_arena(work, wanted, login, body, done_arg);
    if (!core_arena_reset_to(arena, mark)) return malformed();
    return result;
}

static bool arguments_ok(const icash_session_t *session, const club_net_wanted_t *wanted, const core_arena_t *arena,
                         const club_commands_t *out) {
    return session != NULL && wanted != NULL && arena != NULL && out != NULL && out->command != NULL;
}

club_net_outcome_t icash_parse(void *session, const club_net_wanted_t *wanted, uint16_t http_status, core_str_t body,
                               core_arena_t *arena, const club_commands_t *out,
                               uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]) {
    icash_session_t *state = session;
    icash_verdict_t result = malformed();
    bool login;
    if (done_arg == NULL) return CLUB_NET_BAD_ANSWER;
    memset(done_arg, 0, CLUB_NET_DONE_ARG_BYTES);
    if (!arguments_ok(state, wanted, arena, out)) {
        done_arg[offsetof(icash_done_t, answer)] = ICASH_ANSWER_MALFORMED;
        return CLUB_NET_BAD_ANSWER;
    }
    login = state->state == ICASH_SESSION_LOGIN_SENT;
    result = http_status == HTTP_OK ? run(state, wanted, body, arena, out, done_arg) : http_verdict(http_status);
    if (login && result.answer != ICASH_ANSWER_LOGGED_IN) state->state = ICASH_SESSION_NONE;
    if (result.answer == ICASH_ANSWER_MALFORMED) memset(done_arg, 0, CLUB_NET_DONE_ARG_BYTES);
    done_arg[offsetof(icash_done_t, answer)] = result.answer;
    return result.outcome;
}

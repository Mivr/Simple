#include "ctest/ctest.h"
#include "lib/view/args/args.h"
#include "lib/view/args/tests/kit.h"

static const char *const create_names[] = {"title", "body"};
static const char *const list_names[] = {"status", "kind", "mine", "offset"};
static const char *const get_names[] = {"id", "comments_from"};
static const char *const comment_names[] = {"id", "text"};
static const char *const edit_names[] = {"id", "title", "body"};
static const char *const withdraw_names[] = {"id", "note"};
static const char *const set_names[] = {"id", "status", "duplicate_of", "note"};

static const args_keys create_keys = {.names = create_names, .count = 2, .echo = ARGS_ECHO_MARK_CUT,
                                      .before = "unknown argument ", .after = "; the arguments are title and body"};
static const args_keys list_keys = {.names = list_names, .count = 4, .echo = ARGS_ECHO_MARK_CUT,
                                    .before = "unknown argument ",
                                    .after = "; the arguments are status, kind, mine and offset"};
static const args_keys get_keys = {.names = get_names, .count = 2, .echo = ARGS_ECHO_MARK_CUT,
                                   .before = "unknown argument ", .after = "; the arguments are id and comments_from"};
static const args_keys comment_keys = {.names = comment_names, .count = 2, .echo = ARGS_ECHO_MARK_CUT,
                                       .before = "unknown argument ", .after = "; the arguments are id and text"};
static const args_keys edit_keys = {.names = edit_names, .count = 3, .echo = ARGS_ECHO_MARK_CUT,
                                    .before = "unknown argument ", .after = "; the arguments are id, title and body"};
static const args_keys withdraw_keys = {.names = withdraw_names, .count = 2, .echo = ARGS_ECHO_MARK_CUT,
                                        .before = "unknown argument ", .after = "; the arguments are id and note"};
static const args_keys set_keys = {.names = set_names, .count = 4, .echo = ARGS_ECHO_MARK_CUT,
                                   .before = "unknown argument ",
                                   .after = "; the arguments are id, status, duplicate_of and note"};

static void t_feedback_unknown_key_of_each_action(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"title\":\"x\",\"colour\":1}", &create_keys),
                 "unknown argument colour; the arguments are title and body");
    CHECK_EQ_STR(test, kit_unknown("{\"kind\":\"bug\"}", &create_keys),
                 "unknown argument kind; the arguments are title and body");
    CHECK_EQ_STR(test, kit_unknown("{\"page\":2}", &list_keys),
                 "unknown argument page; the arguments are status, kind, mine and offset");
    CHECK_EQ_STR(test, kit_unknown("{\"id\":1,\"comment_page\":2}", &get_keys),
                 "unknown argument comment_page; the arguments are id and comments_from");
    CHECK_EQ_STR(test, kit_unknown("{\"id\":1,\"body\":\"x\"}", &comment_keys),
                 "unknown argument body; the arguments are id and text");
    CHECK_EQ_STR(test, kit_unknown("{\"id\":1,\"note\":\"x\"}", &edit_keys),
                 "unknown argument note; the arguments are id, title and body");
    CHECK_EQ_STR(test, kit_unknown("{\"id\":1,\"status\":\"x\"}", &withdraw_keys),
                 "unknown argument status; the arguments are id and note");
    CHECK_EQ_STR(test, kit_unknown("{\"id\":1,\"status\":\"planned\",\"text\":\"x\"}", &set_keys),
                 "unknown argument text; the arguments are id, status, duplicate_of and note");
}

static void t_feedback_shows_control_bytes_as_question_marks(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"a\\nb\\u0000c\\u007f\":1}", &list_keys),
                 "unknown argument a?b?c?; the arguments are status, kind, mine and offset");
}

static void t_feedback_cuts_a_long_key_on_a_character_and_marks_it(ctest_t *test) {
    const char *key = kit_join(kit_repeat("k", 63), "\xd0\xb6\xd0\xb6");
    CHECK_EQ_STR(test, kit_unknown(kit_object(key, "1"), &list_keys),
                 kit_join(kit_join("unknown argument ", kit_repeat("k", 63)),
                          "...; the arguments are status, kind, mine and offset"));
}

static void t_feedback_marks_no_cut_at_exactly_64_bytes(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown(kit_object(kit_repeat("k", 64), "1"), &list_keys),
                 kit_join(kit_join("unknown argument ", kit_repeat("k", 64)),
                          "; the arguments are status, kind, mine and offset"));
    CHECK_EQ_STR(test, kit_unknown(kit_object(kit_repeat("k", 65), "1"), &list_keys),
                 kit_join(kit_join("unknown argument ", kit_repeat("k", 64)),
                          "...; the arguments are status, kind, mine and offset"));
}

static void t_feedback_shows_an_empty_key_as_nothing(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"\":1}", &list_keys),
                 "unknown argument ; the arguments are status, kind, mine and offset");
}

CTEST_SUITE("args_echo_mark_cut", {"feedback_unknown_key_of_each_action", t_feedback_unknown_key_of_each_action},
            {"feedback_shows_control_bytes_as_question_marks", t_feedback_shows_control_bytes_as_question_marks},
            {"feedback_cuts_a_long_key_on_a_character_and_marks_it",
             t_feedback_cuts_a_long_key_on_a_character_and_marks_it},
            {"feedback_marks_no_cut_at_exactly_64_bytes", t_feedback_marks_no_cut_at_exactly_64_bytes},
            {"feedback_shows_an_empty_key_as_nothing", t_feedback_shows_an_empty_key_as_nothing})

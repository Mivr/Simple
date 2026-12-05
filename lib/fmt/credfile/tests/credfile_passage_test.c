#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/credfile/credfile.h"
#include "lib/fmt/credfile/tests/credkit.h"

static const char invalid_at[] = "the credentials file is invalid at line ";
static const char unbound[] = " binds a name that is not a secret of the file";
static const char takes_twice[] = " takes from a host that an earlier passage takes from";
static const char passes_twice[] = " passes to a host that an earlier passage passes to";

static char want[CREDKIT_WHY_BYTES];

static bool refused_as(const char *text, const char *line_and_key, const char *tail) {
    core_buf_t built;
    if (!core_buf_init(&built, want, sizeof want)) {
        return false;
    }
    core_buf_put_str(&built, core_str_from_cstr(invalid_at));
    core_buf_put_str(&built, core_str_from_cstr(line_and_key));
    core_buf_put_str(&built, core_str_from_cstr(tail));
    return credkit_load(text) == CREDFILE_E_INVALID && credkit_why_is(want) && credkit_file()->count == 0;
}

static uint8_t kind_of(uint32_t position) { return credkit_file()->entry[position].kind; }

static bool no_passage(void) { return credfile_passage_at(credkit_file(), 0).count == 0; }

static void t_a_taken_hosts_line_without_its_secret_is_a_passage(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("VENDOR_TAKEN_HOSTS=login.example,api.example\nKEY=fake-key\n"), CREDFILE_OK);
    CHECK_EQ_U64(test, kind_of(0), CREDFILE_PASSAGE);
    CHECK_EQ_U64(test, kind_of(1), CREDFILE_SECRET);
    CHECK(test, credkit_passage_is(0, "login.example,api.example"));
    CHECK_EQ_U64(test, credfile_passage_at(credkit_file(), 1).count, 0);
    CHECK(test, credkit_missing("VENDOR_TAKEN_HOSTS") && credkit_missing("VENDOR_TAKEN"));
    CHECK_EQ_U64(test, credkit_hosts("VENDOR_TAKEN").count, 0);
    CHECK_EQ_U64(test, credkit_hosts("VENDOR_TAKEN_HOSTS").count, 0);
    CHECK(test, credkit_value_is("KEY", "fake-key"));
    CHECK_EQ_U64(test, core_buf_len(credkit_why()), 0);
}

static void t_a_taken_hosts_line_with_its_secret_binds_it_as_before(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("X_TAKEN_HOSTS=a.example,b.example\nX_TAKEN=fake-x\n"), CREDFILE_OK);
    CHECK_EQ_U64(test, kind_of(0), CREDFILE_HOST_LINE);
    CHECK(test, credkit_hosts_are("X_TAKEN", "a.example,b.example"));
    CHECK(test, credkit_value_is("X_TAKEN", "fake-x"));
    CHECK(test, no_passage());
}

static void t_another_unbound_hosts_line_is_still_refused(ctest_t *test) {
    CHECK(test, refused_as("TAKEN_HOSTS=a.example,b.example\n", "1: TAKEN_HOSTS", unbound));
    CHECK(test, refused_as("A=fake\nX_TAKENX_HOSTS=a.example,b.example\n", "2: X_TAKENX_HOSTS", unbound));
    CHECK(test, refused_as("X_TAKEN_HOSTS=a.example\nX_TAKEN_HOSTS_HOSTS=a.example\n", "2: X_TAKEN_HOSTS_HOSTS", unbound));
    CHECK(test, refused_as("X_HOSTS=a.example,b.example\n", "1: X_HOSTS", unbound));
}

static void t_a_host_fed_by_two_passages_refuses_the_file(ctest_t *test) {
    static const credkit_refusal rows[] = {
        {"A_TAKEN_HOSTS=one.example,two.example\nB_TAKEN_HOSTS=three.example,four.example,two.example\n",
         "the credentials file is invalid at line 2: B_TAKEN_HOSTS passes to a host that an earlier passage passes to",
         "example"},
        {"A_TAKEN_HOSTS=one.example,two.example,six.example\nK=fake\n#\nB_TAKEN_HOSTS=three.example,six.example\n",
         "the credentials file is invalid at line 4: B_TAKEN_HOSTS passes to a host that an earlier passage passes to",
         "six"},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK_EQ_STR(test, credkit_refusal_fault(&rows[index]), NULL);
    }
}

static void t_a_taking_host_with_two_lines_refuses_the_file(ctest_t *test) {
    static const credkit_refusal rows[] = {
        {"A_TAKEN_HOSTS=one.example,two.example\n\nB_TAKEN_HOSTS=one.example,three.example\n",
         "the credentials file is invalid at line 3: B_TAKEN_HOSTS takes from a host that an earlier passage takes from",
         "example"},
        {"A_TAKEN_HOSTS=one.example\nB_TAKEN_HOSTS=one.example\n",
         "the credentials file is invalid at line 2: B_TAKEN_HOSTS takes from a host that an earlier passage takes from",
         "one"},
        {"A_TAKEN_HOSTS=one.example,two.example\nB_TAKEN_HOSTS=one.example,two.example\n",
         "the credentials file is invalid at line 2: B_TAKEN_HOSTS takes from a host that an earlier passage takes from",
         "two"},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK_EQ_STR(test, credkit_refusal_fault(&rows[index]), NULL);
    }
}

static void t_a_passage_naming_its_taking_host_again_is_refused(ctest_t *test) {
    CHECK(test, refused_as("A_TAKEN_HOSTS=one.example,one.example\n", "1: A_TAKEN_HOSTS", " names a host twice"));
    CHECK(test, refused_as("A_TAKEN_HOSTS=one.example,two.example,one.example\n", "1: A_TAKEN_HOSTS", " names a host twice"));
    CHECK(test, credkit_why_hides("one.example"));
}

static void t_a_one_host_passage_is_accepted_and_passes_nothing(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("A_TAKEN_HOSTS=one.example\n"), CREDFILE_OK);
    CHECK(test, credkit_passage_is(0, "one.example"));
    CHECK_EQ_U64(test, credfile_passage_at(credkit_file(), 0).count, 1);
}

static void t_chains_and_two_way_passages_are_accepted(ctest_t *test) {
    CHECK_EQ_I64(test, credkit_load("A_TAKEN_HOSTS=one.example,two.example\nB_TAKEN_HOSTS=two.example,one.example\n"),
                 CREDFILE_OK);
    CHECK(test, credkit_passage_is(0, "one.example,two.example") && credkit_passage_is(1, "two.example,one.example"));
    CHECK_EQ_I64(test, credkit_load("A_TAKEN_HOSTS=one.example,two.example\nB_TAKEN_HOSTS=two.example,three.example\n"),
                 CREDFILE_OK);
    CHECK(test, credkit_passage_is(1, "two.example,three.example"));
}

static void t_the_first_refused_line_wins_in_file_order(ctest_t *test) {
    CHECK(test, refused_as("Q_HOSTS=q.example\nA_TAKEN_HOSTS=one.example\nB_TAKEN_HOSTS=one.example\n", "1: Q_HOSTS", unbound));
    CHECK(test, refused_as("A_TAKEN_HOSTS=one.example\nB_TAKEN_HOSTS=one.example\nQ_HOSTS=q.example\n", "2: B_TAKEN_HOSTS",
                           takes_twice));
    CHECK(test, refused_as("A_TAKEN_HOSTS=one.example,two.example\nB_TAKEN_HOSTS=one.example,two.example\n", "2: B_TAKEN_HOSTS",
                           takes_twice));
    CHECK_EQ_I64(test, credkit_load("A_TAKEN_HOSTS=one.example,two.example\nB_TAKEN_HOSTS=three.example,two.example\nA_TAKEN=f\n"),
                 CREDFILE_OK);
    CHECK(test, credkit_hosts_are("A_TAKEN", "one.example,two.example") && credkit_passage_is(0, "three.example,two.example"));
    CHECK(test, refused_as("B_TAKEN_HOSTS=three.example,two.example\nA_TAKEN_HOSTS=one.example,two.example\n",
                           "2: A_TAKEN_HOSTS", passes_twice));
}

static void t_a_passage_obeys_the_host_line_rules(ctest_t *test) {
    CHECK(test, refused_as("A_TAKEN_HOSTS=One.example,two.example\n", "1: A_TAKEN_HOSTS",
                           " names a host that is not 1 to 253 bytes of a-z, 0-9, . and - with no . or - at either end"));
    CHECK(test, refused_as("A_TAKEN_HOSTS=a.example,b.example,c.example,d.example,e.example\n", "1: A_TAKEN_HOSTS",
                           " names more than 4 hosts"));
    CHECK(test, refused_as("A_TAKEN_HOSTS=a.example,,b.example\n", "1: A_TAKEN_HOSTS", " names an empty host"));
    CHECK(test, refused_as("A_TAKEN_HOSTS=a.example\nA_TAKEN_HOSTS=b.example\n", "2: the key A_TAKEN_HOSTS", " is given twice"));
    CHECK_EQ_I64(test, credkit_load("A_TAKEN_HOSTS=a.example,b.example,c.example,d.example\n"), CREDFILE_OK);
    CHECK(test, credkit_passage_is(0, "a.example,b.example,c.example,d.example"));
}

static void t_passages_count_toward_the_48_keys(ctest_t *test) {
    char *room = credkit_room();
    size_t len = credkit_put_keys(room, CREDFILE_KEYS - 1u, "=fake\n");
    memcpy(room + len, "P_TAKEN_HOSTS=a.example,b.example\n", 34);
    CHECK_EQ_I64(test, credkit_load_bytes(room, len + 34u), CREDFILE_OK);
    CHECK(test, credkit_passage_is(0, "a.example,b.example"));
    memcpy(room + len + 34u, "Q_TAKEN_HOSTS=c.example\n", 24);
    CHECK_EQ_I64(test, credkit_load_bytes(room, len + 58u), CREDFILE_E_INVALID);
    CHECK(test, credkit_why_is("the credentials file is invalid at line 49: it has more than 48 keys"));
}

static void t_the_passage_hosts_point_into_the_given_bytes(ctest_t *test) {
    credfile_hosts hosts;
    const char *room = credkit_room();
    CHECK_EQ_I64(test, credkit_load("P_TAKEN_HOSTS=a.example,b.example\n"), CREDFILE_OK);
    hosts = credfile_passage_at(credkit_file(), 0);
    CHECK(test, hosts.host[0].ptr == room + 14 && hosts.host[1].ptr == room + 24);
    CHECK(test, hosts.host[2].ptr == NULL && hosts.host[2].len == 0);
}

static void t_no_passage_without_a_file_or_past_the_end(ctest_t *test) {
    CHECK_EQ_U64(test, credfile_passage_at(NULL, 0).count, 0);
    CHECK_EQ_I64(test, credkit_load("P_TAKEN_HOSTS=a.example,b.example\n"), CREDFILE_OK);
    CHECK_EQ_U64(test, credfile_passage_at(credkit_file(), UINT32_MAX).count, 0);
    credkit_file_to_change()->count = CREDFILE_KEYS + 1u;
    CHECK(test, no_passage());
    credfile_forget(credkit_file_to_change());
    CHECK(test, no_passage());
    CHECK_EQ_I64(test, credkit_load("K=fake\nK_HOSTS=a.example,b.example\n"), CREDFILE_OK);
    CHECK(test, no_passage());
}

CTEST_SUITE("credfile_passage",
            {"a_taken_hosts_line_without_its_secret_is_a_passage", t_a_taken_hosts_line_without_its_secret_is_a_passage},
            {"a_taken_hosts_line_with_its_secret_binds_it_as_before", t_a_taken_hosts_line_with_its_secret_binds_it_as_before},
            {"another_unbound_hosts_line_is_still_refused", t_another_unbound_hosts_line_is_still_refused},
            {"a_host_fed_by_two_passages_refuses_the_file", t_a_host_fed_by_two_passages_refuses_the_file},
            {"a_taking_host_with_two_lines_refuses_the_file", t_a_taking_host_with_two_lines_refuses_the_file},
            {"a_passage_naming_its_taking_host_again_is_refused", t_a_passage_naming_its_taking_host_again_is_refused},
            {"a_one_host_passage_is_accepted_and_passes_nothing", t_a_one_host_passage_is_accepted_and_passes_nothing},
            {"chains_and_two_way_passages_are_accepted", t_chains_and_two_way_passages_are_accepted},
            {"the_first_refused_line_wins_in_file_order", t_the_first_refused_line_wins_in_file_order},
            {"a_passage_obeys_the_host_line_rules", t_a_passage_obeys_the_host_line_rules},
            {"passages_count_toward_the_48_keys", t_passages_count_toward_the_48_keys},
            {"the_passage_hosts_point_into_the_given_bytes", t_the_passage_hosts_point_into_the_given_bytes},
            {"no_passage_without_a_file_or_past_the_end", t_no_passage_without_a_file_or_past_the_end})

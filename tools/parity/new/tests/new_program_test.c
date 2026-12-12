#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "ctest/ctest.h"
#include "tools/parity/new/parity_new_program.h"
#include "tools/parity/new/tests/seedlog.h"

enum { SLOTS = 17, PATH_BYTES = 1024, READ_BYTES = 1 << 20, REPORT_BYTES = 8192, ARGUMENTS = 6, DIRECTORY_MODE = 0700 };

enum {
    CASE_PATH,
    BODY_PATH,
    DIRECTORY,
    TRANSCRIPT,
    EVENT_FILE,
    SEED_LOG,
    FILE_IN_DIRECTORY,
    OLD_DIRECTORY,
    OLD_IN_DIRECTORY,
    FILE_IN_OLD_DIRECTORY,
    CREDENTIALS,
    RECORDED_CASE,
    WALLETS,
    RECORDED_FILE,
    ROUTES,
    PAYEES,
    SALES
};

static char paths[SLOTS][PATH_BYTES];
static char read_room[READ_BYTES];
static size_t read_length;
static char report_room[REPORT_BYTES];
static core_buf_t report;

static const char real_case[] =
    "case real\nat 1760000000\ncall token:caller05 people.add {\"name\":\"Cy Example\"}\n"
    "answer signin keys 200 parity_new_empty_keys.json\nat +61\ncall token:second_key_own_kid people.list {}\n"
    "call token:caller05 people.list {}\n";

static const char recorded_credentials[] =
    "# invented\nACCESS_ISSUER=https://unused.example\nVIVA_MERCHANT_ID=0b7e3c1a-6d2f-4e8a-9c5b-1a2b3c4d5e6f\n"
    "VIVA_MERCHANT_ID_HOSTS=www.vivapayments.com\nVIVA_API_KEY=Fake/ApiKey+Value-0001\n"
    "VIVA_API_KEY_HOSTS=www.vivapayments.com\nVIVA_TILL_TERMINALS=16000001\nVIVA_SALES_FROM=2026-12-12\n"
    "ICASH_KEY=invented-icash-key\n"
    "ICASH_KEY_HOSTS=v5.icash.bg\nICASH_SECRET=invented-icash-secret\nICASH_SECRET_HOSTS=v5.icash.bg\nICASH_USER=41\n"
    "ICASH_USER_HOSTS=v5.icash.bg\nICASH_WAREHOUSE=7\nICASH_WAREHOUSE_HOSTS=v5.icash.bg\n"
    "D1_ACCOUNT=a1b2c3d4e5f60718293a4b5c6d7e8f90\nD1_ACCOUNT_HOSTS=api.cloudflare.com\n"
    "D1_DATABASE=7d0c3f2e-91a4-4b6e-8c5d-2f1e0a9b8c7d\nD1_DATABASE_HOSTS=api.cloudflare.com\n"
    "D1_TOKEN=invented-d1-token\nD1_TOKEN_HOSTS=api.cloudflare.com\n"
    "D1_MANAGE_KEY=5f4e3d2c1b0a99887766554433221100ffeeddccbbaa00112233445566778899\n"
    "D1_MANAGE_KEY_HOSTS=api.cloudflare.com\n";

static const char recorded_case[] =
    "case recorded\nat 1797089100\nanswer viva api.wallets 200 parity_new_wallets.json\ncrash\nticks 30\n";

static const char pass_case[] =
    "case pass\nat 1797089100\nanswer viva api.wallets 200 parity_new_wallets.json\n"
    "answer viva api.bankaccounts 200 parity_new_payees.json\nanswer viva api.transactions 200 parity_new_sales.json\n"
    "crash\nticks 300\n";

static const char empty_sales[] = "{\"Transactions\":[],\"ErrorCode\":0,\"ErrorText\":null,\"Success\":true}";

static void place(int slot, const char *name) {
    const char *directory = getenv("TMPDIR");
    (void)snprintf(paths[slot], PATH_BYTES, "%s/%s", directory == NULL ? "/tmp" : directory, name);
}

static bool write_bytes(const char *path, const void *bytes, size_t length) {
    FILE *stream = fopen(path, "wb");
    bool complete;
    if (stream == NULL) {
        return false;
    }
    complete = fwrite(bytes, 1, length, stream) == length;
    return fclose(stream) == 0 && complete;
}

static bool write_text(const char *path, const char *text) {
    return write_bytes(path, text, strlen(text));
}

static const char *read_text(const char *path) {
    FILE *stream = fopen(path, "rb");
    memset(read_room, 0, sizeof read_room);
    read_length = 0;
    if (stream == NULL) {
        return "";
    }
    read_length = fread(read_room, 1, sizeof read_room - 1u, stream);
    return fclose(stream) == 0 ? read_room : "";
}

static parity_new_exit program(int count, const char *command, int first, int second) {
    char *arguments[ARGUMENTS] = {"parity_new", (char *)(uintptr_t)command, paths[first], paths[second], paths[TRANSCRIPT],
                                  paths[EVENT_FILE]};
    if (!core_buf_init(&report, report_room, sizeof report_room)) {
        return PARITY_NEW_EXIT_USAGE;
    }
    return parity_new_program(count, arguments, &report);
}

static parity_new_exit recorded(void) {
    char *arguments[8] = {"parity_new",          "recorded",           paths[CREDENTIALS],   paths[RECORDED_CASE],
                          paths[EVENT_FILE],     paths[TRANSCRIPT],    paths[RECORDED_FILE], paths[ROUTES]};
    if (!core_buf_init(&report, report_room, sizeof report_room)) return PARITY_NEW_EXIT_USAGE;
    return parity_new_program(8, arguments, &report);
}

static bool prepare_recorded(const char *wallets) {
    place(CREDENTIALS, "parity_new_credentials");
    place(RECORDED_CASE, "parity_new_recorded.txt");
    place(WALLETS, "parity_new_wallets.json");
    place(RECORDED_FILE, "parity_new_recorded.raw");
    place(ROUTES, "parity_new_routes.txt");
    return write_text(paths[CREDENTIALS], recorded_credentials) && write_text(paths[RECORDED_CASE], recorded_case) &&
           write_text(paths[WALLETS], wallets);
}

static bool prepare(void) {
    place(CASE_PATH, "parity_new_case.txt");
    place(BODY_PATH, "parity_new_empty_keys.json");
    place(DIRECTORY, "parity_new_real");
    place(TRANSCRIPT, "parity_new_transcript.txt");
    place(EVENT_FILE, "parity_new_sim.raw");
    place(SEED_LOG, "parity_new_seed.dlog");
    place(FILE_IN_DIRECTORY, "parity_new_real/events.raw");
    place(OLD_DIRECTORY, "parity_new_old");
    place(OLD_IN_DIRECTORY, "parity_new_old/club.dlog");
    place(FILE_IN_OLD_DIRECTORY, "parity_new_old/events.raw");
    (void)remove(paths[FILE_IN_DIRECTORY]);
    (void)remove(paths[FILE_IN_OLD_DIRECTORY]);
    (void)remove(paths[EVENT_FILE]);
    seedlog_people();
    return write_text(paths[CASE_PATH], real_case) && write_text(paths[BODY_PATH], "{\"keys\":[]}") &&
           write_bytes(paths[SEED_LOG], seedlog_bytes().ptr, seedlog_bytes().len);
}

static void t_takes_a_real_directory(ctest_t *test) {
    size_t first_file;
    CHECK(test, prepare());
    CHECK_EQ_I64(test, program(5, "run", CASE_PATH, DIRECTORY), PARITY_NEW_EXIT_OK);
    CHECK(test, strstr(read_text(paths[TRANSCRIPT]), "case real\n1 0 Added.\\nperson 2: Cy Example; no email; active\\n\n2 0 \n3 1 ") ==
                    read_room);
    CHECK(test, strstr(read_text(paths[TRANSCRIPT]), "\n4 0 Active people: 2.\\nperson 1: caller05;") != NULL);
    (void)read_text(paths[FILE_IN_DIRECTORY]);
    first_file = read_length;
    CHECK(test, first_file > 0);
    CHECK_EQ_I64(test, program(5, "run", CASE_PATH, DIRECTORY), PARITY_NEW_EXIT_OK);
    CHECK(test, strstr(read_text(paths[TRANSCRIPT]), "person 3: Cy Example; no email; active") != NULL);
    (void)read_text(paths[FILE_IN_DIRECTORY]);
    CHECK(test, read_length > first_file);
}

static void t_converts_the_old_log_of_a_directory(ctest_t *test) {
    CHECK(test, prepare());
    (void)mkdir(paths[OLD_DIRECTORY], DIRECTORY_MODE);
    CHECK(test, write_bytes(paths[OLD_IN_DIRECTORY], seedlog_bytes().ptr, seedlog_bytes().len));
    CHECK_EQ_I64(test, program(5, "run", CASE_PATH, OLD_DIRECTORY), PARITY_NEW_EXIT_OK);
    CHECK(test, strstr(read_text(paths[TRANSCRIPT]), "1 0 Added.\\nperson 4: Cy Example; no email; active") != NULL);
    (void)read_text(paths[FILE_IN_OLD_DIRECTORY]);
    CHECK(test, read_length > 0);
    CHECK_EQ_I64(test, program(5, "run", CASE_PATH, OLD_DIRECTORY), PARITY_NEW_EXIT_OK);
    CHECK(test, strstr(read_text(paths[TRANSCRIPT]), "1 0 Added.\\nperson 5: Cy Example; no email; active") != NULL);
}

static void t_runs_on_the_simulated_files_and_keeps_the_file(ctest_t *test) {
    CHECK(test, prepare());
    CHECK_EQ_I64(test, program(6, "sim", CASE_PATH, SEED_LOG), PARITY_NEW_EXIT_OK);
    CHECK(test, strstr(read_text(paths[TRANSCRIPT]), "1 0 Added.\\nperson 4: Cy Example; no email; active") != NULL);
    (void)read_text(paths[EVENT_FILE]);
    CHECK(test, read_length > 64);
    CHECK(test, write_bytes(paths[SEED_LOG], seedlog_bytes().ptr, 8));
    CHECK_EQ_I64(test, program(6, "sim", CASE_PATH, SEED_LOG), PARITY_NEW_EXIT_FAIL);
    CHECK_EQ_STR(test, report_room, "the case stopped: the seed log could not be converted\n");
    paths[SEED_LOG][0] = '-';
    paths[SEED_LOG][1] = '\0';
    CHECK_EQ_I64(test, program(6, "sim", CASE_PATH, SEED_LOG), PARITY_NEW_EXIT_OK);
    CHECK(test, strstr(read_text(paths[TRANSCRIPT]), "1 0 Added.\\nperson 2: Cy Example; no email; active") != NULL);
}

static void t_a_bad_command_line_is_refused(ctest_t *test) {
    CHECK(test, prepare());
    CHECK_EQ_I64(test, program(2, "nothing", CASE_PATH, CASE_PATH), PARITY_NEW_EXIT_USAGE);
    CHECK(test, strncmp(report_room, "usage: parity_new run", 21) == 0);
    CHECK_EQ_I64(test, program(4, "run", CASE_PATH, DIRECTORY), PARITY_NEW_EXIT_USAGE);
    CHECK(test, write_text(paths[CASE_PATH], "case broken\n"));
    CHECK_EQ_I64(test, program(5, "run", CASE_PATH, DIRECTORY), PARITY_NEW_EXIT_USAGE);
    CHECK_EQ_STR(test, report_room, "the case has no step\n");
    CHECK(test, write_text(paths[CASE_PATH], "case stop\nat 1750000000\ncall token:nobody people.list {}\n"));
    CHECK_EQ_I64(test, program(5, "run", CASE_PATH, DIRECTORY), PARITY_NEW_EXIT_FAIL);
    CHECK_EQ_STR(test, report_room, "the case stopped: a token name the key fixture does not hold\n");
    CHECK_EQ_STR(test, read_text(paths[TRANSCRIPT]), "case stop\n");
}

static void t_recorded_answers_meet_the_given_credentials(ctest_t *test) {
    CHECK(test, prepare());
    CHECK_EQ_I64(test, program(6, "sim", CASE_PATH, SEED_LOG), PARITY_NEW_EXIT_OK);
    CHECK(test, prepare_recorded("[{\"WalletId\":1,\"MerchantId\":\"0b7e3c1a-6d2f-4e8a-9c5b-1a2b3c4d5e6f\"}]"));
    CHECK_EQ_I64(test, recorded(), PARITY_NEW_EXIT_OK);
    CHECK(test, strstr(report_room, "recorded: answers left 0, ") != NULL);
    CHECK(test, strstr(report_room, ", no answer refused\n") != NULL);
    CHECK(test, strstr(read_text(paths[ROUTES]), " viva api.wallets 200\n") != NULL);
    CHECK(test, strstr(read_room, "/api/wallets") == NULL);
}

static void t_a_recorded_answer_the_driver_refuses_fails(ctest_t *test) {
    CHECK(test, prepare());
    CHECK_EQ_I64(test, program(6, "sim", CASE_PATH, SEED_LOG), PARITY_NEW_EXIT_OK);
    CHECK(test, prepare_recorded("[{\"WalletId\":1,\"Note\":\"Fake/ApiKey+Value-0001\"}]"));
    CHECK_EQ_I64(test, recorded(), PARITY_NEW_EXIT_FAIL);
    CHECK(test, strstr(report_room, "answer refused") != NULL);
    CHECK(test, strstr(report_room, ", an answer was refused\n") != NULL);
    CHECK(test, strstr(report_room, "Fake/ApiKey") == NULL);
}

static void t_without_account_keys_a_whole_pass_asks_no_token(ctest_t *test) {
    CHECK(test, prepare());
    CHECK_EQ_I64(test, program(6, "sim", CASE_PATH, SEED_LOG), PARITY_NEW_EXIT_OK);
    CHECK(test, prepare_recorded("[]"));
    place(PAYEES, "parity_new_payees.json");
    place(SALES, "parity_new_sales.json");
    CHECK(test, write_text(paths[RECORDED_CASE], pass_case) && write_text(paths[PAYEES], "[]"));
    CHECK(test, write_text(paths[SALES], empty_sales));
    CHECK_EQ_I64(test, recorded(), PARITY_NEW_EXIT_OK);
    CHECK(test, strstr(report_room, "recorded: answers left 0, ") != NULL);
    CHECK(test, strstr(report_room, "accounts.vivapayments.com") == NULL);
    CHECK(test, strstr(read_text(paths[ROUTES]), " viva api.transactions 200\n") != NULL);
    CHECK(test, strstr(read_room, "token") == NULL);
}

static void t_recorded_needs_a_readable_credentials_file(ctest_t *test) {
    CHECK(test, prepare());
    CHECK(test, prepare_recorded("[]"));
    CHECK(test, write_text(paths[CREDENTIALS], ""));
    CHECK_EQ_I64(test, recorded(), PARITY_NEW_EXIT_USAGE);
    CHECK(test, strncmp(report_room, "cannot read the credentials file ", 33) == 0);
}

CTEST_SUITE("new_program",
            {"takes_a_real_directory", t_takes_a_real_directory},
            {"converts_the_old_log_of_a_directory", t_converts_the_old_log_of_a_directory},
            {"runs_on_the_simulated_files_and_keeps_the_file", t_runs_on_the_simulated_files_and_keeps_the_file},
            {"a_bad_command_line_is_refused", t_a_bad_command_line_is_refused},
            {"recorded_answers_meet_the_given_credentials", t_recorded_answers_meet_the_given_credentials},
            {"a_recorded_answer_the_driver_refuses_fails", t_a_recorded_answer_the_driver_refuses_fails},
            {"recorded_needs_a_readable_credentials_file", t_recorded_needs_a_readable_credentials_file},
            {"without_account_keys_a_whole_pass_asks_no_token", t_without_account_keys_a_whole_pass_asks_no_token})

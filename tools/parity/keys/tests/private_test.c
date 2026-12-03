#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/keys/clock.h"
#include "tools/parity/keys/config.h"
#include "tools/parity/keys/emails.h"
#include "tools/parity/keys/jwks.h"
#include "tools/parity/keys/other_jwks.h"
#include "tools/parity/keys/readme.h"
#include "tools/parity/keys/tests/keyfx.h"
#include "tools/parity/keys/tokens.h"

enum { KEPT_FILES = 7, KEPT_JWKS = 3, KEPT_OTHER_JWKS = 4, KEPT_TOKENS = 6 };

static void kept_files(core_str_t *files) {
    files[0] = keyfx_file(parity_clock, parity_clock_len);
    files[1] = keyfx_file(parity_config, parity_config_len);
    files[2] = keyfx_file(parity_emails, parity_emails_len);
    files[KEPT_JWKS] = keyfx_file(parity_jwks, parity_jwks_len);
    files[KEPT_OTHER_JWKS] = keyfx_file(parity_other_jwks, parity_other_jwks_len);
    files[5] = keyfx_file(parity_readme, parity_readme_len);
    files[KEPT_TOKENS] = keyfx_file(parity_tokens, parity_tokens_len);
}

static bool holds_text(core_str_t file, const char *needle) {
    return core_str_find(file, core_str_from_cstr(needle)) != CORE_NPOS;
}

static void t_no_private_key_is_kept(ctest_t *test) {
    static const char *const markers[] = {"-----BEGIN", "PRIVATE KEY", "\"d\":", "\"dp\":", "\"dq\":", "\"qi\":", "\"p\":",
                                          "\"q\":"};
    core_str_t files[KEPT_FILES];
    kept_files(files);
    for (size_t index = 0; index < KEPT_FILES; index++) {
        CHECK(test, files[index].len > 0u);
        for (size_t marker = 0; marker < sizeof markers / sizeof markers[0]; marker++) {
            CHECK(test, !holds_text(files[index], markers[marker]));
        }
    }
}

static void t_the_public_documents_are_the_only_key_material(ctest_t *test) {
    core_str_t files[KEPT_FILES];
    kept_files(files);
    CHECK(test, holds_text(files[KEPT_JWKS], "\"n\":"));
    CHECK(test, holds_text(files[KEPT_OTHER_JWKS], "\"n\":"));
    CHECK(test, !holds_text(files[KEPT_TOKENS], "\"n\":"));
}

CTEST_SUITE("keys_private", {"no_private_key_is_kept", t_no_private_key_is_kept},
            {"the_public_documents_are_the_only_key_material", t_the_public_documents_are_the_only_key_material})

#ifndef KEYSET_FIXTURE_H
#define KEYSET_FIXTURE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/keyset/keyset.h"

enum { KSFX_SEEDS = 10 };

core_str_t ksfx_modulus_2048(void);
core_str_t ksfx_modulus_2048_other(void);
core_str_t ksfx_modulus_3072(void);
core_str_t ksfx_modulus_4096(void);

void ksfx_put_b64(core_buf_t *doc, core_str_t raw);
size_t ksfx_b64_len(size_t raw_len);
void ksfx_put_key(core_buf_t *doc, const char *kid, core_str_t modulus, const char *rest);
void ksfx_put_rsa_key(core_buf_t *doc, const char *kid, core_str_t modulus);
void ksfx_put(core_buf_t *doc, const char *text);
core_buf_t *ksfx_doc(void);
core_str_t ksfx_text(void);
keyset_doc_rc_t ksfx_parse(core_str_t body, keyset_store_t *store, keyset_doc_stats_t *stats);
keyset_doc_rc_t ksfx_parse_text(const char *text, keyset_store_t *store, keyset_doc_stats_t *stats);
core_str_t ksfx_one_key_doc(const char *kid, core_str_t modulus, const char *rest);
core_str_t ksfx_example(void);

core_str_t ksfx_seed(size_t which, keyset_doc_rc_t *expected);

void ksfx_fuzz_prepare(void);
core_str_t ksfx_fuzz_document(const uint8_t *data, size_t size);
bool ksfx_fuzz_unedited_seed(const uint8_t *data, size_t size, keyset_doc_rc_t *expected);
#endif

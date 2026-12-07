#ifndef LIB_MOD_SIGNIN_FETCH_TESTS_SIGNIN_FETCH_DOC_H
#define LIB_MOD_SIGNIN_FETCH_TESTS_SIGNIN_FETCH_DOC_H

#include <stdbool.h>
#include <stdint.h>

enum { SIGNIN_FETCH_DOC_MAX = 70000, SIGNIN_FETCH_DOC_MODULUS = 256 };

typedef struct signin_fetch_doc {
    char text[SIGNIN_FETCH_DOC_MAX];
    uint32_t bytes;
    bool overflow;
    uint8_t reserved[3];
} signin_fetch_doc;

void signin_fetch_doc_begin(signin_fetch_doc *doc);
void signin_fetch_doc_put(signin_fetch_doc *doc, const char *text);
void signin_fetch_doc_key(signin_fetch_doc *doc, const char *kid, uint32_t seed);
void signin_fetch_doc_end(signin_fetch_doc *doc);
void signin_fetch_doc_of(signin_fetch_doc *doc, const char *const *kids, uint32_t count);
void signin_fetch_doc_padded(signin_fetch_doc *doc, uint32_t bytes);
void signin_fetch_doc_modulus(uint32_t seed, uint8_t *modulus);

#endif

#ifndef CTEST_H
#define CTEST_H

#include <stddef.h>
#include <stdint.h>

typedef struct ctest ctest_t;
typedef void (*ctest_fn)(ctest_t *t);
typedef struct {
    const char *name;
    ctest_fn fn;
} ctest_case_t;

void ctest_check(ctest_t *t, int ok, const char *file, int line, const char *expr);
void ctest_check_u64(ctest_t *t, uint64_t a, uint64_t b, const char *file, int line, const char *ea, const char *eb);
void ctest_check_i64(ctest_t *t, int64_t a, int64_t b, const char *file, int line, const char *ea, const char *eb);
void ctest_check_str(ctest_t *t, const char *a, const char *b, const char *file, int line, const char *ea,
                     const char *eb);
int ctest_run(int argc, char **argv, const char *suite, const ctest_case_t *cases, size_t n);

#define CHECK(t, cond) ctest_check((t), (cond) ? 1 : 0, __FILE__, __LINE__, #cond)
#define CHECK_EQ_I64(t, a, b) \
    ctest_check_i64((t), (int64_t)(a), (int64_t)(b), __FILE__, __LINE__, #a, #b)
#define CHECK_EQ_STR(t, a, b) ctest_check_str((t), (a), (b), __FILE__, __LINE__, #a, #b)
#define CHECK_EQ_U64(t, a, b) \
    ctest_check_u64((t), (uint64_t)(a), (uint64_t)(b), __FILE__, __LINE__, #a, #b)

#define CTEST_SUITE(suite_name, ...)                                                        \
    int main(int argc, char **argv) {                                                       \
        static const ctest_case_t ctest_cases_[] = {__VA_ARGS__};                           \
        return ctest_run(argc, argv, (suite_name), ctest_cases_,                            \
                         sizeof ctest_cases_ / sizeof ctest_cases_[0]);                     \
    }

#endif

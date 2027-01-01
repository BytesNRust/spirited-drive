/* Minimal test harness: no dependencies, works on every target. */
#ifndef TNFS_TEST_H
#define TNFS_TEST_H

#include <stdio.h>
#include <string.h>

/* a test split into several files includes this in each: one may not use all three */
#ifdef __GNUC__
#define TEST_MAY_BE_UNUSED __attribute__((unused))
#else
#define TEST_MAY_BE_UNUSED
#endif
static int test_failures TEST_MAY_BE_UNUSED;
static int test_checks TEST_MAY_BE_UNUSED;
/* the first failing check, file:line and its text, for TEST_REPORT_GATE (a test that is sure its checks carry no CD data) */
static char test_first_failure[200] TEST_MAY_BE_UNUSED;

#define TEST_NOTE_FAILURE(...) do { \
    if (test_first_failure[0] == '\0') snprintf(test_first_failure, sizeof test_first_failure, __VA_ARGS__); \
} while (0)

#define CHECK(cond) do { \
    test_checks++; \
    if (!(cond)) { \
        test_failures++; \
        fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
        TEST_NOTE_FAILURE("%s:%d: CHECK failed: %s", __FILE__, __LINE__, #cond); \
    } \
} while (0)

#define CHECK_EQ_INT(actual, expected) do { \
    long long a_ = (long long)(actual), e_ = (long long)(expected); \
    test_checks++; \
    if (a_ != e_) { \
        test_failures++; \
        fprintf(stderr, "%s:%d: %s == %lld, expected %lld\n", __FILE__, __LINE__, #actual, a_, e_); \
        TEST_NOTE_FAILURE("%s:%d: %s == %lld, expected %lld", __FILE__, __LINE__, #actual, a_, e_); \
    } \
} while (0)

#define CHECK_MEM(actual, expected, len) CHECK(memcmp((actual), (expected), (len)) == 0)

#define TEST_REPORT() ( \
    fprintf(stderr, "%d checks, %d failures\n", test_checks, test_failures), \
    test_failures == 0 ? 0 : 1)

/* TEST_REPORT, and a failed run also prints its first failing check in a GATE-LOG line (tools/ci_gate_notes.sh puts it in the Gate's public log) */
#define TEST_REPORT_GATE(name) ( \
    test_failures == 0 ? 0 : (printf("GATE-LOG: %s: %s\n", (name), test_first_failure), fflush(stdout), 0), \
    TEST_REPORT())

#endif

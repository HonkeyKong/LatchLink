// Minimal assertions for the host-side tests.
#pragma once

#include <inttypes.h>
#include <stdio.h>

static int check_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #cond);        \
            check_failures++;                                                \
        }                                                                    \
    } while (0)

#define CHECK_EQ(actual, expected)                                           \
    do {                                                                     \
        int64_t a_ = (int64_t)(actual), e_ = (int64_t)(expected);            \
        if (a_ != e_) {                                                      \
            printf("%s:%d: %s = %" PRId64 " (0x%" PRIx64 "), expected %"     \
                   PRId64 " (0x%" PRIx64 ")\n",                              \
                   __FILE__, __LINE__, #actual, a_, a_, e_, e_);             \
            check_failures++;                                                \
        }                                                                    \
    } while (0)

#define CHECK_RESULT() (check_failures == 0 ? 0 : 1)

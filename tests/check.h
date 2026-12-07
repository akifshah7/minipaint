#pragma once

#include <cstdio>

// Each test program counts failed checks and returns check_result() from main.
inline int check_failures = 0;

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition); \
            ++check_failures;                                                            \
        }                                                                                \
    } while (false)

inline int check_result() {
    if (check_failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", check_failures);
        return 1;
    }
    return 0;
}

#pragma once
#include <cmath>
#include <cstdio>

// Minimal test helpers: each test program returns the number of failures.
inline int failures = 0;

inline void check(bool ok, const char* what) {
    if (ok) return;
    ++failures;
    std::printf("FAIL %s\n", what);
}

inline void near(double got, double want, double tolerance, const char* what) {
    if (std::abs(got - want) <= tolerance) return;
    ++failures;
    std::printf("FAIL %s: got %.10g, want %.10g +- %.2g\n", what, got, want, tolerance);
}

// Tiny test helper (no external test library needed).
#pragma once
#include <math.h>
#include <stdio.h>
#include <string.h>

static int g_checks = 0, g_failed = 0;
#define CHECK(cond)                                                              \
  do {                                                                           \
    g_checks++;                                                                  \
    if (!(cond)) { g_failed++; printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
  } while (0)
#define CHECK_NEAR(a, b, tol)                                                    \
  do {                                                                           \
    g_checks++;                                                                  \
    if (fabs((double)(a) - (double)(b)) > (tol)) {                               \
      g_failed++;                                                                \
      printf("  FAIL %s:%d  %s ~= %s  (%f vs %f)\n", __FILE__, __LINE__, #a, #b, (double)(a), (double)(b)); \
    }                                                                            \
  } while (0)
#define RUN(fn)                                                                  \
  do { int before = g_failed; fn(); printf("[%s] %s\n", g_failed == before ? " ok " : "FAIL", #fn); } while (0)
#define TEST_SUMMARY()                                                           \
  (printf("\n%d checks, %d failed\n", g_checks, g_failed), g_failed == 0 ? 0 : 1)

/*
 * Environment-dependent cc9 allocation ceiling test.
 *
 * /env/GECKO9_MAX_MEM is read once per process on the first allocation, so the
 * native runner invokes this binary in a fresh process for each environment
 * value. Modes:
 *   limit <expected-bytes>  verify cc9_mem_limit_bytes()
 *   ceiling                  verify exact OOM boundary under GECKO9_MAX_MEM=4M
 *   thread_fail              verify pthread_create stack allocation OOM under 1M
 */
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

unsigned long long cc9_mem_active_bytes(void);
unsigned long long cc9_mem_limit_bytes(void);

static int checks;
static int failures;

#define CHECK(cond, ...)                                                     \
  do {                                                                       \
    checks++;                                                                \
    if (!(cond)) {                                                           \
      failures++;                                                            \
      printf("FAIL %s:%d: ", __FILE__, __LINE__);                            \
      printf(__VA_ARGS__);                                                   \
      printf("\n");                                                          \
    }                                                                        \
  } while (0)

static int parse_u64(const char *s, unsigned long long *out) {
  if (!s || !*s) return 0;
  unsigned long long v = 0;
  while (*s) {
    if (*s < '0' || *s > '9') return 0;
    unsigned d = (unsigned)(*s - '0');
    if (v > (~0ULL - d) / 10) return 0;
    v = v * 10 + d;
    s++;
  }
  *out = v;
  return 1;
}

static void mode_ceiling(void) {
  const size_t M = 1024u * 1024u;
  unsigned long long base = cc9_mem_active_bytes();
  CHECK(cc9_mem_limit_bytes() == 4ULL * M, "limit=%llu expected 4MiB",
        cc9_mem_limit_bytes());
  /* stdio/runtime setup charges a small nonzero baseline before main(). */
  CHECK(base > 0 && base < 64 * 1024,
        "initial active bytes %llu expected small nonzero baseline", base);

  unsigned char *a = malloc(2 * M);
  CHECK(a != NULL, "malloc(2MiB) failed under 4MiB ceiling");
  if (a) {
    a[0] = 1;
    a[2 * M - 1] = 2;
    CHECK(cc9_mem_active_bytes() == base + 2 * M + 16,
          "2MiB charge=%llu expected=%llu", cc9_mem_active_bytes() - base,
          2ULL * M + 16);
  } else {
    return;
  }

  unsigned char *b = malloc(M);
  CHECK(b != NULL, "malloc(1MiB) failed under 4MiB ceiling");
  if (b) {
    b[0] = 3;
    b[M - 1] = 4;
    CHECK(cc9_mem_active_bytes() == base + 3 * M + 32,
          "2+1MiB charge=%llu", cc9_mem_active_bytes() - base);
  }

  errno = 0;
  void *fail = malloc(M);
  CHECK(fail == NULL && errno == ENOMEM,
        "malloc(1MiB) should exceed ceiling: %p errno=%d", fail, errno);
  CHECK(cc9_mem_active_bytes() == base + 3 * M + 32,
        "failed malloc changed charge");

  /* Header-size boundary: a 4MiB-class request needs 4MiB + 16 > ceiling. */
  errno = 0;
  CHECK(malloc(4 * M - 16) == NULL && errno == ENOMEM,
        "4MiB-16 boundary request not ENOMEM");

  /* posix_memalign failure path preserves out and errno. */
  void *out = (void *)(uintptr_t)0x7777;
  errno = 456;
  int rc = posix_memalign(&out, 1024, M);
  CHECK(rc == ENOMEM && out == (void *)(uintptr_t)0x7777 && errno == 456,
        "posix_memalign OOM contract rc=%d out=%p errno=%d", rc, out, errno);

  /* Failed realloc of b to 2MiB must leave b intact and charge unchanged. */
  errno = 0;
  unsigned char *grow = realloc(b, 2 * M);
  CHECK(grow == NULL && errno == ENOMEM, "realloc grow under ceiling succeeded");
  CHECK(b[0] == 3 && b[M - 1] == 4, "failed realloc clobbered old block");
  CHECK(cc9_mem_active_bytes() == base + 3 * M + 32,
        "failed realloc changed charge");

  /* Free b then allocate a smaller 1MiB block: should reuse capacity and
     return exactly to the accounted size. */
  free(b);
  CHECK(cc9_mem_active_bytes() == base + 2 * M + 16,
        "free 1MiB charge=%llu", cc9_mem_active_bytes() - base);
  unsigned char *c = malloc(M);
  CHECK(c != NULL, "malloc(1MiB) after free failed");
  if (c) {
    c[0] = 5;
    c[M - 1] = 6;
    CHECK(cc9_mem_active_bytes() == base + 3 * M + 32,
          "reallocated 1MiB charge=%llu", cc9_mem_active_bytes() - base);
    free(c);
  }
  free(a);
  CHECK(cc9_mem_active_bytes() == base, "ceiling test leak=%llu",
        cc9_mem_active_bytes() - base);
}

static void *thread_main(void *p) {
  (void)p;
  return (void *)(uintptr_t)0x1234;
}

static void mode_thread_fail(void) {
  unsigned long long base = cc9_mem_active_bytes();
  CHECK(cc9_mem_limit_bytes() == 1024ULL * 1024ULL, "limit=%llu expected 1MiB",
        cc9_mem_limit_bytes());
  pthread_t th;
  int rc = pthread_create(&th, NULL, thread_main, NULL);
  CHECK(rc == 11, "pthread_create under 1MiB ceiling rc=%d expected EAGAIN 11",
        rc);
  CHECK(cc9_mem_active_bytes() == base,
        "failed pthread_create leaked charge delta=%llu",
        cc9_mem_active_bytes() - base);

  unsigned char *p = malloc(128 * 1024);
  CHECK(p != NULL, "small allocation after failed thread create failed");
  if (p) {
    p[0] = 7;
    p[128 * 1024 - 1] = 8;
    free(p);
  }
  CHECK(cc9_mem_active_bytes() == base, "thread_fail final leak");
}

int main(int argc, char **argv) {
  setvbuf(stdout, NULL, _IONBF, 0);
  printf("MEM_LIMIT_TEST_BEGIN mode=%s\n", argc > 1 ? argv[1] : "(none)");
  if (argc < 2) {
    printf("usage: test_mem_limit limit <bytes> | ceiling | thread_fail\n");
    return 2;
  }
  if (strcmp(argv[1], "limit") == 0) {
    unsigned long long expected = 0;
    if (argc < 3 || !parse_u64(argv[2], &expected)) {
      printf("bad expected bytes\n");
      return 2;
    }
    unsigned long long got = cc9_mem_limit_bytes();
    CHECK(got == expected, "limit=%llu expected=%llu", got, expected);
  } else if (strcmp(argv[1], "ceiling") == 0) {
    mode_ceiling();
  } else if (strcmp(argv[1], "thread_fail") == 0) {
    mode_thread_fail();
  } else {
    printf("unknown mode %s\n", argv[1]);
    return 2;
  }
  printf("MEM_LIMIT_TEST checks=%d failures=%d active=%llu\n", checks, failures,
         cc9_mem_active_bytes());
  if (failures == 0) printf("MEM_LIMIT_TEST_PASS\n");
  else printf("MEM_LIMIT_TEST_FAIL\n");
  return failures == 0 ? 0 : 1;
}

/*
 * Native cc9 allocator accounting and thread-lifetime test.
 *
 * Build with js/cc9-clang against rust/cc9/build/cc9 and run on 9front.
 * Checks exact allocator block-byte accounting through cc9mem.h, all public
 * allocation entry points, realloc growth/shrink/failure behavior, mmap/munmap,
 * overflow boundaries, concurrent alloc/free, and thread-exit cache/TSD cleanup.
 */
#include <errno.h>
#include <malloc.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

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

static size_t predicted_block(size_t n) {
  if (n == 0) n = 1;
  if (n <= 2048) {
    size_t c = ((n + 15) >> 4) - 1;
    return (c + 2) * 16;
  }
  int k = 64 - __builtin_clzll((unsigned long long)(n - 1));
  if (k >= 48) {
    size_t nunits = (n + 15) / 16 + 1;
    return nunits * 16;
  }
  return ((size_t)1 << k) + 16;
}

static void fill_pattern(unsigned char *p, size_t n, unsigned seed) {
  for (size_t i = 0; i < n; i++) p[i] = (unsigned char)(seed + i * 17);
}

static int check_pattern(const unsigned char *p, size_t n, unsigned seed) {
  for (size_t i = 0; i < n; i++)
    if (p[i] != (unsigned char)(seed + i * 17)) return 0;
  return 1;
}

static void test_accounting_classes(void) {
  unsigned long long base = cc9_mem_active_bytes();
  static const size_t reqs[] = {0, 1, 16, 17, 32, 33, 49, 64, 2048, 2049, 4096, 4097};
  printf("accounting: baseline=%llu\n", base);
  for (size_t i = 0; i < sizeof(reqs) / sizeof(reqs[0]); i++) {
    size_t n = reqs[i];
    void *p = malloc(n);
    size_t expect = predicted_block(n);
    CHECK(p != NULL, "malloc(%lu) returned NULL", (unsigned long)n);
    if (!p) continue;
    CHECK(((uintptr_t)p & 15) == 0, "malloc(%lu) not 16-byte aligned",
          (unsigned long)n);
    CHECK(cc9_mem_active_bytes() == base + expect,
          "malloc(%lu) delta=%llu expected=%llu", (unsigned long)n,
          cc9_mem_active_bytes() - base, (unsigned long long)expect);
    if (n) {
      memset(p, 0xA5, n);
      CHECK(((unsigned char *)p)[0] == 0xA5 &&
                ((unsigned char *)p)[n - 1] == 0xA5,
            "malloc(%lu) not writable", (unsigned long)n);
    }
    free(p);
    CHECK(cc9_mem_active_bytes() == base, "free after malloc(%lu) leak delta=%llu",
          (unsigned long)n, cc9_mem_active_bytes() - base);
  }

  /* malloc(0) yields distinct live blocks with the smallest class. */
  void *z1 = malloc(0);
  void *z2 = malloc(0);
  CHECK(z1 && z2 && z1 != z2, "malloc(0) blocks not distinct");
  CHECK(cc9_mem_active_bytes() == base + 2 * predicted_block(0),
        "malloc(0)x2 accounting mismatch");
  free(z1);
  free(z2);
  CHECK(cc9_mem_active_bytes() == base, "malloc(0) free leak");
}

static void test_calloc_and_overflow(void) {
  unsigned long long base = cc9_mem_active_bytes();
  errno = 0;
  unsigned char *p = calloc(10, 16);
  CHECK(p != NULL, "calloc(10,16) failed");
  CHECK(cc9_mem_active_bytes() == base + predicted_block(160),
        "calloc delta mismatch");
  if (p) {
    for (int i = 0; i < 160; i++) {
      if (p[i] != 0) {
        CHECK(0, "calloc byte %d not zero", i);
        break;
      }
    }
  }
  free(p);
  CHECK(cc9_mem_active_bytes() == base, "calloc free leak");

  errno = 0;
  CHECK(calloc(SIZE_MAX, 2) == NULL && errno == ENOMEM,
        "calloc(SIZE_MAX,2) not ENOMEM");
  errno = 0;
  CHECK(calloc((size_t)1 << 63, 2) == NULL && errno == ENOMEM,
        "calloc(1<<63,2) not ENOMEM");
  errno = 0;
  CHECK(malloc(SIZE_MAX) == NULL && errno == ENOMEM,
        "malloc(SIZE_MAX) not ENOMEM");
  errno = 0;
  CHECK(malloc(SIZE_MAX - 31) == NULL && errno == ENOMEM,
        "malloc(SIZE_MAX-31) not ENOMEM");
  errno = 0;
  CHECK(calloc(SIZE_MAX, SIZE_MAX) == NULL && errno == ENOMEM,
        "calloc(SIZE_MAX,SIZE_MAX) not ENOMEM");
  CHECK(cc9_mem_active_bytes() == base, "overflow failures changed accounting");
}

static void test_aligned(void) {
  unsigned long long base = cc9_mem_active_bytes();
  errno = 0;
  CHECK(aligned_alloc(0, 64) == NULL && errno == EINVAL,
        "aligned_alloc(0) not EINVAL");
  errno = 0;
  CHECK(aligned_alloc(3, 64) == NULL && errno == EINVAL,
        "aligned_alloc(3) not EINVAL");
  errno = 0;
  CHECK(aligned_alloc(24, 64) == NULL && errno == EINVAL,
        "aligned_alloc(24) not EINVAL");
  CHECK(cc9_mem_active_bytes() == base, "invalid aligned_alloc charged memory");

  void *p = aligned_alloc(64, 100);
  CHECK(p != NULL && ((uintptr_t)p & 63) == 0,
        "aligned_alloc(64,100) alignment");
  unsigned long long used = cc9_mem_active_bytes() - base;
  CHECK(p != NULL && used == predicted_block(100 + 64 + 16),
        "aligned_alloc(64,100) delta=%llu expected=%llu", used,
        (unsigned long long)predicted_block(100 + 64 + 16));
  if (p) {
    memset(p, 0x5A, 100);
    CHECK(((unsigned char *)p)[0] == 0x5A &&
              ((unsigned char *)p)[99] == 0x5A,
          "aligned_alloc payload not writable");
  }
  free(p);
  CHECK(cc9_mem_active_bytes() == base, "aligned_alloc free leak");

  errno = 0;
  CHECK(aligned_alloc(1024, SIZE_MAX - 10) == NULL && errno == ENOMEM,
        "aligned_alloc overflow not ENOMEM");
  errno = 0;
  CHECK(aligned_alloc(1024, SIZE_MAX - 1024) == NULL && errno == ENOMEM,
        "aligned_alloc total overflow not ENOMEM");
  errno = 0;
  CHECK(aligned_alloc(4096, SIZE_MAX) == NULL && errno == ENOMEM,
        "aligned_alloc(SIZE_MAX) not ENOMEM");
  CHECK(cc9_mem_active_bytes() == base, "aligned overflow changed accounting");

  /* posix_memalign validation, untouched out pointer, errno preservation. */
  void *out = (void *)(uintptr_t)0x1234;
  errno = 777;
  CHECK(posix_memalign(&out, 0, 64) == EINVAL && out == (void *)(uintptr_t)0x1234 &&
            errno == 777,
        "posix_memalign alignment 0 contract");
  CHECK(posix_memalign(&out, 4, 64) == EINVAL && out == (void *)(uintptr_t)0x1234,
        "posix_memalign alignment 4 contract");
  CHECK(posix_memalign(&out, 24, 64) == EINVAL && out == (void *)(uintptr_t)0x1234,
        "posix_memalign alignment 24 contract");
  CHECK(posix_memalign(NULL, 64, 64) == EINVAL, "posix_memalign NULL out");
  CHECK(posix_memalign(&out, 64, SIZE_MAX - 10) == ENOMEM &&
            out == (void *)(uintptr_t)0x1234 && errno == 777,
        "posix_memalign ENOMEM contract out=%p errno=%d", out, errno);

  errno = 888;
  int rc = posix_memalign(&out, 1024, 4096);
  CHECK(rc == 0 && out != NULL && ((uintptr_t)out & 1023) == 0,
        "posix_memalign(1024,4096) rc=%d out=%p", rc, out);
  CHECK(errno == 888, "posix_memalign success changed errno=%d", errno);
  CHECK(cc9_mem_active_bytes() == base + predicted_block(4096 + 1024 + 16),
        "posix_memalign delta mismatch");
  free(out);
  CHECK(cc9_mem_active_bytes() == base, "posix_memalign free leak");
}

static void test_realloc(void) {
  unsigned long long base = cc9_mem_active_bytes();

  unsigned char *p = malloc(16);
  CHECK(p != NULL, "realloc test malloc failed");
  if (!p) return;
  fill_pattern(p, 16, 3);
  CHECK(cc9_mem_active_bytes() == base + 32, "initial malloc(16) delta");

  /* Fits the existing usable capacity: same pointer and no accounting change. */
  unsigned char *same = realloc(p, 8);
  CHECK(same == p, "realloc shrink to 8 moved pointer");
  CHECK(cc9_mem_active_bytes() == base + 32, "realloc same-cap accounting changed");
  CHECK(check_pattern(p, 8, 3), "realloc same-cap clobbered bytes");

  /* Grow within the small classes. */
  unsigned char *q = realloc(p, 32);
  CHECK(q != NULL, "realloc grow to 32 failed");
  if (!q) return;
  p = q;
  CHECK(check_pattern(p, 16, 3), "realloc grow 32 lost prefix");
  fill_pattern(p, 32, 4);
  CHECK(cc9_mem_active_bytes() == base + predicted_block(32),
        "realloc grow 32 accounting delta=%llu", cc9_mem_active_bytes() - base);

  q = realloc(p, 100);
  CHECK(q != NULL, "realloc grow to 100 failed");
  if (!q) return;
  p = q;
  CHECK(check_pattern(p, 32, 4), "realloc grow 100 lost prefix");
  fill_pattern(p, 100, 5);
  CHECK(cc9_mem_active_bytes() == base + predicted_block(100),
        "realloc grow 100 accounting");

  /* Shrink request that stays within capacity returns same block unchanged. */
  same = realloc(p, 64);
  CHECK(same == p, "realloc 100->64 moved pointer");
  CHECK(cc9_mem_active_bytes() == base + predicted_block(100),
        "realloc 100->64 changed accounting");
  CHECK(check_pattern(p, 64, 5), "realloc 100->64 clobbered bytes");

  /* Grow past capacity into next class. */
  q = realloc(p, 120);
  CHECK(q != NULL, "realloc grow to 120 failed");
  if (!q) return;
  p = q;
  CHECK(check_pattern(p, 100, 5), "realloc grow 120 lost prefix");
  fill_pattern(p, 120, 6);
  CHECK(cc9_mem_active_bytes() == base + predicted_block(120),
        "realloc grow 120 accounting");

  /* realloc(p, 0) frees. */
  CHECK(realloc(p, 0) == NULL, "realloc(p,0) non-NULL");
  CHECK(cc9_mem_active_bytes() == base, "realloc(p,0) leak delta=%llu",
        cc9_mem_active_bytes() - base);

  /* Overflow boundary on realloc leaves old block intact. */
  unsigned char *ov = malloc(24);
  CHECK(ov != NULL, "realloc overflow setup failed");
  if (ov) {
    fill_pattern(ov, 24, 9);
    errno = 0;
    unsigned char *bad = realloc(ov, SIZE_MAX);
    CHECK(bad == NULL && errno == ENOMEM, "realloc(SIZE_MAX) not ENOMEM");
    CHECK(cc9_mem_active_bytes() == base + predicted_block(24),
          "realloc(SIZE_MAX) changed accounting");
    CHECK(check_pattern(ov, 24, 9), "realloc(SIZE_MAX) clobbered old block");
    free(ov);
  }

  /* Exercise the shrink-accounting branch using an over-allocated aligned
     block whose usable payload is smaller than its accounting class. */
  unsigned char *a = NULL;
  for (int tries = 0; tries < 64; tries++) {
    a = aligned_alloc(1024, 1);
    if (!a) break;
    size_t used = (size_t)(cc9_mem_active_bytes() - base);
    size_t usable = malloc_usable_size(a);
    if (predicted_block(usable + 1) < used) break;
    free(a);
    a = NULL;
  }
  CHECK(a != NULL, "could not construct over-allocated aligned block");
  if (a) {
    size_t oldused = (size_t)(cc9_mem_active_bytes() - base);
    size_t usable = malloc_usable_size(a);
    size_t req = usable + 1;
    size_t expect = predicted_block(req);
    CHECK(expect < oldused, "aligned shrink setup not smaller (%lu >= %lu)",
          (unsigned long)expect, (unsigned long)oldused);
    a[0] = 0xCC;
    unsigned char *s = realloc(a, req);
    CHECK(s != NULL, "shrink-accounting realloc failed");
    if (s) {
      CHECK(s[0] == 0xCC, "shrink-accounting realloc lost byte");
      CHECK(cc9_mem_active_bytes() - base == expect,
            "shrink-accounting delta=%llu expected=%llu",
            cc9_mem_active_bytes() - base, (unsigned long long)expect);
      free(s);
    }
  }
  CHECK(cc9_mem_active_bytes() == base, "realloc section leak delta=%llu",
        cc9_mem_active_bytes() - base);

  /* Failure under a finite process ceiling leaves the old block intact. Ask
     for exactly the ceiling: the allocator's rounded block is always larger
     than the request, so growth must be rejected by the ceiling check. */
  unsigned long long limit = cc9_mem_limit_bytes();
  if (limit != ~0ULL && limit >= 64ULL * 1024 * 1024 &&
      limit <= (unsigned long long)(SIZE_MAX / 2)) {
    unsigned char *r = malloc(8 * 1024 * 1024);
    CHECK(r != NULL, "large realloc source failed");
    if (r) {
      size_t n = 8 * 1024 * 1024;
      size_t target = (size_t)limit;
      r[0] = 0x5A;
      r[63] = 0x5B;
      r[n - 1] = 0x5C;
      size_t before = (size_t)(cc9_mem_active_bytes() - base);
      errno = 0;
      unsigned char *grow = realloc(r, target);
      CHECK(grow == NULL && errno == ENOMEM,
            "ceiling realloc unexpectedly succeeded/failed wrong errno=%d",
            errno);
      CHECK(cc9_mem_active_bytes() - base == before,
            "failed large realloc changed accounting");
      CHECK(r[0] == 0x5A && r[63] == 0x5B && r[n - 1] == 0x5C,
            "failed large realloc clobbered old block");
      free(r);
    }
  }
  CHECK(cc9_mem_active_bytes() == base, "large realloc leak delta=%llu",
        cc9_mem_active_bytes() - base);
}

static void test_mmap(void) {
  unsigned long long base = cc9_mem_active_bytes();
  size_t len = 8192;
  void *p = mmap(NULL, len, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  CHECK(p != MAP_FAILED && p != NULL, "anonymous mmap(8192) failed");
  if (p != MAP_FAILED && p != NULL) {
    unsigned char *b = (unsigned char *)p;
    for (size_t i = 0; i < len; i++) b[i] = (unsigned char)(i * 31);
    for (size_t i = 0; i < len; i++)
      if (b[i] != (unsigned char)(i * 31)) {
        CHECK(0, "mmap byte %lu corrupt", (unsigned long)i);
        break;
      }
    size_t expect = predicted_block(len + 1);
    CHECK(cc9_mem_active_bytes() == base + expect,
          "mmap delta=%llu expected=%llu", cc9_mem_active_bytes() - base,
          (unsigned long long)expect);
    CHECK(munmap(p, len) == 0, "munmap(8192) failed");
    CHECK(cc9_mem_active_bytes() == base, "munmap leak delta=%llu",
          cc9_mem_active_bytes() - base);
  }

  errno = 0;
  void *bad = mmap(NULL, SIZE_MAX, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  CHECK(bad == MAP_FAILED && errno == ENOMEM,
        "mmap(SIZE_MAX) bad=%p errno=%d", bad, errno);
  CHECK(cc9_mem_active_bytes() == base, "mmap(SIZE_MAX) changed accounting");

  errno = 0;
  bad = mmap(NULL, SIZE_MAX - 1, PROT_READ | PROT_WRITE,
             MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  CHECK(bad == MAP_FAILED, "mmap(SIZE_MAX-1) unexpectedly succeeded");
  CHECK(cc9_mem_active_bytes() == base, "mmap(SIZE_MAX-1) changed accounting");

  /* Repeated map/unmap cycles must not accumulate accounting. */
  for (int i = 0; i < 8; i++) {
    void *q = mmap(NULL, 65536, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(q != MAP_FAILED, "mmap cycle %d failed", i);
    if (q == MAP_FAILED) break;
    ((volatile unsigned char *)q)[0] = 1;
    ((volatile unsigned char *)q)[65535] = 2;
    munmap(q, 65536);
    CHECK(cc9_mem_active_bytes() == base, "mmap cycle %d leak delta=%llu", i,
          cc9_mem_active_bytes() - base);
  }
}

static int tsd_dtor_count;
static pthread_key_t tsd_key;

static void tsd_destructor(void *p) {
  __atomic_add_fetch(&tsd_dtor_count, 1, __ATOMIC_RELAXED);
  free(p);
}

static volatile int stress_errors;

struct stress_arg {
  int id;
  int rounds;
};

static void *stress_worker(void *vp) {
  struct stress_arg *a = (struct stress_arg *)vp;
  enum { SLOTS = 24 };
  void *slots[SLOTS];
  for (int r = 0; r < a->rounds; r++) {
    for (int i = 0; i < SLOTS; i++) {
      size_t n = (size_t)(((r + 1) * 97 + i * 263 + a->id * 41) % 5000) + 1;
      unsigned char *p = malloc(n);
      if (!p) {
        __atomic_add_fetch(&stress_errors, 1, __ATOMIC_RELAXED);
        slots[i] = NULL;
        continue;
      }
      unsigned seed = (unsigned)(r * 31 + i * 7 + a->id);
      fill_pattern(p, n, seed);
      if ((i & 3) == 0) {
        unsigned char *q = aligned_alloc(64, n);
        if (!q || ((uintptr_t)q & 63) != 0)
          __atomic_add_fetch(&stress_errors, 1, __ATOMIC_RELAXED);
        if (q) {
          fill_pattern(q, n, seed ^ 0x55);
          if (!check_pattern(q, n, seed ^ 0x55))
            __atomic_add_fetch(&stress_errors, 1, __ATOMIC_RELAXED);
          free(q);
        }
      }
      if ((i & 5) == 0) {
        size_t grown = n + 33;
        unsigned char *q = realloc(p, grown);
        if (!q) {
          __atomic_add_fetch(&stress_errors, 1, __ATOMIC_RELAXED);
          free(p);
          slots[i] = NULL;
          continue;
        }
        p = q;
        if (!check_pattern(p, n, seed))
          __atomic_add_fetch(&stress_errors, 1, __ATOMIC_RELAXED);
        fill_pattern(p, grown, seed + 1);
        n = grown;
      }
      slots[i] = p;
    }
    for (int i = 0; i < SLOTS; i++) {
      if (slots[i]) free(slots[i]);
      slots[i] = NULL;
    }
    if ((r & 7) == 0) sched_yield();
  }
  return (void *)(uintptr_t)(a->id + 1);
}

static void *tsd_worker(void *vp) {
  struct stress_arg *a = (struct stress_arg *)vp;
  void *p = malloc(64);
  if (!p) return (void *)(uintptr_t)0xdead;
  memset(p, a->id, 64);
  if (pthread_setspecific(tsd_key, p) != 0) {
    free(p);
    return (void *)(uintptr_t)0xbad;
  }
  if (pthread_getspecific(tsd_key) != p) return (void *)(uintptr_t)0xbeef;

  /* Fill this thread's small-block cache (objective: force mcache creation,
     per-thread blocks, and teardown release). */
  void *blocks[64];
  for (int i = 0; i < 64; i++) {
    blocks[i] = malloc(64);
    if (!blocks[i]) return (void *)(uintptr_t)0x100;
    memset(blocks[i], i, 64);
  }
  for (int i = 0; i < 64; i++) free(blocks[i]);
  return (void *)(uintptr_t)(a->id + 100);
}

static void test_threads(void) {
  unsigned long long base = cc9_mem_active_bytes();
  int rc = pthread_key_create(&tsd_key, tsd_destructor);
  CHECK(rc == 0, "pthread_key_create rc=%d", rc);
  if (rc != 0) return;

  /* Sequential create/join repeats the same table slot and exercises teardown
     of mcache metadata, cached blocks, TSD/array, stack and thread struct. */
  for (int i = 0; i < 32; i++) {
    struct stress_arg a = {i, 0};
    pthread_t th;
    rc = pthread_create(&th, NULL, tsd_worker, &a);
    CHECK(rc == 0, "pthread_create %d rc=%d", i, rc);
    if (rc != 0) continue;
    void *ret = NULL;
    rc = pthread_join(th, &ret);
    CHECK(rc == 0 && ret == (void *)(uintptr_t)(i + 100),
          "pthread_join %d rc=%d ret=%p", i, rc, ret);
    CHECK(cc9_mem_active_bytes() == base,
          "thread %d teardown leak delta=%llu", i,
          cc9_mem_active_bytes() - base);
  }
  CHECK(tsd_dtor_count == 32, "TSD destructors ran %d times (expected 32)",
        tsd_dtor_count);
  CHECK(pthread_getspecific(tsd_key) == NULL, "main thread TSD unexpectedly set");

  /* Main sees cached blocks freshly charged after a worker handed them back. */
  void *main_blocks[64];
  for (int i = 0; i < 64; i++) {
    main_blocks[i] = malloc(64);
    CHECK(main_blocks[i] != NULL, "main reuse malloc %d failed", i);
  }
  CHECK(cc9_mem_active_bytes() == base + 64ULL * predicted_block(64),
        "reused blocks not recharged per allocation");
  for (int i = 0; i < 64; i++) free(main_blocks[i]);
  CHECK(cc9_mem_active_bytes() == base, "main reuse free leak");

  /* Concurrent stress threads + TSD destructors. */
  enum { NTHREADS = 4 };
  struct stress_arg args[NTHREADS];
  pthread_t th[NTHREADS];
  int created = 0;
  for (int i = 0; i < NTHREADS; i++) {
    args[i].id = i + 10;
    args[i].rounds = 120;
    rc = pthread_create(&th[i], NULL, stress_worker, &args[i]);
    CHECK(rc == 0, "stress pthread_create %d rc=%d", i, rc);
    if (rc == 0) created++;
  }
  for (int i = 0; i < created; i++) {
    void *ret = NULL;
    rc = pthread_join(th[i], &ret);
    CHECK(rc == 0 && ret == (void *)(uintptr_t)(args[i].id + 1),
          "stress join %d rc=%d ret=%p", i, rc, ret);
  }
  CHECK(stress_errors == 0, "concurrent stress errors=%d", stress_errors);
  CHECK(cc9_mem_active_bytes() == base,
        "concurrent stress teardown leak delta=%llu",
        cc9_mem_active_bytes() - base);

  /* TSD destructor free was accounted and leaves no residue. */
  CHECK(tsd_dtor_count == 32, "TSD dtor count changed after stress: %d",
        tsd_dtor_count);
  pthread_key_delete(tsd_key);
  CHECK(cc9_mem_active_bytes() == base, "thread test final leak delta=%llu",
        cc9_mem_active_bytes() - base);
}

static void test_oom(void) {
  unsigned long long base = cc9_mem_active_bytes();
  unsigned long long limit = cc9_mem_limit_bytes();
  printf("oom: limit=%llu active=%llu\n", limit, base);
  /* Under a finite ceiling, requesting exactly the limit is guaranteed to
     exceed it because allocator block rounding/headers make every predicted
     block larger than its request. When GECKO9_MAX_MEM=0 (unlimited), there
     is no artificial ceiling to exercise here; test_mem_limit covers the
     exact boundary in dedicated processes. */
  if (limit != ~0ULL && limit <= (unsigned long long)(SIZE_MAX / 2)) {
    size_t req = (size_t)limit;

    errno = 0;
    void *p = malloc(req);
    CHECK(p == NULL && errno == ENOMEM,
          "ceiling malloc not ENOMEM p=%p errno=%d", p, errno);
    CHECK(cc9_mem_active_bytes() == base, "ceiling malloc changed accounting");

    errno = 0;
    void *a = aligned_alloc(4096, req);
    CHECK(a == NULL && errno == ENOMEM,
          "ceiling aligned_alloc not ENOMEM a=%p errno=%d", a, errno);
    CHECK(cc9_mem_active_bytes() == base,
          "ceiling aligned allocation changed accounting");

    void *out = (void *)(uintptr_t)0x4321;
    errno = 321;
    int rc = posix_memalign(&out, 4096, req);
    CHECK(rc == ENOMEM && out == (void *)(uintptr_t)0x4321 && errno == 321,
          "ceiling posix_memalign contract rc=%d out=%p errno=%d", rc, out,
          errno);
    CHECK(cc9_mem_active_bytes() == base,
          "ceiling posix_memalign changed accounting");
  }
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  printf("ALLOCATOR_TEST_BEGIN\n");
  test_accounting_classes();
  test_calloc_and_overflow();
  test_aligned();
  test_realloc();
  test_mmap();
  test_threads();
  test_oom();
  printf("ALLOCATOR_TEST checks=%d failures=%d active=%llu\n", checks, failures,
         cc9_mem_active_bytes());
  if (failures == 0) printf("ALLOCATOR_TEST_PASS\n");
  else printf("ALLOCATOR_TEST_FAIL\n");
  return failures == 0 ? 0 : 1;
}

/* M2.0: the GC page backend under contention. */
#include "../m1src/rt.h"
#include "pages.h"

enum { N = 8, ROUNDS = 200 };
constexpr unsigned long MB = 1UL << 20;
static Thread threads[N], mainthread;
static int go, bad;
volatile int nonempty_data = 1;	/* keep the Data segment non-empty */
static unsigned long *volatile late;

static void fail() { __atomic_fetch_add(&bad, 1, __ATOMIC_SEQ_CST); }

static void work(Thread *t)
{
	acquire(&go);	/* main maps memory after this thread exists */
	if(*late != 0x9f) fail();
	for(int r = 0; r < ROUNDS; r++){
		unsigned long len = (1 + (r + t->id) % 4) * MB / 4;
		unsigned long *p = (unsigned long *)pages.map(len, MB);
		if(p == nullptr || (unsigned long)p % MB){ fail(); return; }
		unsigned long words = len / sizeof *p, step = PAGE / sizeof *p;
		for(unsigned long i = 0; i < words; i += step){
			if(p[i] != 0) fail();	/* fresh memory must be zero */
			p[i] = (unsigned long)&p[i] ^ t->id;
		}
		for(unsigned long i = 0; i < words; i += step)
			if(p[i] != ((unsigned long)&p[i] ^ t->id)) fail();	/* overlap */
		pages.unmap(p, len);
	}
}

static int check(bool ok, const char *name)
{
	say(ok ? "ok   " : "FAIL ");
	say(name);
	say("\n");
	return !ok;
}

extern "C" void cmain()
{
	set_self(&mainthread);
	crash_init();
	for(int i = 0; i < N; i++){
		threads[i].id = i;
		start(&threads[i], work);
	}
	late = (unsigned long *)pages.map(MB, MB);
	int f = 0;
	f += check(late != nullptr, "1 MiB chunk, 1 MiB aligned");
	if(late == nullptr) die("no memory");
	*late = 0x9f;
	for(int i = 0; i < N; i++)
		release(&go);
	for(Thread &t : threads)
		acquire(&t.done);
	f += check(bad == 0, "8 threads: shared growth, zeroed, no overlap");

	volatile char *q = (char *)pages.map(4*PAGE, PAGE);
	q[PAGE] = 1;
	bool d = pages.decommit((void *)(q + PAGE), PAGE);
	f += check(d && q[PAGE] == 0, "decommit releases and rezeroes");
	f += check(pages.map(2048*MB, PAGE) == nullptr, "too large returns null");
	say(f ? "M2.0 FAIL\n" : "M2.0 PASS\n");
	die(f ? "m2.0 failed" : nullptr);
}

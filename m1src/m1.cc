/* M1, step 1: threads on static (shared) stacks, a mutex and join. */
extern "C" long sys4(long, long, long, long, long);
extern "C" long thread_rfork(long, void *);

enum { EXITS = 8, RFORK = 19, SEMACQUIRE = 37, SEMRELEASE = 38, PWRITE = 51 };
enum { RFPROC = 1<<4, RFMEM = 1<<5, RFNOWAIT = 1<<6 };

static void say(const char *s)
{
	long n = 0;
	while(s[n]) n++;
	sys4(PWRITE, 1, (long)s, n, -1);
}
static void die(const char *why)
{
	sys4(EXITS, (long)why, 0, 0, 0);
	__builtin_trap();
}

/* Plan 9 long is 32 bits, so semaphores are int. */
static void acquire(int *s)
{
	while(sys4(SEMACQUIRE, (long)s, 1, 0, 0) < 0)
		;
}
static void release(int *s) { sys4(SEMRELEASE, (long)s, 1, 0, 0); }

struct Mutex {
	int users;
	int sem;
	void lock()
	{
		if(__atomic_fetch_add(&users, 1, __ATOMIC_ACQUIRE) > 0)
			acquire(&sem);
	}
	void unlock()
	{
		if(__atomic_fetch_sub(&users, 1, __ATOMIC_RELEASE) > 1)
			release(&sem);
	}
};

enum { NTHREAD = 8, ROUNDS = 200000, STACK = 65536 };

struct Thread {
	void (*fn)(Thread *);
	int done;
	int *shared;	/* points into the creator's stack */
	alignas(16) char stack[STACK];
};
static Thread threads[NTHREAD];
static Mutex mu;
static long counter;	/* deliberately not atomic */
volatile int nonempty_data = 1;	/* keep the Data segment non-empty */

static void trampoline(void *p)
{
	Thread *t = (Thread *)p;
	t->fn(t);
	release(&t->done);
	/* The stack is still in use here: it must not be reused yet. */
	die(nullptr);
}

static void start(Thread *t, void (*fn)(Thread *))
{
	t->fn = fn;
	void **sp = (void **)(t->stack + STACK - 16);
	sp[0] = (void *)trampoline;
	sp[1] = t;
	if(thread_rfork(RFPROC|RFMEM|RFNOWAIT, sp) < 0)
		die("rfork failed");
}

static void work(Thread *t)
{
	for(int i = 0; i < ROUNDS; i++){
		mu.lock();
		counter++;
		mu.unlock();
	}
	__atomic_fetch_add(t->shared, 1, __ATOMIC_SEQ_CST);
}

extern "C" void note_handler() { die("note"); }

extern "C" void cmain()
{
	int finished = 0;	/* on the main stack, which must be shared */

	for(Thread &t : threads){
		t.shared = &finished;
		start(&t, work);
	}
	for(Thread &t : threads)
		acquire(&t.done);

	bool s = finished == NTHREAD, m = counter == (long)NTHREAD * ROUNDS;
	say(s ? "ok   threads see the creator's stack\n" : "FAIL shared stack\n");
	say(m ? "ok   mutex: no lost increments\n" : "FAIL mutex\n");
	say(s && m ? "M1.1 PASS\n" : "M1.1 FAIL\n");
	die(s && m ? nullptr : "m1.1 failed");
}

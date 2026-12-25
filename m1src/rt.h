/* Minimal thread runtime for M1. */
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

/* Crash handling: one faulting thread takes every other thread down. */
enum { CLOSE = 4, OPEN = 14, NOTIFY = 28, NOTED = 29, PREAD = 50, NDFLT = 1, MAXPROC = 512 };
extern "C" void note_entry();
static int pids[MAXPROC], npids, crashing;

static int getpid_()
{
	char b[16] = {};
	long fd = sys4(OPEN, (long)"#c/pid", 0, 0, 0);
	if(fd < 0) die("open #c/pid");
	sys4(PREAD, fd, (long)b, sizeof b - 1, 0);
	sys4(CLOSE, fd, 0, 0, 0);
	int n = 0;
	for(const char *p = b; *p; p++)
		if(*p >= '0' && *p <= '9') n = n*10 + *p - '0';
	return n;
}

static int *addproc()
{
	int i = __atomic_fetch_add(&npids, 1, __ATOMIC_SEQ_CST);
	if(i >= MAXPROC) die("too many threads");
	__atomic_store_n(&pids[i], getpid_(), __ATOMIC_SEQ_CST);
	/* a crash that started before we were listed will not see us */
	if(__atomic_load_n(&crashing, __ATOMIC_SEQ_CST))
		die("killed: crash");
	return &pids[i];
}

static void killproc(int pid)
{
	char path[32] = "/proc/", digits[12];
	int n = 0, k = 6;
	do digits[n++] = '0' + pid % 10; while(pid /= 10);
	while(n) path[k++] = digits[--n];
	for(const char *p = "/ctl"; *p; p++) path[k++] = *p;
	long fd = sys4(OPEN, (long)path, 1, 0, 0);
	if(fd < 0) return;
	sys4(PWRITE, fd, (long)"kill", 4, -1);
	sys4(CLOSE, fd, 0, 0, 0);
}

extern "C" void note_handler(const char *msg)
{
	/* "sys:" notes are faults; interrupt and friends keep their default */
	if(msg[0]=='s' && msg[1]=='y' && msg[2]=='s' && msg[3]==':'
	&& __atomic_exchange_n(&crashing, 1, __ATOMIC_SEQ_CST) == 0){
		say("rt: crash: "); say(msg); say("\n");
		int me = getpid_();
		int n = __atomic_load_n(&npids, __ATOMIC_SEQ_CST);
		for(int i = 0; i < n && i < MAXPROC; i++){
			int p = __atomic_load_n(&pids[i], __ATOMIC_SEQ_CST);
			if(p != 0 && p != me)
				killproc(p);
		}
	}
	sys4(NOTED, NDFLT, 0, 0, 0);
	__builtin_trap();
}

/* Call once from the main thread before start(). */
static inline void crash_init()
{
	addproc();
	sys4(NOTIFY, (long)note_entry, 0, 0, 0);
}

enum { STACK = 65536, TLSKEYS = 16, TLSBYTES = 4096 };

struct Thread {
	void (*fn)(Thread *);
	int done;
	int id;
	unsigned long used;
	void *slot[TLSKEYS];
	alignas(16) char arena[TLSBYTES];
	alignas(16) char stack[STACK];
};

extern "C" Thread **tls_slot;
static inline Thread *self() { return *tls_slot; }
static inline void set_self(Thread *t) { *tls_slot = t; }

/* GCC -femulated-tls calls this for every thread_local access. */
struct EmuTls { unsigned long size, align, index; const void *templ; };
static Mutex tlsmu;
static unsigned long tlskeys;

extern "C" void *__emutls_get_address(EmuTls *o)
{
	unsigned long k = __atomic_load_n(&o->index, __ATOMIC_ACQUIRE);
	if(k == 0){
		tlsmu.lock();
		if((k = o->index) == 0){
			k = ++tlskeys;
			__atomic_store_n(&o->index, k, __ATOMIC_RELEASE);
		}
		tlsmu.unlock();
	}
	if(k > TLSKEYS) die("too many thread_locals");
	Thread *t = self();
	if(t->slot[k-1] == nullptr){
		unsigned long al = o->align ? o->align : 1;
		unsigned long at = (t->used + al - 1) & ~(al - 1);
		if(al > 16 || at + o->size > TLSBYTES) die("tls arena full");
		char *p = t->arena + at;
		for(unsigned long i = 0; i < o->size; i++)
			p[i] = o->templ ? ((const char *)o->templ)[i] : 0;
		t->used = at + o->size;
		t->slot[k-1] = p;
	}
	return t->slot[k-1];
}

/* Each waiter sleeps on its own semaphore, kept on its (shared) stack. */
struct Cond {
	struct Waiter { Waiter *next; int sem; };
	Mutex mu;
	Waiter *head, *tail;
	void wait(Mutex &user)
	{
		Waiter w = { nullptr, 0 };
		mu.lock();
		if(tail) tail->next = &w; else head = &w;
		tail = &w;
		mu.unlock();
		user.unlock();
		acquire(&w.sem);
		user.lock();
	}
	void signal()
	{
		mu.lock();
		Waiter *w = head;
		if(w && (head = w->next) == nullptr) tail = nullptr;
		mu.unlock();
		if(w) release(&w->sem);
	}
	void broadcast()
	{
		mu.lock();
		Waiter *w = head;
		head = tail = nullptr;
		mu.unlock();
		while(w){
			Waiter *next = w->next;	/* w dies once released */
			release(&w->sem);
			w = next;
		}
	}
};

static void trampoline(void *p)
{
	Thread *t = (Thread *)p;
	set_self(t);
	int *me = addproc();
	t->fn(t);
	__atomic_store_n(me, 0, __ATOMIC_SEQ_CST);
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


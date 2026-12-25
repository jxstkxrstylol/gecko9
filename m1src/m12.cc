/* M1.2: condition variables (signal and broadcast) and thread_local. */
#include "rt.h"

enum { PAIRS = 4, ITEMS = 50000, CAP = 4, PHASES = 2000 };

static thread_local long tl_init = 42;
static thread_local long tl_zero[8];

static Mutex qmu;
static Cond notfull, notempty;
static long q[CAP], qhead, qlen, total;

static Mutex bmu;
static Cond bcv;
static int arrived, phase, tlsbad, phasebad;
static long seen[2*PAIRS];
static Thread threads[2*PAIRS], mainthread;

static void barrier()
{
	bmu.lock();
	int p = phase;
	if(++arrived == 2*PAIRS){
		arrived = 0;
		phase++;
		bcv.broadcast();
	}else
		while(p == phase)
			bcv.wait(bmu);
	bmu.unlock();
}

static void work(Thread *t)
{
	if(tl_init != 42 || tl_zero[7] != 0)
		__atomic_fetch_add(&tlsbad, 1, __ATOMIC_SEQ_CST);
	tl_init = t->id;

	for(int i = 1; i <= ITEMS; i++){
		qmu.lock();
		if(t->id < PAIRS){	/* producer */
			while(qlen == CAP)
				notfull.wait(qmu);
			q[(qhead + qlen++) % CAP] = i;
			notempty.signal();
		}else{			/* consumer */
			while(qlen == 0)
				notempty.wait(qmu);
			total += q[qhead];
			qhead = (qhead + 1) % CAP;
			qlen--;
			notfull.signal();
		}
		qmu.unlock();
	}

	for(int i = 0; i < PHASES; i++){
		tl_zero[7]++;
		barrier();
		if(__atomic_load_n(&phase, __ATOMIC_SEQ_CST) < i + 1)
			__atomic_fetch_add(&phasebad, 1, __ATOMIC_SEQ_CST);
	}
	if(tl_init != t->id || tl_zero[7] != PHASES)
		__atomic_fetch_add(&tlsbad, 1, __ATOMIC_SEQ_CST);
	seen[t->id] = (long)&tl_init;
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
	tl_init = 7;
	for(int i = 0; i < 2*PAIRS; i++){
		threads[i].id = i;
		start(&threads[i], work);
	}
	for(Thread &t : threads)
		acquire(&t.done);

	bool distinct = true;
	for(int i = 0; i < 2*PAIRS; i++){
		if(seen[i] == (long)&tl_init) distinct = false;
		for(int j = 0; j < i; j++)
			if(seen[i] == seen[j]) distinct = false;
	}
	int bad = 0;
	bad += check(total == (long)PAIRS * ITEMS * (ITEMS + 1) / 2 && qlen == 0, "cond signal: bounded queue");
	bad += check(phase == PHASES && phasebad == 0, "cond broadcast: barrier");
	bad += check(tlsbad == 0 && tl_init == 7 && distinct, "thread_local is per thread");
	say(bad ? "M1.2 FAIL\n" : "M1.2 PASS\n");
	die(bad ? "m1.2 failed" : nullptr);
}

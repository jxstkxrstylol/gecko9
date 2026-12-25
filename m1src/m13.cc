/* M1.3: a fault in one thread must end the whole program, not hang it. */
#include "rt.h"

enum { N = 6 };
static Thread threads[N], mainthread;
static int never, ready;

static void sleeper(Thread *) { release(&ready); acquire(&never); }

static void crasher(Thread *)
{
	for(int i = 0; i < N-1; i++)
		acquire(&ready);
	say("faulting one thread; the prompt should come back\n");
	int *volatile p = nullptr;
	*p = 1;
}

extern "C" void cmain()
{
	set_self(&mainthread);
	crash_init();
	for(int i = 0; i < N-1; i++)
		start(&threads[i], sleeper);
	start(&threads[N-1], crasher);
	acquire(&never);	/* without crash handling this hangs forever */
}

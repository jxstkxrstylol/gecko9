/* Stock 9front: rfork(RFMEM) semantics that an NSPR port depends on. */
#include <u.h>
#include <libc.h>

static int global;
static long ready, gate, never;
static char *seg;

static void
reap(char *what)
{
	Waitmsg *w;

	w = wait();
	print("%s: child %s\n", what, w->msg[0] ? w->msg : "exited normally");
	free(w);
}

void
main(void)
{
	int local, i, n, pid;
	int *stk;
	void **priv;
	vlong t0;

	local = 1;
	global = 1;
	priv = privalloc();
	*priv = (void*)1;
	if(rfork(RFPROC|RFMEM) == 0){
		local = 2;
		global = 2;
		*priv = (void*)2;
		exits(nil);
	}
	reap("A");
	print("A after child wrote 2: global=%d stack local=%d privalloc=%d\n",
		global, local, (int)(uintptr)*priv);

	/* pointer to a parent stack variable handed to a child */
	stk = &local;
	local = 7;
	if(rfork(RFPROC|RFMEM) == 0){
		semacquire(&gate, 1);
		print("B child reads *(parent stack ptr) = %d (parent now holds 8)\n", *stk);
		exits(nil);
	}
	local = 8;
	semrelease(&gate, 1);
	reap("B");

	/* segment attached after rfork */
	if(rfork(RFPROC|RFMEM) == 0){
		semacquire(&gate, 1);
		print("C child reads segment: %d\n", *seg);
		exits(nil);
	}
	seg = segattach(0, "shared", nil, 4096);
	*seg = 5;
	semrelease(&gate, 1);
	reap("C segment attached by parent after rfork");

	n = 0;
	while(segattach(0, "memory", nil, 4096) != (void*)-1)
		n++;
	print("D further segattach calls that succeeded: %d, then: %r\n", n);

	t0 = nsec();
	print("E tsemacquire 200ms on empty sem = %d", tsemacquire(&never, 200));
	print(" after %lld ms\n", (nsec()-t0)/1000000);

	for(n = 0; n < 500; n++){
		pid = rfork(RFPROC|RFMEM|RFNOWAIT);
		if(pid < 0){
			print("F rfork failed: %r\n");
			break;
		}
		if(pid == 0){
			semrelease(&ready, 1);
			semacquire(&gate, 1);
			exits(nil);
		}
	}
	for(i = 0; i < n; i++)
		semacquire(&ready, 1);
	print("F procs blocked on one semaphore at once: %d\n", n);
	semrelease(&gate, n);
	exits(nil);
}

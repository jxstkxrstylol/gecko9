/* Stock 9front amd64: can user memory be made executable? */
#include <u.h>
#include <libc.h>

/* mov $imm32,%eax ; ret */
static void
emit(uchar *p, int v)
{
	p[0] = 0xB8;
	p[1] = v; p[2] = v>>8; p[3] = v>>16; p[4] = v>>24;
	p[5] = 0xC3;
}

static int
call(uchar *p)
{
	int (*f)(void);

	f = (int(*)(void))p;
	return f();
}

/* run p in a throwaway copy of this process and report how it ended */
static void
trycall(char *what, uchar *p)
{
	Waitmsg *w;

	switch(fork()){
	case -1:
		sysfatal("fork: %r");
	case 0:
		print("%s: returned %d\n", what, call(p));
		exits(nil);
	}
	w = wait();
	if(w->msg[0])
		print("%s: DIED %s\n", what, w->msg);
	free(w);
}

static long go, done;
static uchar *code;

void
main(void)
{
	uchar *heap, *late;
	int i, bad;

	heap = malloc(4096);
	emit(heap, 42);
	trycall("A heap, no segflush", heap);
	print("B segflush(heap) = %d\n", segflush(heap, 6));
	trycall("C heap after segflush", heap);

	late = sbrk(1<<20);
	emit(late + (1<<19), 43);
	trycall("D new brk memory, never flushed", late + (1<<19));

	code = segattach(0, "memory", nil, 16*1024*1024);
	if(code == (void*)-1)
		sysfatal("segattach: %r");
	emit(code, 1);
	trycall("E segment, no segflush", code);
	print("F segflush(segment) = %d\n", segflush(code, 16*1024*1024));
	trycall("G segment after segflush", code);

	/* another proc (RFMEM) writes and patches code; this one executes it */
	switch(rfork(RFPROC|RFMEM)){
	case -1:
		sysfatal("rfork: %r");
	case 0:
		for(i = 0; i < 20000; i++){
			semacquire(&go, 1);
			emit(code + (i%4000)*4096, i);
			semrelease(&done, 1);
		}
		exits(nil);
	}
	bad = 0;
	for(i = 0; i < 20000; i++){
		semrelease(&go, 1);
		semacquire(&done, 1);
		if(call(code + (i%4000)*4096) != i)
			bad++;
	}
	free(wait());
	print("H cross-proc write/patch then execute, 20000 rounds: %d wrong\n", bad);
	exits(nil);
}

/* Which segment does the malloc heap live in, and is flushme per segment? */
#include <u.h>
#include <libc.h>

static void
dump(void)
{
	char path[64], buf[1024];
	int fd, n;

	snprint(path, sizeof path, "/proc/%d/segment", getpid());
	fd = open(path, OREAD);
	n = read(fd, buf, sizeof buf - 1);
	if(n > 0)
		write(1, buf, n);
	close(fd);
}

static void
trycall(char *what, uchar *p)
{
	int (*f)(void);
	Waitmsg *w;

	f = (int(*)(void))p;
	if(fork() == 0){
		print("%s %#p: returned %d\n", what, p, f());
		exits(nil);
	}
	w = wait();
	if(w->msg[0])
		print("%s %#p: DIED\n", what, p);
	free(w);
}

void
main(void)
{
	uchar *a, *b;
	uchar code[] = { 0xB8, 7, 0, 0, 0, 0xC3 };

	a = sbrk(1<<20);
	b = a + (1<<19);
	memmove(b, code, sizeof code);
	dump();
	trycall("before", b);
	print("segflush(one page near the start of the new break memory) = %d\n",
		segflush(a + 8192, 16));
	trycall("other page of same segment, after", b);
	a = sbrk(1<<20);
	memmove(a + 8192, code, sizeof code);
	trycall("memory grown after the segflush", a + 8192);
	exits(nil);
}

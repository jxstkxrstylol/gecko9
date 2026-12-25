/* M2.2: recovered M1 runtime + M2.1 startup/libc + M2.0 GC page backend. */
#include "../m1src/rt.h"
#include "../m2/pages.h"

/* Provided by m2b/libc.cc.  They are declared here because rt.h defines its
 * own static say/die helpers for the standalone M1 binaries. */
extern "C" void *memcpy(void *dst, const void *src, unsigned long n);
extern "C" void *memmove(void *dst, const void *src, unsigned long n);
extern "C" void *memset(void *dst, int c, unsigned long n);
extern "C" int memcmp(const void *a, const void *b, unsigned long n);
extern "C" unsigned long strlen(const char *s);
extern "C" int strcmp(const char *a, const char *b);
extern "C" int strncmp(const char *a, const char *b, unsigned long n);
extern "C" char *strcpy(char *dst, const char *src);
extern "C" int open(const char *path, int mode);
extern "C" int create(const char *path, int mode, int perm);
extern "C" long read(int fd, void *buf, unsigned long n);
extern "C" long write(int fd, const void *buf, unsigned long n);
extern "C" int close(int fd);
extern "C" long seek(int fd, long off, int whence);

enum { OREAD = 0, OWRITE = 1 };

static int fails;
static volatile int keep_data = 1;	/* keep a non-empty Data segment */

static void check(bool ok, const char *name)
{
	say(ok ? "ok   " : "FAIL ");
	say(name);
	say("\n");
	if(!ok)
		fails++;
}

static long write_all(int fd, const void *buf, unsigned long n)
{
	const char *p = (const char *)buf;
	unsigned long done = 0;
	while(done < n){
		long k = write(fd, p + done, n - done);
		if(k <= 0)
			return -1;
		done += (unsigned long)k;
	}
	return (long)done;
}

/* M2.0 page allocator stress, as in m2/m2a.cc. */
enum { N = 8, ROUNDS = 200 };
constexpr unsigned long MB = 1UL << 20;
static Thread threads[N], mainthread;
static int go, bad;
static unsigned long *volatile late;
static long *seen[N];
static thread_local long tl_init = 42;

static void fail() { __atomic_fetch_add(&bad, 1, __ATOMIC_SEQ_CST); }

static void work(Thread *t)
{
	if(tl_init != 42)
		fail();
	tl_init = t->id;
	acquire(&go);	/* main maps memory after this thread exists */
	if(*late != 0x9f)
		fail();
	for(int r = 0; r < ROUNDS; r++){
		unsigned long len = (1 + (r + t->id) % 4) * MB / 4;
		unsigned long *p = (unsigned long *)pages.map(len, MB);
		if(p == nullptr || (unsigned long)p % MB){
			fail();
			return;
		}
		unsigned long words = len / sizeof *p, step = PAGE / sizeof *p;
		for(unsigned long i = 0; i < words; i += step){
			if(p[i] != 0)
				fail();	/* fresh memory must be zero */
			p[i] = (unsigned long)&p[i] ^ t->id;
		}
		for(unsigned long i = 0; i < words; i += step)
			if(p[i] != ((unsigned long)&p[i] ^ t->id))
				fail();	/* overlap */
		pages.unmap(p, len);
	}
	seen[t->id] = &tl_init;
	if(tl_init != t->id)
		fail();
}

static void file_tests(const char *path)
{
	const char payload[] = "gecko9\0m2c\nfile payload";
	const unsigned long plen = sizeof payload - 1;
	int fd = create(path, OWRITE, 0666);
	check(fd >= 0, "create file at argv[1]");
	check(fd >= 0 && write_all(fd, payload, plen) == (long)plen,
		"write binary payload");
	if(fd >= 0)
		close(fd);

	char buf[64];
	memset(buf, 0, sizeof buf);
	fd = open(path, OREAD);
	check(fd >= 0, "open argv[1] for reading");
	long got = fd >= 0 ? read(fd, buf, sizeof buf) : -1;
	check(got == (long)plen && memcmp(buf, payload, plen) == 0,
		"read returns identical payload");
	if(fd >= 0)
		close(fd);

	fd = open(path, OREAD);
	long pos = fd >= 0 ? seek(fd, 8, 0) : -1;
	char tail[8];
	unsigned long tlen = plen - 8;
	if(fd >= 0 && pos == 8 && read(fd, tail, tlen) == (long)tlen)
		check(memcmp(tail, payload + 8, tlen) == 0, "seek to offset 8");
	else
		check(false, "seek to offset 8");
	if(fd >= 0)
		close(fd);

	check(open("/tmp/m2c-no-such-file", OREAD) < 0,
		"open missing file returns -1");
}

extern "C" void cmain(int argc, char **argv)
{
	set_self(&mainthread);

	check(argc == 3, "argc passed from 9front process stack");
	check(argc == 3 && argv[0] != nullptr && strlen(argv[0]) > 0,
		"argv[0] is the program path");
	check(argc == 3 && argv[1] != nullptr && argv[2] != nullptr
		&& argv[argc] == nullptr && strcmp(argv[2], "7") == 0,
		"argv strings and terminating null");
	if(argc != 3 || argv[1] == nullptr || argv[2] == nullptr){
		say("M2.2 FAIL\n");
		die("m2.2 failed: arguments");
	}

	char a[32], b[32];
	strcpy(a, "gecko9");
	check(strcmp(a, "gecko9") == 0 && strncmp(a, "geck", 4) == 0
		&& strlen(a) == 6 && strcmp("abc", "abd") < 0,
		"strlen/strcmp/strncmp/strcpy");
	memset(a, 'x', 16);
	check(memcmp(a, "xxxxxxxxxxxxxxxx", 16) == 0, "memset/memcmp");
	strcpy(b, "abcdefghijklmnop");
	memmove(b + 4, b, 8);
	check(memcmp(b, "abcdabcdefghmnop", 17) == 0, "memmove overlap");
	memcpy(a, b + 8, 8);
	check(memcmp(a, "efghmnop", 8) == 0, "memcpy");

	file_tests(argv[1]);

	tl_init = 7;
	crash_init();	/* recovered M1 runtime note handling */
	for(int i = 0; i < N; i++){
		threads[i].id = i;
		start(&threads[i], work);
	}
	late = (unsigned long *)pages.map(MB, MB);
	check(late != nullptr, "1 MiB chunk, 1 MiB aligned");
	if(late == nullptr)
		die("no memory");
	*late = 0x9f;
	for(int i = 0; i < N; i++)
		release(&go);
	for(Thread &t : threads)
		acquire(&t.done);
	check(bad == 0, "8 threads: shared growth, zeroed, no overlap, TLS");

	bool distinct = tl_init == 7;
	for(int i = 0; i < N; i++){
		if(seen[i] == &tl_init)
			distinct = false;
		for(int j = 0; j < i; j++)
			if(seen[i] == seen[j])
				distinct = false;
	}
	check(distinct, "thread_local is per thread");

	volatile char *q = (char *)pages.map(4*PAGE, PAGE);
	q[PAGE] = 1;
	bool d = pages.decommit((void *)(q + PAGE), PAGE);
	check(d && q[PAGE] == 0, "decommit releases and rezeroes");
	check(pages.map(2048*MB, PAGE) == nullptr, "too large returns null");
	check(keep_data == 1, "initialised data segment");

	say(fails ? "M2.2 FAIL\n" : "M2.2 PASS\n");
	die(fails ? "m2.2 failed" : nullptr);
}

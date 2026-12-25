/* M2.3: errors, malloc, formatted output, /env and integrated regressions. */
#include "../m1src/rt.h"
#include "../m2/pages.h"
#include "libc23.h"

/* ---------- 9front error strings ---------- */

static char *utfecpy(char *to, char *e, const char *from)
{
	if(to >= e)
		return to;
	char *p = to;
	while(p < e && *from)
		*p++ = *from++;
	if(p < e){
		*p = 0;
		return p;
	}
	if(p > to)
		p--;
	while(p > to && ((unsigned char)*p & 0xc0) == 0x80)
		p--;
	*p = 0;
	return p;
}

extern "C" int errstr(char *buf, unsigned nbuf)
{
	return (int)sys4(41, (long)buf, (long)nbuf, 0, 0);
}

extern "C" void rerrstr(char *buf, unsigned nbuf)
{
	char tmp[ERRMAX];
	tmp[0] = 0;
	errstr(tmp, sizeof tmp);
	unsigned lim = nbuf > ERRMAX ? ERRMAX : nbuf;
	if(buf && lim)
		utfecpy(buf, buf + lim, tmp);
	errstr(tmp, sizeof tmp);
}

extern "C" void werrstr(const char *fmt, ...)
{
	char buf[ERRMAX];
	buf[0] = 0;
	va_list ap;
	__builtin_va_start(ap, fmt);
	vsnprintf(buf, sizeof buf, fmt ? fmt : "", ap);
	__builtin_va_end(ap);
	errstr(buf, ERRMAX);
}

/* ---------- allocator over m2/pages.h ---------- */

namespace {

constexpr usize ALLOC_ALIGN = 16;
constexpr usize CHUNK_HDR_SIZE = 128;
constexpr usize SLAB_CHUNK = 16384;
constexpr usize MAX_SMALL = 2048;
constexpr int NCLASS = 8;
constexpr usize MAX_MAP = PAGE * MAXPAGES;
constexpr usize BLOCK_OVERHEAD = CHUNK_HDR_SIZE + 32;
constexpr usize CHUNK_MAGIC = 0x6d326368756e6b31UL;
constexpr usize ALLOC_MAGIC = 0x6d3233616c6c6f63UL;
constexpr usize FREE_MAGIC = 0x6d32336672656521UL;

struct BlockHdr {
	usize magic;
	usize req;
	usize cap;
	usize owner;
};
static_assert(sizeof(BlockHdr) == 32, "block header size");

struct Chunk {
	usize magic;
	Chunk *next;
	Chunk *prev;
	usize base;
	usize len;
	usize kind;		/* 0 = slab, 1 = dedicated large map */
	usize cls;
	usize slotSize;
	usize totalSlots;
};
static_assert(sizeof(Chunk) <= CHUNK_HDR_SIZE, "chunk header fits");

struct Heap {
	Mutex mu;
	Chunk *chunks;
	BlockHdr *freeList[NCLASS];
};
static Heap heap;

static usize class_size(usize idx)
{
	return ALLOC_ALIGN << idx;
}

static usize class_for(usize size)
{
	usize sz = ALLOC_ALIGN;
	for(usize i = 0; i < NCLASS; i++, sz <<= 1)
		if(size <= sz)
			return i;
	return NCLASS;
}

static void link_chunk(Chunk *c)
{
	c->prev = nullptr;
	c->next = heap.chunks;
	if(heap.chunks)
		heap.chunks->prev = c;
	heap.chunks = c;
}

static void unlink_chunk(Chunk *c)
{
	if(c->prev)
		c->prev->next = c->next;
	else
		heap.chunks = c->next;
	if(c->next)
		c->next->prev = c->prev;
	c->next = c->prev = nullptr;
}

static Chunk *find_chunk(usize addr)
{
	for(Chunk *c = heap.chunks; c; c = c->next)
		if(addr >= c->base && addr < c->base + c->len)
			return c;
	return nullptr;
}

static void *new_slab(usize cls)
{
	void *mem = pages.map(SLAB_CHUNK, PAGE);
	if(mem == nullptr)
		return nullptr;
	Chunk *c = (Chunk *)mem;
	usize csize = class_size(cls);
	usize slotSize = sizeof(BlockHdr) + csize;
	c->magic = CHUNK_MAGIC;
	c->base = (usize)mem;
	c->len = SLAB_CHUNK;
	c->kind = 0;
	c->cls = cls;
	c->slotSize = slotSize;
	c->totalSlots = (SLAB_CHUNK - CHUNK_HDR_SIZE) / slotSize;
	link_chunk(c);
	for(usize i = 0; i < c->totalSlots; i++){
		BlockHdr *h = (BlockHdr *)((char *)mem + CHUNK_HDR_SIZE
			+ i * slotSize);
		h->magic = FREE_MAGIC;
		h->req = 0;
		h->cap = csize;
		h->owner = (usize)c;
		*(BlockHdr **)((char *)h + sizeof(BlockHdr)) =
			heap.freeList[cls];
		heap.freeList[cls] = h;
	}
	return c;
}

static void *alloc_locked(usize size)
{
	if(size <= MAX_SMALL){
		usize cls = class_for(size);
		if(heap.freeList[cls] == nullptr && new_slab(cls) == nullptr)
			return nullptr;
		BlockHdr *h = heap.freeList[cls];
		heap.freeList[cls] = *(BlockHdr **)((char *)h
			+ sizeof(BlockHdr));
		h->magic = ALLOC_MAGIC;
		h->req = size;
		h->cap = class_size(cls);
		return (char *)h + sizeof(BlockHdr);
	}
	if(size > MAX_MAP - BLOCK_OVERHEAD)
		return nullptr;
	usize need = size + BLOCK_OVERHEAD;
	usize maplen = (need + PAGE - 1) & ~(PAGE - 1);
	if(maplen < need || maplen > MAX_MAP)
		return nullptr;
	void *mem = pages.map(maplen, PAGE);
	if(mem == nullptr)
		return nullptr;
	Chunk *c = (Chunk *)mem;
	c->magic = CHUNK_MAGIC;
	c->base = (usize)mem;
	c->len = maplen;
	c->kind = 1;
	c->cls = 0;
	c->slotSize = 0;
	c->totalSlots = 0;
	link_chunk(c);
	BlockHdr *h = (BlockHdr *)((char *)mem + CHUNK_HDR_SIZE);
	h->magic = ALLOC_MAGIC;
	h->req = size;
	h->cap = maplen - BLOCK_OVERHEAD;
	h->owner = (usize)c;
	return (char *)h + sizeof(BlockHdr);
}

/* Returns false for an unknown, interior, or already-freed pointer. */
static bool validate_locked(void *p, Chunk **outc, BlockHdr **outh)
{
	usize addr = (usize)p;
	if(addr == 0)
		return false;
	Chunk *c = find_chunk(addr);
	if(c == nullptr)
		return false;
	BlockHdr *h;
	if(c->kind == 1){
		usize first = c->base + CHUNK_HDR_SIZE;
		if(addr != first + sizeof(BlockHdr))
			return false;
		h = (BlockHdr *)first;
		if(h->magic != ALLOC_MAGIC || h->owner != (usize)c)
			return false;
		if(h->cap != c->len - BLOCK_OVERHEAD || h->req > h->cap)
			return false;
	}else if(c->kind == 0){
		usize first = CHUNK_HDR_SIZE + sizeof(BlockHdr);
		usize off = addr - c->base;
		if(off < first)
			return false;
		usize rel = off - first;
		if(rel % c->slotSize)
			return false;
		if(rel / c->slotSize >= c->totalSlots)
			return false;
		h = (BlockHdr *)(addr - sizeof(BlockHdr));
		if(h->magic != ALLOC_MAGIC || h->owner != (usize)c)
			return false;
		if(h->cap != c->slotSize - sizeof(BlockHdr) || h->req > h->cap)
			return false;
	}else
		return false;
	*outc = c;
	*outh = h;
	return true;
}

static bool free_locked(void *p)
{
	Chunk *c;
	BlockHdr *h;
	if(!validate_locked(p, &c, &h))
		return false;
	if(c->kind == 0){
		h->magic = FREE_MAGIC;
		h->req = 0;
		*(BlockHdr **)((char *)h + sizeof(BlockHdr)) =
			heap.freeList[c->cls];
		heap.freeList[c->cls] = h;
	}else{
		usize base = c->base;
		usize len = c->len;
		unlink_chunk(c);
		pages.unmap((void *)base, len);
	}
	return true;
}

} /* namespace */

extern "C" void *malloc(usize size)
{
	heap.mu.lock();
	void *p = alloc_locked(size);
	heap.mu.unlock();
	if(p == nullptr)
		werrstr("malloc: out of memory");
	return p;
}

extern "C" void free(void *p)
{
	if(p == nullptr)
		return;
	heap.mu.lock();
	bool ok = free_locked(p);
	heap.mu.unlock();
	if(!ok)
		werrstr("free: invalid pointer");
}

extern "C" void *calloc(usize n, usize size)
{
	if(n != 0 && size > (usize)-1 / n){
		werrstr("calloc: size overflow");
		return nullptr;
	}
	usize total = n * size;
	void *p = malloc(total);
	if(p && total)
		memset(p, 0, total);
	return p;
}

extern "C" void *realloc(void *p, usize size)
{
	if(size == 0){
		if(p != nullptr){
			heap.mu.lock();
			bool ok = free_locked(p);
			heap.mu.unlock();
			if(!ok)
				werrstr("realloc: invalid pointer");
		}
		return nullptr;
	}
	if(p == nullptr)
		return malloc(size);
	heap.mu.lock();
	Chunk *c;
	BlockHdr *h;
	if(!validate_locked(p, &c, &h)){
		heap.mu.unlock();
		werrstr("realloc: invalid pointer");
		return nullptr;
	}
	if(size <= h->cap){
		h->req = size;
		heap.mu.unlock();
		return p;
	}
	void *np = alloc_locked(size);
	if(np == nullptr){
		heap.mu.unlock();
		werrstr("realloc: out of memory");
		return nullptr;
	}
	memcpy(np, p, h->req);
	free_locked(p);
	heap.mu.unlock();
	return np;
}

/* ---------- native /env access ---------- */

static bool valid_env_name(const char *name, usize *lenout)
{
	if(name == nullptr)
		return false;
	usize n = strlen(name);
	if(n == 0 || n >= 95)
		return false;
	if((n == 1 && name[0] == '.') || (n == 2 && name[0] == '.'
		&& name[1] == '.'))
		return false;
	for(usize i = 0; i < n; i++)
		if(name[i] == '/')
			return false;
	if(lenout)
		*lenout = n;
	return true;
}

extern "C" char *getenv(const char *name)
{
	if(!valid_env_name(name, nullptr)){
		werrstr("bad env name: %s", name ? name : "(null)");
		return nullptr;
	}
	enum { HUNK = 100 };
	char *s = (char *)malloc(HUNK);
	if(s == nullptr)
		return nullptr;
	snprintf(s, HUNK, "/env/%s", name);
	usize n = 0;
	long r = -1;
	int f = open(s, P9_OREAD | P9_OCEXEC);
	if(f >= 0){
		while((r = read(f, s + n, HUNK)) > 0){
			n += (usize)r;
			r = -1;
			if(n > (usize)-1 - HUNK)
				break;
			char *p = (char *)realloc(s, n + HUNK);
			if(p == nullptr)
				break;
			s = p;
		}
		close(f);
	}
	char *p = nullptr;
	if(r >= 0)
		p = (char *)realloc(s, n + 1);
	if(r < 0 || p == nullptr){
		free(s);
		return nullptr;
	}
	s = p;
	s[n] = 0;
	while(n > 0 && s[n - 1] == 0)
		n--;
	s[n] = 0;
	for(usize i = 0; i < n; i++)
		if(s[i] == 0)
			s[i] = ' ';
	return s;
}

extern "C" int putenv(const char *name, const char *val)
{
	if(!valid_env_name(name, nullptr)){
		werrstr("bad env name: %s", name ? name : "(null)");
		return -1;
	}
	if(val == nullptr){
		werrstr("putenv: null value");
		return -1;
	}
	char ename[100];
	snprintf(ename, sizeof ename, "/env/%s", name);
	int f = create(ename, P9_OWRITE | P9_OCEXEC, 0664);
	if(f < 0)
		return -1;
	usize n = strlen(val), done = 0;
	while(done < n){
		long k = write(f, val + done, n - done);
		if(k <= 0){
			close(f);
			return -1;
		}
		done += (usize)k;
	}
	close(f);
	return 0;
}

/* ---------- M2.3 tests and M1/M2 regression checks ---------- */

static volatile int keep_data = 1;
static int fails;
static Thread mainthread;

static void check(bool ok, const char *name)
{
	say(ok ? "ok   " : "FAIL ");
	say(name);
	say("\n");
	if(!ok)
		fails++;
}

static bool contains(const char *hay, const char *needle)
{
	usize hn = strlen(needle);
	if(hn == 0)
		return true;
	for(const char *p = hay; *p; p++)
		if(strncmp(p, needle, hn) == 0)
			return true;
	return false;
}

static void clear_err()
{
	char b[ERRMAX];
	for(int i = 0; i < 2; i++){
		b[0] = 0;
		errstr(b, sizeof b);
	}
}

static bool err_has(const char *needle)
{
	char b[ERRMAX];
	b[0] = 0;
	rerrstr(b, sizeof b);
	return contains(b, needle);
}

static bool aligned16(void *p)
{
	return p != nullptr && ((usize)p & (ALLOC_ALIGN - 1)) == 0;
}

static long write_all(int fd, const void *buf, usize n)
{
	const char *p = (const char *)buf;
	usize done = 0;
	while(done < n){
		long k = write(fd, p + done, n - done);
		if(k <= 0)
			return -1;
		done += (usize)k;
	}
	return (long)done;
}

static int call_vsnprintf(char *buf, usize n, const char *fmt, ...)
{
	va_list ap;
	__builtin_va_start(ap, fmt);
	int r = vsnprintf(buf, n, fmt, ap);
	__builtin_va_end(ap);
	return r;
}

static int call_vfprintf(FILE *f, const char *fmt, ...)
{
	va_list ap;
	__builtin_va_start(ap, fmt);
	int r = vfprintf(f, fmt, ap);
	__builtin_va_end(ap);
	return r;
}

static int call_vprintf(const char *fmt, ...)
{
	va_list ap;
	__builtin_va_start(ap, fmt);
	int r = vprintf(fmt, ap);
	__builtin_va_end(ap);
	return r;
}

static void string_regressions()
{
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
}

static void file_regressions(const char *path)
{
	const char payload[] = "gecko9\0m2d\nfile payload";
	const usize plen = sizeof payload - 1;
	int fd = create(path, P9_OWRITE, 0666);
	check(fd >= 0, "create file at argv[1]");
	check(fd >= 0 && write_all(fd, payload, plen) == (long)plen,
		"write binary payload");
	if(fd >= 0)
		close(fd);

	char buf[64];
	memset(buf, 0, sizeof buf);
	fd = open(path, P9_OREAD);
	check(fd >= 0, "open argv[1] for reading");
	long got = fd >= 0 ? read(fd, buf, sizeof buf) : -1;
	check(got == (long)plen && memcmp(buf, payload, plen) == 0,
		"read returns identical payload");
	if(fd >= 0)
		close(fd);

	fd = open(path, P9_OREAD);
	long pos = fd >= 0 ? seek(fd, 8, 0) : -1;
	char tail[8];
	usize tlen = plen - 8;
	if(fd >= 0 && pos == 8 && read(fd, tail, tlen) == (long)tlen)
		check(memcmp(tail, payload + 8, tlen) == 0, "seek to offset 8");
	else
		check(false, "seek to offset 8");
	if(fd >= 0)
		close(fd);

	clear_err();
	check(open("/tmp/m2d-no-such-file", P9_OREAD) < 0,
		"open missing file returns -1");
	check(err_has("/tmp/m2d-no-such-file"),
		"failed open records native error string");
	clear_err();
}

static void error_regressions()
{
	clear_err();
	int fd = open("/tmp/m2d-error-probe", P9_OREAD);
	char b[ERRMAX];
	b[0] = 0;
	rerrstr(b, sizeof b);
	bool r1 = fd < 0 && contains(b, "/tmp/m2d-error-probe");
	b[0] = 0;
	rerrstr(b, sizeof b);
	bool r2 = contains(b, "/tmp/m2d-error-probe");
	b[0] = 0;
	int er = errstr(b, sizeof b);
	bool r3 = er == 0 && contains(b, "/tmp/m2d-error-probe");
	b[0] = 0;
	er = errstr(b, sizeof b);
	bool r4 = er == 0 && b[0] == 0;
	check(r1 && r2 && r3 && r4,
		"ERRSTR failure, rerrstr preserve, empty consume");

	clear_err();
	open("/tmp/m2d-error-probe", P9_OREAD);
	int okfd = open("/dev/null", P9_OREAD);
	if(okfd >= 0)
		close(okfd);
	b[0] = 0;
	rerrstr(b, sizeof b);
	check(contains(b, "/tmp/m2d-error-probe"),
		"success does not erase unread 9front error");
	clear_err();

	werrstr("w:%d:%s", -7, "x");
	b[0] = 0;
	rerrstr(b, sizeof b);
	bool w1 = strcmp(b, "w:-7:x") == 0;
	b[0] = 0;
	rerrstr(b, sizeof b);
	bool w2 = strcmp(b, "w:-7:x") == 0;
	b[0] = 0;
	errstr(b, sizeof b);
	bool w3 = strcmp(b, "w:-7:x") == 0;
	b[0] = 0;
	errstr(b, sizeof b);
	bool w4 = b[0] == 0;
	check(w1 && w2 && w3 && w4, "werrstr formats, persists, then consumes");

	werrstr("0123456789abcdef");
	char sm[8];
	for(int i = 0; i < 8; i++)
		sm[i] = 0;
	er = errstr(sm, 8);
	check(er == 0 && strlen(sm) == 7 && strcmp(sm, "0123456") == 0,
		"errstr truncates and NUL-terminates");
	char nx[ERRMAX];
	nx[0] = 0;
	errstr(nx, sizeof nx);
	check(nx[0] == 0, "truncated errstr still consumes error");

	werrstr("%s", "\xc3\xa9x");
	char u[3] = { 0, 0, 0 };
	er = errstr(u, 3);
	check(er == 0 && (unsigned char)u[0] == 0xc3
		&& (unsigned char)u[1] == 0xa9 && u[2] == 0,
		"errstr truncates at UTF-8 boundary");
	nx[0] = 0;
	errstr(nx, sizeof nx);

	werrstr("%s", "\xc3\xa9x");
	char ru[3] = { 0, 0, 0 };
	rerrstr(ru, sizeof ru);
	char rfull[ERRMAX];
	rfull[0] = 0;
	rerrstr(rfull, sizeof rfull);
	check(strcmp(ru, "\xc3\xa9") == 0
		&& strcmp(rfull, "\xc3\xa9x") == 0,
		"rerrstr truncates at UTF-8 boundary without consuming");
	clear_err();

	clear_err();
	werrstr("real");
	char sw[ERRMAX];
	strcpy(sw, "injected");
	er = errstr(sw, sizeof sw);
	bool s1 = er == 0 && strcmp(sw, "real") == 0;
	char tmp[ERRMAX];
	tmp[0] = 0;
	errstr(tmp, sizeof tmp);
	bool s2 = strcmp(tmp, "injected") == 0;
	tmp[0] = 0;
	errstr(tmp, sizeof tmp);
	bool s3 = tmp[0] == 0;
	check(s1 && s2 && s3, "errstr swaps caller buffer with error buffer");

	clear_err();
	b[0] = 0;
	er = errstr(b, 0);
	check(er < 0 && err_has("bad arg"),
		"errstr nbuf=0 fails with bad arg error");
	clear_err();
}

static constexpr int NWORK = 4;
static constexpr int EROUNDS = 250;
static Thread err_threads[NWORK];
static int err_ready, err_go;
static volatile int err_bad;
static thread_local int err_tls;

static void err_fail()
{
	__atomic_fetch_add(&err_bad, 1, __ATOMIC_SEQ_CST);
}

static void err_worker(Thread *t)
{
	char init[ERRMAX];
	init[0] = 0;
	errstr(init, sizeof init);
	if(init[0] != 0)
		err_fail();
	if(err_tls != 0)
		err_fail();
	err_tls = 100 + t->id;
	if(err_tls != 100 + t->id)
		err_fail();
	release(&err_ready);
	acquire(&err_go);
	for(int i = 0; i < EROUNDS; i++){
		char want[40];
		snprintf(want, sizeof want, "t%d-i%d", t->id, i);
		werrstr("%s", want);
		char a[ERRMAX], b[ERRMAX], c[ERRMAX], d[ERRMAX];
		a[0] = 0;
		rerrstr(a, sizeof a);
		if(strcmp(a, want) != 0)
			err_fail();
		b[0] = 0;
		rerrstr(b, sizeof b);
		if(strcmp(b, want) != 0)
			err_fail();
		c[0] = 0;
		errstr(c, sizeof c);
		if(strcmp(c, want) != 0)
			err_fail();
		d[0] = 0;
		errstr(d, sizeof d);
		if(d[0] != 0)
			err_fail();
	}
}

static void thread_error_test()
{
	clear_err();
	err_bad = 0;
	err_ready = err_go = 0;
	werrstr("main-err");
	for(int i = 0; i < NWORK; i++){
		err_threads[i].id = i;
		start(&err_threads[i], err_worker);
	}
	for(int i = 0; i < NWORK; i++)
		acquire(&err_ready);
	for(int i = 0; i < NWORK; i++)
		release(&err_go);
	char b[ERRMAX];
	for(int i = 0; i < EROUNDS; i++){
		b[0] = 0;
		rerrstr(b, sizeof b);
		if(strcmp(b, "main-err") != 0)
			err_fail();
	}
	b[0] = 0;
	errstr(b, sizeof b);
	if(strcmp(b, "main-err") != 0)
		err_fail();
	b[0] = 0;
	errstr(b, sizeof b);
	if(b[0] != 0)
		err_fail();
	for(int i = 0; i < NWORK; i++)
		acquire(&err_threads[i].done);
	check(err_bad == 0,
		"error buffers and thread_local isolated across 4 threads");
	clear_err();
}

static void env_regressions()
{
	clear_err();
	const char *bad[] = { "", ".", "..", "a/b", "/", "x/y/z" };
	bool bad_ok = true;
	for(const char *n : bad){
		clear_err();
		char *v = getenv(n);
		if(v != nullptr || !err_has("bad env name"))
			bad_ok = false;
		if(v)
			free(v);
	}
	clear_err();
	char *nv = getenv(nullptr);
	if(nv != nullptr || !err_has("bad env name"))
		bad_ok = false;
	if(nv)
		free(nv);
	char name95[96], name94[95];
	for(int i = 0; i < 95; i++)
		name95[i] = 'a';
	name95[95] = 0;
	for(int i = 0; i < 94; i++)
		name94[i] = 'b';
	name94[94] = 0;
	clear_err();
	nv = getenv(name95);
	if(nv != nullptr || !err_has("bad env name"))
		bad_ok = false;
	if(nv)
		free(nv);
	clear_err();
	nv = getenv(name94);
	if(nv != nullptr || err_has("bad env name"))
		bad_ok = false;
	if(nv)
		free(nv);
	check(bad_ok, "getenv rejects empty, dot, slash and >=95-byte names");
	clear_err();

	bool putbad = true;
	for(const char *n : bad){
		clear_err();
		if(putenv(n, "v") != -1 || !err_has("bad env name"))
			putbad = false;
	}
	check(putbad, "putenv rejects invalid names and sets error");
	clear_err();

	bool basic = putenv("g9m23_a", "abcdef") == 0;
	char *v1 = getenv("g9m23_a");
	char *v2 = getenv("g9m23_a");
	check(basic && v1 && v2 && strcmp(v1, "abcdef") == 0
		&& strcmp(v2, "abcdef") == 0 && v1 != v2,
		"putenv/getenv round-trip returns fresh allocations");
	if(v1)
		v1[0] = 'X';
	char *v3 = getenv("g9m23_a");
	check(v3 && strcmp(v3, "abcdef") == 0,
		"getenv result is caller-owned and independent");
	free(v1);
	free(v2);
	free(v3);

	bool empt = putenv("g9m23_b", "") == 0;
	char *ve = getenv("g9m23_b");
	check(empt && ve != nullptr && ve[0] == 0 && strlen(ve) == 0,
		"empty environment value returns non-null empty string");
	free(ve);

	putenv("g9m23_a", "abcdef");
	putenv("g9m23_a", "xy");
	char *vo = getenv("g9m23_a");
	check(vo && strcmp(vo, "xy") == 0,
		"putenv overwrites and truncates an existing value");
	free(vo);

	char longval[301];
	for(int i = 0; i < 300; i++)
		longval[i] = (char)('A' + i % 26);
	longval[300] = 0;
	bool longput = putenv("g9m23_long", longval) == 0;
	char *vl = getenv("g9m23_long");
	check(longput && vl && strlen(vl) == 300
		&& memcmp(vl, longval, 300) == 0,
		"getenv grows past initial buffer for long values");
	free(vl);

	char raw[5] = { 'a', 0, 'b', 0, 0 };
	int fd = create("/env/g9m23_nul", P9_OWRITE | P9_OCEXEC, 0664);
	bool rawok = fd >= 0 && write(fd, raw, sizeof raw) == (long)sizeof raw;
	if(fd >= 0)
		close(fd);
	char *vn = getenv("g9m23_nul");
	check(rawok && vn && strcmp(vn, "a b") == 0 && strlen(vn) == 3,
		"getenv strips trailing NULs and maps embedded NULs to spaces");
	free(vn);

	clear_err();
	char *vm = getenv("g9m23_missing_unique");
	check(vm == nullptr
		&& err_has("file does not exist: '/env/g9m23_missing_unique'")
		&& !err_has("bad env name"),
		"missing environment name returns null and preserves open error");
	if(vm)
		free(vm);
	clear_err();
}

static bool pattern_ok(const unsigned char *p, usize n, int id, int r)
{
	for(usize i = 0; i < n; i++)
		if(p[i] != (unsigned char)(id * 37 + r * 53 + i * 11 + 1))
			return false;
	return true;
}

static void fill_pattern(unsigned char *p, usize n, int id, int r)
{
	for(usize i = 0; i < n; i++)
		p[i] = (unsigned char)(id * 37 + r * 53 + i * 11 + 1);
}

static void allocator_regressions()
{
	usize sizes[] = { 0, 1, 15, 16, 17, 31, 32, 33, 100, 1000,
		2048, 2049, 4096, 10000, 100000 };
	bool sizes_ok = true;
	for(usize i = 0; i < sizeof sizes / sizeof sizes[0]; i++){
		unsigned char *p = (unsigned char *)malloc(sizes[i]);
		if(!aligned16(p)){
			sizes_ok = false;
			continue;
		}
		if(sizes[i] == 1){
			p[0] = (unsigned char)(i + 1);
			if(p[0] != (unsigned char)(i + 1))
				sizes_ok = false;
		}else if(sizes[i] > 1){
			p[0] = (unsigned char)(i + 1);
			p[sizes[i] - 1] = (unsigned char)(i + 0x80);
			if(p[0] != (unsigned char)(i + 1)
				|| p[sizes[i] - 1] != (unsigned char)(i + 0x80))
				sizes_ok = false;
		}else{
			p[0] = 0x5a;
		}
		free(p);
	}
	check(sizes_ok, "malloc sizes, zero block, alignment, read/write");

	unsigned char *p = (unsigned char *)malloc(64);
	fill_pattern(p, 64, 7, 9);
	free(p);
	unsigned char *q = (unsigned char *)malloc(64);
	check(q == p && aligned16(q), "same-size malloc reuses freed block");
	free(q);

	unsigned char *c = (unsigned char *)calloc(37, 11);
	bool czero = c != nullptr;
	if(c)
		for(usize i = 0; i < 37 * 11; i++)
			if(c[i] != 0)
				czero = false;
	if(c){
		memset(c, 0xee, 37 * 11);
		free(c);
	}
	unsigned char *c2 = (unsigned char *)calloc(37, 11);
	czero = czero && aligned16(c2);
	if(c2)
		for(usize i = 0; i < 37 * 11; i++)
			if(c2[i] != 0)
				czero = false;
	free(c2);
	check(czero, "calloc checks overflow-free product and zeroes memory");

	void *z = malloc(0);
	void *cz = calloc(0, 17);
	check(aligned16(z) && aligned16(cz), "malloc(0)/calloc(0,n) non-null");
	free(z);
	free(cz);

	clear_err();
	void *ov = calloc((usize)-1 / 2 + 1, 2);
	check(ov == nullptr && err_has("overflow"),
		"calloc multiplication overflow returns null with error");
	clear_err();
	void *huge = malloc((usize)-1);
	check(huge == nullptr && err_has("out of memory"),
		"malloc impossible size returns null with error");
	clear_err();

	unsigned char *r = (unsigned char *)malloc(32);
	fill_pattern(r, 32, 3, 4);
	unsigned char *r2 = (unsigned char *)realloc(r, 120);
	bool grow = aligned16(r2) && pattern_ok(r2, 32, 3, 4);
	if(r2){
		for(usize i = 32; i < 120; i++)
			r2[i] = 0xa5;
	}
	unsigned char *r3 = (unsigned char *)realloc(r2, 100);
	bool same = r3 == r2 && pattern_ok(r3, 32, 3, 4);
	unsigned char *r4 = (unsigned char *)realloc(r3, 3000);
	bool big = aligned16(r4) && pattern_ok(r4, 32, 3, 4);
	check(grow && same && big, "realloc preserves data while growing/shrinking");
	free(r4);

	unsigned char *z0 = (unsigned char *)malloc(32);
	z0[0] = 0x77;
	void *zr = realloc(z0, 0);
	void *zn = realloc(nullptr, 0);
	void *zm = realloc(nullptr, 48);
	check(zr == nullptr && zn == nullptr && aligned16(zm),
		"realloc(ptr,0), realloc(null,0), realloc(null,n)");
	free(zm);

	unsigned char *rf = (unsigned char *)malloc(64);
	fill_pattern(rf, 64, 5, 6);
	clear_err();
	void *rbad = realloc(rf, (usize)-1);
	bool preserve = rbad == nullptr && pattern_ok(rf, 64, 5, 6)
		&& err_has("out of memory");
	check(preserve, "failed realloc leaves original block intact");
	free(rf);
	clear_err();

	clear_err();
	free(nullptr);
	check(!err_has("invalid pointer"), "free(NULL) is a no-op");
	clear_err();
	int local;
	free(&local);
	check(err_has("invalid pointer"),
		"free of stack pointer is ignored with error");
	clear_err();

	unsigned char *ip = (unsigned char *)malloc(64);
	fill_pattern(ip, 64, 8, 2);
	clear_err();
	free(ip + 1);
	bool interior_err = err_has("invalid pointer");
	bool interior_intact = pattern_ok(ip, 64, 8, 2);
	free(ip);
	check(interior_err && interior_intact,
		"free of interior pointer ignored; live block intact");
	clear_err();

	unsigned char *dp = (unsigned char *)malloc(64);
	free(dp);
	clear_err();
	free(dp);
	bool double_err = err_has("invalid pointer");
	clear_err();
	unsigned char *after = (unsigned char *)malloc(16);
	check(double_err && aligned16(after),
		"double free ignored; allocator still services malloc");
	free(after);
	clear_err();
}

static constexpr int AROUNDS = 100;
static Thread alloc_threads[NWORK];
static int alloc_ready, alloc_go;
static volatile int alloc_bad;

static void alloc_fail()
{
	__atomic_fetch_add(&alloc_bad, 1, __ATOMIC_SEQ_CST);
}

static void alloc_worker(Thread *t)
{
	release(&alloc_ready);
	acquire(&alloc_go);
	for(int r = 0; r < AROUNDS; r++){
		usize sz = 1 + ((usize)(r * 97 + t->id * 131) % 6000);
		unsigned char *p = (unsigned char *)malloc(sz);
		if(!aligned16(p)){
			alloc_fail();
			if(p)
				free(p);
			return;
		}
		usize checkn = sz < 64 ? sz : 64;
		fill_pattern(p, checkn, t->id, r);
		if(!pattern_ok(p, checkn, t->id, r)){
			alloc_fail();
			free(p);
			return;
		}
		usize nsz = 1 + ((usize)(r * 193 + t->id * 17) % 5000);
		unsigned char *np = (unsigned char *)realloc(p, nsz);
		if(!aligned16(np)){
			alloc_fail();
			if(np)
				free(np);
			else
				free(p);
			return;
		}
		usize keep = checkn < nsz ? checkn : nsz;
		if(!pattern_ok(np, keep, t->id, r))
			alloc_fail();
		np[nsz - 1] = 0x5a;
		if(np[nsz - 1] != 0x5a)
			alloc_fail();
		free(np);
		if((r & 7) == 0){
			unsigned char *cc = (unsigned char *)calloc(16, 9);
			if(!cc)
				alloc_fail();
			else{
				for(usize i = 0; i < 144; i++)
					if(cc[i] != 0)
						alloc_fail();
				free(cc);
			}
		}
	}
}

static void allocator_thread_test()
{
	alloc_bad = 0;
	alloc_ready = alloc_go = 0;
	for(int i = 0; i < NWORK; i++){
		alloc_threads[i].id = i;
		start(&alloc_threads[i], alloc_worker);
	}
	for(int i = 0; i < NWORK; i++)
		acquire(&alloc_ready);
	for(int i = 0; i < NWORK; i++)
		release(&alloc_go);
	for(int r = 0; r < AROUNDS; r++){
		usize sz = 1 + ((usize)(r * 61) % 4000);
		unsigned char *p = (unsigned char *)malloc(sz);
		if(!aligned16(p)){
			alloc_fail();
			if(p)
				free(p);
			continue;
		}
		usize n = sz < 48 ? sz : 48;
		fill_pattern(p, n, 99, r);
		if(!pattern_ok(p, n, 99, r))
			alloc_fail();
		free(p);
	}
	for(int i = 0; i < NWORK; i++)
		acquire(&alloc_threads[i].done);
	check(alloc_bad == 0,
		"allocator thread safety: 4 threads + main malloc/realloc/calloc/free");
}

static void page_regression()
{
	constexpr usize MB = 1UL << 20;
	unsigned char *hold = (unsigned char *)malloc(10000);
	if(hold)
		hold[0] = 0x42;
	void *gc = pages.map(MB, MB);
	bool gcok = gc != nullptr && ((usize)gc % MB) == 0;
	if(gcok && hold){
		usize gp = (usize)gc, hp = (usize)hold;
		if(!(gp + MB <= hp || hp + 10000 <= gp))
			gcok = false;
	}
	bool zero = gc != nullptr;
	if(gc){
		unsigned long *gw = (unsigned long *)gc;
		for(usize i = 0; i < MB / sizeof *gw; i += PAGE / sizeof *gw)
			if(gw[i] != 0)
				zero = false;
	}
	if(gc){
		char *g = (char *)gc;
		g[PAGE] = 1;
		bool d = pages.decommit(g + PAGE, PAGE);
		check(gcok && zero && d && g[PAGE] == 0,
			"direct M2.0 page map/decommit beside malloc heap");
		pages.unmap(gc, MB);
	}else
		check(false, "direct M2.0 page map/decommit beside malloc heap");
	if(hold)
		free(hold);
	check(pages.map(2048 * MB, PAGE) == nullptr,
		"M2.0 oversized page map still returns null");
}

static void format_regressions()
{
	char b[256];
	int r;

	r = snprintf(b, sizeof b, "%d %i %u %o %x %X", -42, 42,
		4000000000u, 493u, 255u, 255u);
	check(r == (int)strlen("-42 42 4000000000 755 ff FF")
		&& strcmp(b, "-42 42 4000000000 755 ff FF") == 0,
		"snprintf signed/unsigned decimal, octal, hex");

	r = snprintf(b, sizeof b, "[%5d][%-5d][%05d][%+d][% d]",
		42, 42, 42, 42, 42);
	check(r == (int)strlen("[   42][42   ][00042][+42][ 42]")
		&& strcmp(b, "[   42][42   ][00042][+42][ 42]") == 0,
		"printf width, left-justify, zero, plus, space flags");

	r = snprintf(b, sizeof b, "[%.5d][%.0d][%8.3d][%-6.2u]",
		42, 0, 7, 9u);
	check(r == (int)strlen("[00042][][     007][09    ]")
		&& strcmp(b, "[00042][][     007][09    ]") == 0,
		"printf precision, precision zero, combined width");

	r = snprintf(b, sizeof b, "[%*d][%-*d][%.*s][%*d]",
		6, 7, 6, 8, 3, "abcdef", -5, 7);
	check(r == (int)strlen("[     7][8     ][abc][7    ]")
		&& strcmp(b, "[     7][8     ][abc][7    ]") == 0,
		"printf star width/precision and negative width");

	r = snprintf(b, sizeof b, "%hhd %hd %ld %lld %zu %td %jd",
		-5, -12345, 1234567890123L, 9223372036854775807LL,
		(usize)123456789u, (long)-77, 123456789012345LL);
	check(r == (int)strlen("-5 -12345 1234567890123 9223372036854775807 123456789 -77 123456789012345")
		&& strcmp(b, "-5 -12345 1234567890123 9223372036854775807 123456789 -77 123456789012345") == 0,
		"printf integer length modifiers hh/h/l/ll/z/t/j");

	r = snprintf(b, sizeof b, "%#x %#X %#o %#.0o %#x",
		255u, 255u, 8u, 0u, 0u);
	check(r == (int)strlen("0xff 0XFF 010 0 0")
		&& strcmp(b, "0xff 0XFF 010 0 0") == 0,
		"printf alternate form for hex and octal");

	r = snprintf(b, sizeof b, "[%5c][%-3c][%.3s][%6.2s][%s]",
		'A', 'B', "abcdef", "xyz", nullptr);
	check(r == (int)strlen("[    A][B  ][abc][    xy][(null)]")
		&& strcmp(b, "[    A][B  ][abc][    xy][(null)]") == 0,
		"printf char/string padding, precision, null string");

	r = snprintf(b, sizeof b, "%p %p", nullptr,
		(void *)(usize)0x1234abcdUL);
	check(r == (int)strlen("0x0 0x1234abcd")
		&& strcmp(b, "0x0 0x1234abcd") == 0,
		"printf pointer formatting");

	char sentinel[8];
	memset(sentinel, 'X', sizeof sentinel);
	r = snprintf(sentinel, 4, "abcdef");
	bool t1 = r == 6 && sentinel[0] == 'a' && sentinel[1] == 'b'
		&& sentinel[2] == 'c' && sentinel[3] == 0;
	memset(sentinel, 'X', sizeof sentinel);
	r = snprintf(sentinel, 1, "abcdef");
	bool t2 = r == 6 && sentinel[0] == 0;
	r = snprintf(nullptr, 0, "abcdef");
	bool t3 = r == 6;
	r = call_vsnprintf(b, 10, "vsn:%d", 314);
	bool t4 = r == 7 && strcmp(b, "vsn:314") == 0;
	check(t1 && t2 && t3 && t4,
		"snprintf truncation, return count, size 0, vsnprintf");

	r = sprintf(b, "spr:%d:%s", 123, "ok");
	check(r == (int)strlen("spr:123:ok") && strcmp(b, "spr:123:ok") == 0,
		"sprintf writes and returns length");

	char z[8];
	memset(z, 'X', sizeof z);
	r = snprintf(z, sizeof z, "A%cB", 0);
	check(r == 3 && z[0] == 'A' && z[1] == 0 && z[2] == 'B'
		&& z[3] == 0, "printf %c emits embedded NUL and terminates");

	int touched = 0x1234;
	r = snprintf(b, sizeof b, "%q|%n|%f|%10q|%%|end%", &touched);
	const char *msgs = "%q|%n|%f|%10q|%|end%";
	check(r == (int)strlen(msgs) && strcmp(b, msgs) == 0
		&& touched == 0x1234,
		"malformed/unsupported specifiers emit verbatim, %n inert");

	memset(b, 'X', sizeof b);
	r = snprintf(b, 8, "%100000d", 5);
	bool pad1 = r == 100000 && b[7] == 0;
	for(int i = 0; i < 7; i++)
		if(b[i] != ' ')
			pad1 = false;
	int rpad = snprintf(nullptr, 0, "%*d", 100000, 5);
	check(pad1 && rpad == 100000,
		"huge width truncates efficiently with exact return count");

	int fd = create("/tmp/m2d-fmt-test", P9_OWRITE | P9_OCEXEC, 0666);
	FILE f;
	f.fd = fd;
	int fw = fd >= 0 ? fprintf(&f, "fd:%05d:%-4s:%#x\n",
		42, "ab", 255u) : -1;
	int vw = fd >= 0 ? call_vfprintf(&f, "vf:%lld:%.3s\n",
		1234567890123LL, "abcdef") : -1;
	if(fd >= 0)
		close(fd);
	char out[128];
	memset(out, 0, sizeof out);
	fd = open("/tmp/m2d-fmt-test", P9_OREAD);
	long got = fd >= 0 ? read(fd, out, sizeof out - 1) : -1;
	if(fd >= 0)
		close(fd);
	const char *expect = "fd:00042:ab  :0xff\nvf:1234567890123:abc\n";
	bool fok = fw == (int)strlen("fd:00042:ab  :0xff\n")
		&& vw == (int)strlen("vf:1234567890123:abc\n")
		&& got == (long)strlen(expect) && strcmp(out, expect) == 0;
	FILE ro;
	ro.fd = -1;
	bool badf = fprintf(&ro, "x") < 0 && fprintf(nullptr, "x") < 0;
	check(fok && badf, "fprintf/vfprintf to fd and write-failure path");

	int pr = printf("M2.3 printf console check: %d %s\n", 7, "ok");
	int vr = call_vprintf("M2.3 vprintf console check: %u\n", 9u);
	check(pr == (int)strlen("M2.3 printf console check: 7 ok\n")
		&& vr == (int)strlen("M2.3 vprintf console check: 9\n"),
		"printf and vprintf write to fd 1 and return length");
}

extern "C" void cmain(int argc, char **argv)
{
	set_self(&mainthread);

	bool argok = argc == 3 && argv != nullptr;
	check(argok, "argc passed from 9front process stack");
	check(argok && argv[0] != nullptr && strlen(argv[0]) > 0,
		"argv[0] is the program path");
	check(argok && argv[1] != nullptr && argv[2] != nullptr
		&& argv[argc] == nullptr && strcmp(argv[2], "7") == 0,
		"argv strings and terminating null");
	if(!argok || argv[1] == nullptr || argv[2] == nullptr){
		say("M2.3 FAIL\n");
		die("m2.3 failed: arguments");
		return;
	}

	crash_init();
	string_regressions();
	file_regressions(argv[1]);
	error_regressions();
	thread_error_test();
	env_regressions();
	allocator_regressions();
	allocator_thread_test();
	page_regression();
	format_regressions();
	check(keep_data == 1, "initialised data segment");

	say(fails ? "M2.3 FAIL\n" : "M2.3 PASS\n");
	die(fails ? "m2.3 failed" : nullptr);
}

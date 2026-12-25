/*
 * Page allocator for SpiderMonkey's GC on stock 9front.
 * The arena is the BSS segment grown with brk, so every process in the
 * rfork group sees it, including growth after the fork. segfree releases
 * memory; a freed page reads as zero when touched again.
 * Include after ../m1/rt.h.
 */
enum { BRK = 24, SEGFREE = 32 };
constexpr unsigned long PAGE = 4096, MAXPAGES = 1UL << 18;	/* 1 GiB of addresses */

extern "C" char end[];

struct Pages {
	Mutex mu;
	unsigned long base, brk;	/* bytes */
	unsigned long used[MAXPAGES / 64];

	bool busy(unsigned long i) { return used[i/64] >> (i%64) & 1; }
	void mark(unsigned long i, unsigned long n, bool b)
	{
		for(; n > 0; i++, n--){
			if(b) used[i/64] |= 1UL << (i%64);
			else used[i/64] &= ~(1UL << (i%64));
		}
	}

	/* len: non-zero multiple of PAGE; align: power of two >= PAGE */
	void *map(unsigned long len, unsigned long align)
	{
		if(len == 0 || len % PAGE || align < PAGE || (align & (align-1))
		|| len / PAGE > MAXPAGES)
			return nullptr;
		unsigned long n = len / PAGE, found = 0;
		mu.lock();
		if(base == 0)
			base = brk = ((unsigned long)end + (1UL<<20) - 1) & ~((1UL<<20) - 1);
		for(unsigned long a = (base + align - 1) & ~(align - 1);
		    (a - base)/PAGE + n <= MAXPAGES; ){
			unsigned long i = (a - base) / PAGE, k = 0;
			while(k < n && !busy(i + k))
				k++;
			if(k == n){
				if(a + len > brk){
					if(sys4(BRK, a + len, 0, 0, 0) < 0)
						break;	/* out of memory */
					brk = a + len;
				}
				mark(i, n, true);
				found = a;
				break;
			}
			a = (base + (i + k + 1)*PAGE + align - 1) & ~(align - 1);
		}
		mu.unlock();
		return (void *)found;
	}

	/* Give the memory back but keep the addresses (MarkPagesUnusedHard). */
	bool decommit(void *p, unsigned long len)
	{
		return sys4(SEGFREE, (long)p, len, 0, 0) >= 0;
	}

	void unmap(void *p, unsigned long len)
	{
		if(!decommit(p, len))
			die("segfree failed");
		mu.lock();
		mark(((unsigned long)p - base) / PAGE, len / PAGE, false);
		mu.unlock();
	}
};
static Pages pages;

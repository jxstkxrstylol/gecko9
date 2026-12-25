extern "C" int r12_survives(const char *);
extern "C" long sys4(long, long, long, long, long);
extern "C" void (*__init_array_start[])();
extern "C" void (*__init_array_end[])();

enum { EXITS = 8, PWRITE = 51 };

static void say(const char *s)
{
	long n = 0;
	while(s[n]) n++;
	sys4(PWRITE, 1, (long)s, n, -1);
}

static int order;
struct Ctor {
	int seen;
	Ctor() { seen = ++order; }
	virtual int value() { return seen; }
};
static Ctor first, second;

volatile int initdata = 1234;
static volatile char zeroed[3 << 20];	/* larger than one 2MB page */

static int fails;
static void check(bool ok, const char *name)
{
	say(ok ? "ok   " : "FAIL ");
	say(name);
	say("\n");
	fails += !ok;
}

extern "C" void cmain()
{
	for(auto f = __init_array_start; f < __init_array_end; f++)
		(*f)();

	Ctor *volatile p = &second;
	check(order == 2 && first.value() == 1, "static constructors, in order");
	check(p->value() == 2, "virtual call");
	check(initdata == 1234, "initialised data");
	check(zeroed[0] == 0 && zeroed[sizeof zeroed - 1] == 0, "bss is zero");
	zeroed[sizeof zeroed - 1] = 7;
	check(zeroed[sizeof zeroed - 1] == 7, "bss is writable");

	check(r12_survives(""), "r12 survives a syscall");

	say(fails ? "M0 FAIL\n" : "M0 PASS\n");
	sys4(EXITS, fails ? (long)"m0 failed" : 0, 0, 0, 0);
	__builtin_trap();
}

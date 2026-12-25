/* M2.1: native argc/argv, string/memory primitives and file I/O for the shell. */
#include "libc.h"

static volatile int keep_data = 1;	/* keep a non-empty data segment */
static int fails;

static void check(bool ok, const char *name)
{
	say(ok ? "ok   " : "FAIL ");
	say(name);
	say("\n");
	if(!ok)
		fails++;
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

extern "C" void cmain(int argc, char **argv)
{
	check(argc == 3, "argc passed from 9front process stack");
	check(argc == 3 && argv[0] != nullptr && strlen(argv[0]) > 0,
		"argv[0] is the program path");
	check(argc == 3 && argv[1] != nullptr && argv[2] != nullptr
		&& argv[argc] == nullptr && strcmp(argv[2], "7") == 0,
		"argv strings and terminating null");
	if(argc != 3 || argv[1] == nullptr || argv[2] == nullptr){
		say("m2.1 failed: arguments\n");
		die("m2.1 failed: arguments");
	}

	char a[32], b[32];
	strcpy(a, "gecko9");
	check(strcmp(a, "gecko9") == 0 && strncmp(a, "geck", 4) == 0
		&& strlen(a) == 6 && strcmp("abc", "abd") < 0,
		"strlen/strcmp/strncmp/strcpy");
	memset(a, 'x', 16);
	check(memcmp(a, "xxxxxxxxxxxxxxxx", 16) == 0, "memset/memcmp");
	strcpy(b, "abcdefghijklmnop");
	memmove(b + 4, b, 8);	/* overlapping forward destination */
	check(memcmp(b, "abcdabcdefghmnop", 17) == 0, "memmove overlap");
	memcpy(a, b + 8, 8);
	check(memcmp(a, "efghmnop", 8) == 0, "memcpy");

	const char payload[] = "gecko9\0m2b\nfile payload";
	const usize plen = sizeof payload - 1;
	int fd = create(argv[1], OWRITE, 0666);
	check(fd >= 0, "create file at argv[1]");
	check(fd >= 0 && write_all(fd, payload, plen) == (long)plen,
		"write binary payload");
	if(fd >= 0)
		close(fd);

	char buf[64];
	memset(buf, 0, sizeof buf);
	fd = open(argv[1], OREAD);
	check(fd >= 0, "open argv[1] for reading");
	long got = fd >= 0 ? read(fd, buf, sizeof buf) : -1;
	check(got == (long)plen && memcmp(buf, payload, plen) == 0,
		"read returns identical payload");
	if(fd >= 0)
		close(fd);

	fd = open(argv[1], OREAD);
	long pos = fd >= 0 ? seek(fd, 8, 0) : -1;
	char tail[8];
	usize tlen = plen - 8;
	if(fd >= 0 && pos == 8 && read(fd, tail, tlen) == (long)tlen)
		check(memcmp(tail, payload + 8, tlen) == 0, "seek to offset 8");
	else
		check(false, "seek to offset 8");
	if(fd >= 0)
		close(fd);

	check(open("/tmp/m2b-no-such-file", OREAD) < 0,
		"open missing file returns -1");
	check(keep_data == 1, "initialised data segment");
	say(fails ? "M2.1 FAIL\n" : "M2.1 PASS\n");
	die(fails ? "m2.1 failed" : nullptr);
}

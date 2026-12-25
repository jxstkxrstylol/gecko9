#include "libc.h"

/* The compiler runs with -fno-builtin; these are the only definitions. */
extern "C" void *memcpy(void *dst, const void *src, usize n)
{
	unsigned char *d = (unsigned char *)dst;
	const unsigned char *s = (const unsigned char *)src;
	for(usize i = 0; i < n; i++)
		d[i] = s[i];
	return dst;
}

extern "C" void *memmove(void *dst, const void *src, usize n)
{
	unsigned char *d = (unsigned char *)dst;
	const unsigned char *s = (const unsigned char *)src;
	if(d < s){
		for(usize i = 0; i < n; i++)
			d[i] = s[i];
	}else if(d > s){
		for(usize i = n; i > 0; i--)
			d[i - 1] = s[i - 1];
	}
	return dst;
}

extern "C" void *memset(void *dst, int c, usize n)
{
	unsigned char *d = (unsigned char *)dst;
	for(usize i = 0; i < n; i++)
		d[i] = (unsigned char)c;
	return dst;
}

extern "C" int memcmp(const void *a, const void *b, usize n)
{
	const unsigned char *x = (const unsigned char *)a;
	const unsigned char *y = (const unsigned char *)b;
	for(usize i = 0; i < n; i++){
		if(x[i] != y[i])
			return x[i] < y[i] ? -1 : 1;
	}
	return 0;
}

extern "C" usize strlen(const char *s)
{
	usize n = 0;
	while(s[n])
		n++;
	return n;
}

extern "C" int strcmp(const char *a, const char *b)
{
	while(*a && *a == *b){
		a++;
		b++;
	}
	return (unsigned char)*a < (unsigned char)*b ? -1 :
		(unsigned char)*a > (unsigned char)*b;
}

extern "C" int strncmp(const char *a, const char *b, usize n)
{
	for(usize i = 0; i < n; i++){
		unsigned char x = (unsigned char)a[i], y = (unsigned char)b[i];
		if(x != y)
			return x < y ? -1 : 1;
		if(x == 0)
			break;
	}
	return 0;
}

extern "C" char *strcpy(char *dst, const char *src)
{
	char *r = dst;
	while((*dst++ = *src++) != 0)
		;
	return r;
}

extern "C" int open(const char *path, int mode)
{
	return (int)sys4(SYSCALL_OPEN, (long)path, mode, 0, 0);
}

extern "C" int create(const char *path, int mode, int perm)
{
	return (int)sys4(SYSCALL_CREATE, (long)path, mode, perm, 0);
}

extern "C" long read(int fd, void *buf, usize n)
{
	return sys4(SYSCALL_READ, fd, (long)buf, (long)n, 0);
}

extern "C" long write(int fd, const void *buf, usize n)
{
	return sys4(SYSCALL_WRITE, fd, (long)buf, (long)n, 0);
}

extern "C" int close(int fd)
{
	return (int)sys4(SYSCALL_CLOSE, fd, 0, 0, 0);
}

extern "C" long seek(int fd, long off, int whence)
{
	/* 9front SEEK (39) returns the new offset through its first argument. */
	long long pos = -1;
	long r = sys4(SYSCALL_SEEK, (long)&pos, fd, off, whence);
	return r < 0 ? -1 : (long)pos;
}

extern "C" long say(const char *s)
{
	usize n = strlen(s);
	return write(1, s, n);
}

extern "C" void die(const char *msg)
{
	if(msg)
		say(msg);
	/* 9front exits(status) takes one string: nil means success. */
	sys4(SYSCALL_EXITS, (long)msg, 0, 0, 0);
	for(;;)
		;
}

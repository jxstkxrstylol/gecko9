/* Minimal freestanding runtime slice for the 9front SpiderMonkey shell. */
#pragma once
typedef unsigned long usize;

enum {
	SYSCALL_EXITS = 8,
	SYSCALL_CLOSE = 4,
	SYSCALL_OPEN = 14,
	SYSCALL_READ = 15,
	SYSCALL_WRITE = 20,
	SYSCALL_CREATE = 22,
	SYSCALL_SEEK = 39,
	PWRITE = 51,
	OREAD = 0,
	OWRITE = 1,
	ORDWR = 2,
	OTRUNC = 0x10,
};

extern "C" long sys4(long n, long a, long b, long c, long d);

extern "C" void *memcpy(void *dst, const void *src, usize n);
extern "C" void *memmove(void *dst, const void *src, usize n);
extern "C" void *memset(void *dst, int c, usize n);
extern "C" int memcmp(const void *a, const void *b, usize n);
extern "C" usize strlen(const char *s);
extern "C" int strcmp(const char *a, const char *b);
extern "C" int strncmp(const char *a, const char *b, usize n);
extern "C" char *strcpy(char *dst, const char *src);

extern "C" int open(const char *path, int mode);
extern "C" int create(const char *path, int mode, int perm);
extern "C" long read(int fd, void *buf, usize n);
extern "C" long write(int fd, const void *buf, usize n);
extern "C" int close(int fd);
extern "C" long seek(int fd, long off, int whence);

extern "C" void die(const char *msg);
extern "C" long say(const char *s);

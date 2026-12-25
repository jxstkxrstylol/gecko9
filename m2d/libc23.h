/* M2.3 runtime APIs layered over the M2.2 native 9front ABI. */
#pragma once

typedef unsigned long usize;
typedef __builtin_va_list va_list;

enum { ERRMAX = 128 };
enum { P9_OREAD = 0, P9_OWRITE = 1, P9_OCEXEC = 32 };

extern "C" {
	/* M2.1 primitives, supplied by m2b/libc.cc. */
	void *memcpy(void *dst, const void *src, usize n);
	void *memmove(void *dst, const void *src, usize n);
	void *memset(void *dst, int c, usize n);
	int memcmp(const void *a, const void *b, usize n);
	usize strlen(const char *s);
	int strcmp(const char *a, const char *b);
	int strncmp(const char *a, const char *b, usize n);
	char *strcpy(char *dst, const char *src);
	int open(const char *path, int mode);
	int create(const char *path, int mode, int perm);
	long read(int fd, void *buf, usize n);
	long write(int fd, const void *buf, usize n);
	int close(int fd);
	long seek(int fd, long off, int whence);

	/* 9front error-string state, one kernel error buffer per rfork Proc. */
	int errstr(char *buf, unsigned nbuf);
	void rerrstr(char *buf, unsigned nbuf);
	void werrstr(const char *fmt, ...);

	/* Allocator over m2/pages.h. */
	void *malloc(usize size);
	void free(void *p);
	void *calloc(usize n, usize size);
	void *realloc(void *p, usize size);

	/* Native /env access. */
	char *getenv(const char *name);
	int putenv(const char *name, const char *val);

	/* Formatted output; unsupported conversions are emitted verbatim. */
	typedef struct M23File FILE;
	struct M23File { int fd; };
	extern FILE *stdin;
	extern FILE *stdout;
	extern FILE *stderr;

	int printf(const char *fmt, ...);
	int fprintf(FILE *stream, const char *fmt, ...);
	int sprintf(char *buf, const char *fmt, ...);
	int snprintf(char *buf, usize size, const char *fmt, ...);
	int vprintf(const char *fmt, va_list ap);
	int vfprintf(FILE *stream, const char *fmt, va_list ap);
	int vsnprintf(char *buf, usize size, const char *fmt, va_list ap);
}

/* APE (POSIX layer): errno and select() across rfork(RFMEM) procs. pcc apesel.c -l9 */
#define _POSIX_SOURCE
#define _BSD_EXTENSION
#define _PLAN9_SOURCE
#include <u.h>
#include <lib9.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/time.h>
#include <select.h>


static int
poll1(int fd)
{
	fd_set r;
	struct timeval tv;

	FD_ZERO(&r);
	FD_SET(fd, &r);
	tv.tv_sec = 0;
	tv.tv_usec = 200000;
	return select(fd+1, &r, 0, 0, &tv);
}

int
main(void)
{
	int p[2];

	pipe(p);
	errno = 0;
	if(rfork(RFPROC|RFMEM) == 0){
		close(1000);	/* sets errno in the child */
		printf("A child errno after bad close: %d\n", errno);
		printf("B child select (first use in program) = %d\n", poll1(p[0]));
		fflush(stdout);
		sleep(5);
		_exit(0);
	}
	sleep(2);	/* rendezvous would hang: the child left our group */
	printf("A parent errno: %d\n", errno);
	printf("C parent now calls select on the same fd...\n");
	fflush(stdout);
	printf("C parent select = %d\n", poll1(p[0]));
	return 0;
}

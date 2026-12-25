#include <u.h>
#include <libc.h>

void regs(uvlong*);
void setfs(void);

void
main(void)
{
	uvlong r[5];
	Waitmsg *w;

	regs(r);
	print("A after syscall (set 1111 2222 3333 4444 5555): bx=%llux r12=%llux r13=%llux r14=%llux r15=%llux\n",
		r[0], r[1], r[2], r[3], r[4]);
	if(fork() == 0){
		setfs();
		print("B wrfsbase executed\n");
		exits(nil);
	}
	w = wait();
	if(w->msg[0])
		print("B wrfsbase: DIED %s\n", w->msg);
	exits(nil);
}

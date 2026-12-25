CLANGXX ?= clang++
FLAGS = -O2 -Wall -Wextra -ffreestanding -fno-pic -fno-exceptions -fno-rtti -fno-stack-protector -fno-threadsafe-statics -fno-use-cxa-atexit -fcf-protection=none -mno-red-zone -fno-builtin -mgeneral-regs-only -femulated-tls

# The supplied m2a binary is kept untouched; rebuilds go to m2a-rebuilt.
all: m2a-rebuilt
m2a-rebuilt: m2a.cc pages.h ../m1src/rt.h ../m1src/crt0.s plan9.ld
	$(CLANGXX) $(FLAGS) -nostdlib -static -no-pie -Wl,-T,plan9.ld,-z,max-page-size=0x1000,--build-id=none -o m2a-rebuilt.elf ../m1src/crt0.s m2a.cc
	python3 ../m0/elf2aout.py m2a-rebuilt.elf $@
hostrun: hostrun.c
	$(CC) -O2 -Wall -Wextra -o $@ hostrun.c
test: m2a-rebuilt hostrun
	./hostrun m2a-rebuilt
clean:
	rm -f m2a-rebuilt m2a-rebuilt.elf hostrun

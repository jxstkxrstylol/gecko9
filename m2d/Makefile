CLANGXX ?= clang++
FLAGS = -O2 -Wall -Wextra -ffreestanding -fno-pic -fno-exceptions -fno-rtti -fno-stack-protector -fno-threadsafe-statics -fno-use-cxa-atexit -fcf-protection=none -mno-red-zone -fno-builtin -fno-vectorize -fno-slp-vectorize -mgeneral-regs-only -femulated-tls

all: m2d
m2d: m2d.cc format.cc libc23.h ../m2c/crt0.s ../m2b/libc.cc ../m1src/rt.h ../m2/pages.h ../m2c/plan9.ld
	$(CLANGXX) $(FLAGS) -nostdlib -static -no-pie -Wl,-T,../m2c/plan9.ld,-z,max-page-size=0x1000,--build-id=none -o m2d.elf ../m2c/crt0.s ../m2b/libc.cc format.cc m2d.cc
	python3 ../m0/elf2aout.py m2d.elf $@
clean:
	rm -f m2d m2d.elf

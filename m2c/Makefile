CLANGXX ?= clang++
FLAGS = -O2 -Wall -Wextra -ffreestanding -fno-pic -fno-exceptions -fno-rtti -fno-stack-protector -fno-threadsafe-statics -fno-use-cxa-atexit -fcf-protection=none -mno-red-zone -fno-builtin -fno-vectorize -fno-slp-vectorize -mgeneral-regs-only -femulated-tls

all: m2c
m2c: crt0.s m2c.cc ../m1src/rt.h ../m2b/libc.cc ../m2b/libc.h ../m2/pages.h plan9.ld
	$(CLANGXX) $(FLAGS) -nostdlib -static -no-pie -Wl,-T,plan9.ld,-z,max-page-size=0x1000,--build-id=none -o m2c.elf crt0.s ../m2b/libc.cc m2c.cc
	python3 ../m0/elf2aout.py m2c.elf $@
clean:
	rm -f m2c m2c.elf

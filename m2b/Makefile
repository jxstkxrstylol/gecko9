CLANGXX ?= clang++
FLAGS = -O2 -Wall -Wextra -ffreestanding -fno-pic -fno-exceptions -fno-rtti -fno-stack-protector -fno-threadsafe-statics -fno-use-cxa-atexit -fcf-protection=none -mno-red-zone -fno-builtin -mgeneral-regs-only -femulated-tls

all: m2b
m2b: start_args.s libc.cc libc.h m2b.cc plan9.ld
	$(CLANGXX) $(FLAGS) -nostdlib -static -Wl,-T,plan9.ld,-z,max-page-size=0x1000,--build-id=none -o m2b.elf start_args.s libc.cc m2b.cc
	python3 ../m0/elf2aout.py m2b.elf $@
clean:
	rm -f m2b m2b.elf

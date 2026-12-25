CXX ?= g++
CLANGXX ?= clang++
CXXFLAGS = -O2 -Wall -Wextra -ffreestanding -fno-pic -fno-exceptions -fno-rtti -fno-stack-protector -fno-threadsafe-statics -fno-use-cxa-atexit -fcf-protection=none -mno-red-zone
all: m1 m12 m13
m1.elf: crt0.s m1.cc ../m0/plan9.ld
	$(CXX) $(CXXFLAGS) -nostdlib -static -no-pie -Wl,-T,../m0/plan9.ld,-z,max-page-size=0x1000,--build-id=none -o $@ crt0.s m1.cc
m1: m1.elf
	python3 ../m0/elf2aout.py m1.elf m1
test: m1 m12
	$(MAKE) -C ../m0 hostrun
	../m0/hostrun m1
	../m0/hostrun m12
m12.elf: crt0.s m12.cc rt.h ../m0/plan9.ld
	$(CLANGXX) $(CXXFLAGS) -femulated-tls -fno-builtin -fno-vectorize -fno-slp-vectorize -nostdlib -static -no-pie -Wl,-T,../m0/plan9.ld,-z,max-page-size=0x1000,--build-id=none -o $@ crt0.s m12.cc
m12: m12.elf
	python3 ../m0/elf2aout.py m12.elf m12
m13.elf: crt0.s m13.cc rt.h ../m0/plan9.ld
	$(CLANGXX) $(CXXFLAGS) -femulated-tls -fno-builtin -mgeneral-regs-only -nostdlib -static -no-pie -Wl,-T,../m0/plan9.ld,-z,max-page-size=0x1000,--build-id=none -o $@ crt0.s m13.cc
m13: m13.elf
	python3 ../m0/elf2aout.py m13.elf m13
clean:
	rm -f m13 m13.elf m1 m1.elf m12 m12.elf

CXX ?= g++
CXXFLAGS = -O2 -Wall -Wextra -ffreestanding -fno-pic -fno-exceptions -fno-rtti -fno-stack-protector -fno-threadsafe-statics -fno-use-cxa-atexit -fcf-protection=none -mno-red-zone
all: m0
m0.elf: crt0.s m0.cc plan9.ld
	$(CXX) $(CXXFLAGS) -nostdlib -static -no-pie -Wl,-T,plan9.ld,-z,max-page-size=0x1000,--build-id=none -o $@ crt0.s m0.cc
m0: m0.elf elf2aout.py
	python3 elf2aout.py m0.elf m0
hostrun: hostrun.c
	$(CC) -O2 -Wall -Wextra -o $@ hostrun.c
test: m0 hostrun
	./hostrun m0
clean:
	rm -f m0 m0.elf hostrun

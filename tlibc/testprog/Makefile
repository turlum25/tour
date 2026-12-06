CC = gcc
LD = ld

CFLAGS = -m32 -ffreestanding -fno-pic -fno-pie -fno-stack-protector
LDFLAGS = -m elf_i386 -T linker.ld

all: test.elf

main.o: main.c
	$(CC) $(CFLAGS) -c main.c -o main.o

test.elf: main.o linker.ld
	$(LD) $(LDFLAGS) main.o -o test.elf

clean:
	rm -f main.o test.elf

.PHONY: all clean

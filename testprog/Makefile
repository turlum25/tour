# vars for toolchain
ASM = nasm
LD = ld

TARGET = program.elf

SRC = main.asm
OBJ = main.o

all: $(TARGET)

$(TARGET): $(OBJ)
	$(LD) -m elf_i386 -T linker.ld $(OBJ) -o $(TARGET)

$(OBJ): $(SRC)
	$(ASM) -f elf32 $(SRC) -o $(OBJ)

clean:
	rm -f $(OBJ) $(TARGET)
# i cooked here, now i dont understand 50% of it f**k...


.PHONY: all clean

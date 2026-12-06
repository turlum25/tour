CC = gcc
LD = ld
NASM = nasm
OBJCOPY = objcopy

OBJ_DIR = objects
QEMU = qemu-system-i386

LIBGCC = $(shell $(CC) -m32 -print-libgcc-file-name)

CFLAGS = -m32 -march=i486 -ffreestanding -O0 \
         -fno-pic -fno-pie -fno-stack-protector \
         -fno-builtin \
         -DCONFIG_USE_DEFAULT_CFG=1 \
         -DCONFIG_HAVE_OWN_ERRNO=1 \
         -DCONFIG_DEBUG_PRINTF=0 \
         -DCONFIG_DEBUG_ASSERT=0 \
         -DCONFIG_JOURNALING_ENABLE=0 \
         -I. \
         -Iheaders \
         -Idrivers/cpu/headers \
         -Idrivers/disk/ext4/include \
         -Iwasm/source \
         -Iwasm/include

WASM_CFLAGS = -m32 -march=i486 -mno-sse -mno-mmx \
              -ffreestanding -O2 \
              -fno-pic -fno-pie -fno-stack-protector \
              -fno-builtin \
              -Dd_m3HasWASI=0 \
              -Dd_m3HasPosixHost=0 \
              -Dd_m3LogOutput=0 \
              -Dd_m3SkipStackCheck=1 \
              -I. -Iwasm/source -Iwasm/include

LWEXT4_SRC = $(wildcard drivers/disk/ext4/src/*.c)
LWEXT4_OBJ = $(patsubst %.c,$(OBJ_DIR)/%.o,$(LWEXT4_SRC))

WASM_SRCS = \
    wasm/source/m3_bind.c \
    wasm/source/m3_code.c \
    wasm/source/m3_compile.c \
    wasm/source/m3_core.c \
    wasm/source/m3_deterministic.c \
    wasm/source/m3_env.c \
    wasm/source/m3_exec.c \
    wasm/source/m3_function.c \
    wasm/source/m3_info.c \
    wasm/source/m3_module.c \
    wasm/source/m3_parse.c \
    wasm/source/m3_snapshot.c \
    wasm/source/m3_validate.c \
    wasm/source/m3_xxh64.c

WASM_OBJ = $(patsubst %.c,$(OBJ_DIR)/%.o,$(WASM_SRCS))

C_SRCS = \
    main.c \
    vga.c \
    font.c \
    io.c \
    string.c \
    runtime.c \
    multiboot.c \
    drivers/ata.c \
    drivers/pci.c \
    drivers/ps2.c \
    drivers/sleep/sleep.c \
    elf/elf32.c \
    fs/fat16.c \
    fs/mbr.c \
    fs/vfs.c \
    idt/idt.c \
    initramfs.c \
    interrupts/pic.c \
    mm/heap.c \
    mm/paging.c \
    mm/pmm.c \
    syscalls/syscall.c 

OBJ = $(patsubst %.c,$(OBJ_DIR)/%.o,$(C_SRCS)) \
      $(LWEXT4_OBJ) \
      $(WASM_OBJ) \
      $(OBJ_DIR)/multiboot_asm.o \
      $(OBJ_DIR)/idt/idt_asm.o

.DEFAULT_GOAL := all

.PHONY: all clean legacy-iso grub run rundisk grub-rundisk makedisk

all: legacy-iso

$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)

$(OBJ_DIR)/%.o: %.c
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR)/wasm/source/%.o: wasm/source/%.c
	mkdir -p $(dir $@)
	$(CC) $(WASM_CFLAGS) -c $< -o $@

$(OBJ_DIR)/multiboot_asm.o: multiboot.asm | $(OBJ_DIR)
	$(NASM) -f elf32 $< -o $@

objects/idt/idt_asm.o: idt/idt_asm.asm
	mkdir -p objects/idt
	nasm -f elf32 $< -o $@

boot.bin: boot.asm
	$(NASM) -f bin $< -o $@

kernel.elf: $(OBJ) linker.ld
	$(LD) -m elf_i386 -T linker.ld --build-id=none \
		$(OBJ) $(LIBGCC) -o $@

main.bin: kernel.elf
	$(OBJCOPY) -O binary $< $@

tour.img: boot.bin main.bin
	cat boot.bin main.bin > $@
	truncate -s 1474560 $@

legacy-iso: tour.img
	mkdir -p iso_legacy
	cp tour.img iso_legacy/tour.img
	xorriso -as mkisofs -o tour.iso -volid TOUR \
		-b tour.img -c boot.catalog -boot-load-size 4 iso_legacy
	rm -rf iso_legacy

grub: tour.img kernel.elf boot/grub/grub.cfg
	mkdir -p iso_grub/boot/grub
	cp tour.img iso_grub/
	cp kernel.elf iso_grub/kernel.elf
	cp boot/grub/grub.cfg iso_grub/boot/grub/grub.cfg
	grub-mkrescue -volid "TOUR (GRUB)" -o tour-grub.iso iso_grub \
		-eltorito-alt-boot -eltorito-platform x86 \
		-b /tour.img -boot-load-size 4
	rm -rf iso_grub

run: grub
	$(QEMU) -cpu 486 -m 16M -cdrom tour-grub.iso

rundisk: grub
	$(QEMU) -cpu 486 -m 16M -cdrom tour.iso \
		-device ahci,id=ahci \
		-drive format=raw,file=disk.img,if=none,id=sata_disk \
		-device ide-hd,bus=ahci.0,drive=sata_disk -boot d

grub-rundisk: grub
	$(QEMU) -cpu 486 -m 16M -cdrom tour-grub.iso \
		-device ahci,id=ahci \
		-drive format=raw,file=disk.img,if=none,id=sata_disk \
		-device ide-hd,bus=ahci.0,drive=sata_disk -boot d

makedisk:
	dd if=/dev/zero of=disk.img bs=1M count=512
	sfdisk disk.img <<< "label: dos"
	sfdisk disk.img <<< ",,L,*"
	mkfs.ext2 -F -E offset=1048576 disk.img

clean:
	rm -rf $(OBJ_DIR) *.bin *.elf *.img *.iso iso_legacy/ iso_grub/

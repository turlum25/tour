CC = gcc
LD = ld
NASM = nasm
OBJCOPY = objcopy

OBJ_DIR = objects
KERNEL_ELF = kernel.elf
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

# This is a networking stack, not a 64-sector bootloader magic trick.
LWIP_DIR = net/lwip/src
LWIP_SRCS = $(wildcard $(LWIP_DIR)/core/*.c) $(wildcard $(LWIP_DIR)/core/ipv4/*.c) $(wildcard $(LWIP_DIR)/core/ipv6/*.c) $(LWIP_DIR)/netif/ethernet.c $(wildcard $(LWIP_DIR)/apps/altcp_tls/*.c)
CFLAGS += -Inet/port -I$(LWIP_DIR)/include
ifeq ($(TOUR_SOCKETS),1)
OBJ_DIR = objects-v10-sockets
KERNEL_ELF = kernel-sockets.elf
KERNEL_LINK_GUARD = net/socket_port/kernel-limit.ld
KERNEL_LINK_FLAGS = -T $(KERNEL_LINK_GUARD)
CFLAGS += -DTOUR_SOCKET_PREVIEW
LWIP_SRCS += $(wildcard $(LWIP_DIR)/api/*.c)
SOCKET_SRCS = net/socket_port/sys_arch.c net/socket_port/selftest.c net/socket_port/user_net.c
ifeq ($(TOUR_CURL),1)
OBJ_DIR = objects-v10-curl
KERNEL_ELF = kernel-curl.elf
CURL_DIR = net/vendor/curl-8.24.0
include $(CURL_DIR)/lib/Makefile.inc
CURL_SRCS = $(addprefix $(CURL_DIR)/lib/,$(CSOURCES)) net/curl_port/platform.c net/curl_port/command.c net/curl_port/file_output.c
CFLAGS += -DTOUR_CURL_PREVIEW
CURL_CFLAGS = -Inet/curl_port/include -I$(CURL_DIR)/include -I$(CURL_DIR)/lib -DTOUR_BUILD_LIBCURL -DCURL_STATICLIB -DHAVE_CONFIG_H
endif
endif
LWIP_CFLAGS = -Inet/port/libc
MBEDTLS_DIR = net/mbedtls
MBEDTLS_SRCS = $(sort $(wildcard $(MBEDTLS_DIR)/library/*.c))
MBEDTLS_OBJ = $(patsubst %.c,$(OBJ_DIR)/%.o,$(MBEDTLS_SRCS))
MBEDTLS_LIB = $(OBJ_DIR)/net/libmbedtls-tour.a
MBEDTLS_CFLAGS = -Inet/tls_port -Inet/port/libc -I$(MBEDTLS_DIR)/include \
    -I$(MBEDTLS_DIR)/library -DMBEDTLS_USER_CONFIG_FILE='"tour_mbedtls_config.h"' \
    -U__linux__ -U__linux -Ulinux -U__unix__ -U__unix -Uunix

LWEXT4_SRC = $(wildcard drivers/disk/ext4/src/*.c)
LWEXT4_OBJ = $(patsubst %.c,$(OBJ_DIR)/%.o,$(LWEXT4_SRC))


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
    drivers/usb.c \
    drivers/net/rtl8139.c \
    net/network.c \
    net/http_stream.c \
    $(SOCKET_SRCS) \
    $(CURL_SRCS) \
    net/tls.c \
    net/entropy.c \
    net/tls_port/platform.c \
    net/port/platform.c \
    $(LWIP_SRCS) \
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
    syscalls/syscall.c\
    system/task.c 

OBJ = $(patsubst %.c,$(OBJ_DIR)/%.o,$(C_SRCS)) \
      $(LWEXT4_OBJ) \
      $(WASM_OBJ) \
      $(OBJ_DIR)/multiboot_asm.o \
      $(OBJ_DIR)/idt/idt_asm.o \
      $(OBJ_DIR)/system/task_asm.o


.DEFAULT_GOAL := all

.PHONY: all clean legacy-iso grub run rundisk grub-rundisk makedisk

all: grub-net

.PHONY: grub-net run-net
grub-net: kernel.elf boot/grub/grub.cfg
	mkdir -p iso_net/boot/grub
	cp kernel.elf iso_net/kernel.elf
	cp boot/grub/grub.cfg iso_net/boot/grub/grub.cfg
	grub-mkrescue -o tour-net.iso iso_net
	rm -rf iso_net

run-net: grub-net
	$(QEMU) -cpu 486 -m 64M -cdrom tour-net.iso -netdev user,id=net0 -device rtl8139,netdev=net0

$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)

$(patsubst %.c,$(OBJ_DIR)/%.o,$(LWIP_SRCS) net/network.c net/tls.c net/port/platform.c): CFLAGS += $(LWIP_CFLAGS)

$(MBEDTLS_OBJ) $(OBJ_DIR)/net/tls.o $(OBJ_DIR)/net/tls_port/platform.o: CFLAGS += $(MBEDTLS_CFLAGS) -O2

$(MBEDTLS_OBJ) $(OBJ_DIR)/net/tls.o $(OBJ_DIR)/net/tls_port/platform.o: net/tls_port/tour_mbedtls_config.h $(MBEDTLS_DIR)/include/mbedtls/ssl.h
$(OBJ_DIR)/net/tls.o: net/tls_roots.h

$(MBEDTLS_LIB): $(MBEDTLS_OBJ)
	@test -n "$(MBEDTLS_OBJ)" || { echo 'Missing Mbed TLS; run prepare-tls.sh'; exit 1; }
	mkdir -p $(dir $@)
	$(AR) rcs $@ $(MBEDTLS_OBJ)

$(OBJ_DIR)/%.o: %.c
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR)/multiboot_asm.o: multiboot.asm | $(OBJ_DIR)
	$(NASM) -f elf32 $< -o $@

$(OBJ_DIR)/idt/idt_asm.o: idt/idt_asm.asm
	mkdir -p $(dir $@)
	$(NASM) -f elf32 $< -o $@

$(OBJ_DIR)/system/task_asm.o: system/task_asm.asm
	mkdir -p $(dir $@)
	$(NASM) -f elf32 $< -o $@


boot.bin: boot.asm
	$(NASM) -f bin $< -o $@

$(KERNEL_ELF): $(LWIP_DIR)/include/lwip/init.h $(OBJ) $(MBEDTLS_LIB) linker.ld $(KERNEL_LINK_GUARD)
	$(LD) -m elf_i386 -T linker.ld $(KERNEL_LINK_FLAGS) --build-id=none \
		$(OBJ) $(MBEDTLS_LIB) $(LIBGCC) -o $@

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

TOUR_ALTCP_OBJ = $(patsubst %.c,$(OBJ_DIR)/%.o,$(wildcard $(LWIP_DIR)/apps/altcp_tls/*.c))
$(TOUR_ALTCP_OBJ) $(patsubst %.c,$(OBJ_DIR)/%.o,$(wildcard $(LWIP_DIR)/core/altcp*.c)): CFLAGS += $(MBEDTLS_CFLAGS) -O2
$(TOUR_ALTCP_OBJ): net/port/lwipopts.h net/tls_port/tour_mbedtls_config.h

$(patsubst %.c,$(OBJ_DIR)/%.o,$(LWIP_SRCS) net/network.c net/tls.c net/port/platform.c drivers/net/rtl8139.c): net/port/lwipopts.h

CFLAGS += -MMD -MP
-include $(OBJ:.o=.d) $(MBEDTLS_OBJ:.o=.d)

# TOUR v9 streaming dependencies
$(OBJ_DIR)/net/http_stream.o: CFLAGS += $(LWIP_CFLAGS)
$(OBJ_DIR)/net/http_stream.o $(OBJ_DIR)/net/network.o $(OBJ_DIR)/net/tls.o: net/http_stream.h

$(patsubst %.c,$(OBJ_DIR)/%.o,$(SOCKET_SRCS)): CFLAGS += $(LWIP_CFLAGS)
ifeq ($(TOUR_SOCKETS),1)
$(OBJ_DIR)/$(LWIP_DIR)/core/netif.o: CFLAGS += -include lwip/tcpip.h
endif

ifeq ($(TOUR_CURL),1)
$(patsubst %.c,$(OBJ_DIR)/%.o,$(CURL_SRCS)): CFLAGS += $(CURL_CFLAGS) $(MBEDTLS_CFLAGS) -Os
$(patsubst %.c,$(OBJ_DIR)/%.o,$(addprefix $(CURL_DIR)/lib/,$(CSOURCES))): CFLAGS += -DBUILDING_LIBCURL
$(OBJ_DIR)/net/curl_port/command.o: net/tls_roots.h
endif

ifeq ($(TOUR_CURL),1)
# dont compile all the hot paths at fucking O0
$(OBJ_DIR)/runtime.o $(OBJ_DIR)/mm/heap.o $(OBJ_DIR)/net/port/platform.o $(OBJ_DIR)/net/network.o $(OBJ_DIR)/drivers/net/rtl8139.o $(patsubst %.c,$(OBJ_DIR)/%.o,$(LWIP_SRCS) $(SOCKET_SRCS)): CFLAGS += -O2
$(OBJ_DIR)/runtime.o $(OBJ_DIR)/mm/heap.o $(OBJ_DIR)/net/port/platform.o $(OBJ_DIR)/net/network.o $(OBJ_DIR)/drivers/net/rtl8139.o $(patsubst %.c,$(OBJ_DIR)/%.o,$(LWIP_SRCS) $(SOCKET_SRCS)): Makefile
$(OBJ_DIR)/vga.o $(LWEXT4_OBJ): CFLAGS += -O2

endif
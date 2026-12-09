// found this driver in some reddit forum

#ifndef NVME_H
#define NVME_H

#include <stdint.h>
#include <stddef.h>

#define NVME_QDEPTH       16
#define NVME_PAGE_SIZE    4096
#define NVME_WAIT_LIMIT   10000000u

#define NVME_CLASS        0x01
#define NVME_SUBCLASS     0x08
#define NVME_PROGIF       0x02

#define NVME_OP_CREATE_SQ  0x01
#define NVME_OP_CREATE_CQ  0x05
#define NVME_OP_IDENTIFY   0x06

#define NVME_OP_WRITE      0x01
#define NVME_OP_READ       0x02

#define NVME_REG_CAP       0x00
#define NVME_REG_VS        0x08
#define NVME_REG_INTMS     0x0C
#define NVME_REG_CC        0x14
#define NVME_REG_CSTS      0x1C
#define NVME_REG_AQA       0x24
#define NVME_REG_ASQ       0x28
#define NVME_REG_ACQ       0x30
#define NVME_REG_DBS       0x1000

#define NVME_CC_EN         (1u << 0)
#define NVME_CSTS_RDY      (1u << 0)
#define NVME_CSTS_CFS      (1u << 1)

#define NVME_PCI_ADDR      0xCF8
#define NVME_PCI_DATA      0xCFC

struct nvme_queue {
    volatile uint32_t *sq;
    volatile uint32_t *cq;

    uint32_t sq_tail;
    uint32_t cq_head;
    uint32_t phase;

    uint32_t sq_db;
    uint32_t cq_db;
};

static struct {
    int ready;
    int busy;

    volatile uint8_t *regs;

    uint64_t capacity;
    uint32_t block_size;

    uint32_t dstrd;
    uint16_t cid;

    struct nvme_queue admin;
    struct nvme_queue io;
} nvme;

static uint32_t nvme_admin_sq[NVME_QDEPTH * 16]
    __attribute__((aligned(4096)));

static uint32_t nvme_admin_cq[NVME_QDEPTH * 4]
    __attribute__((aligned(4096)));

static uint32_t nvme_io_sq[NVME_QDEPTH * 16]
    __attribute__((aligned(4096)));

static uint32_t nvme_io_cq[NVME_QDEPTH * 4]
    __attribute__((aligned(4096)));

static uint8_t nvme_bounce[NVME_PAGE_SIZE]
    __attribute__((aligned(4096)));

static uint8_t nvme_identify_buffer[NVME_PAGE_SIZE]
    __attribute__((aligned(4096)));

static void nvme_memset(void *dst, uint8_t value, size_t size)
{
    uint8_t *p = (uint8_t *)dst;

    for (size_t i = 0; i < size; i++) {
        p[i] = value;
    }
}

static void nvme_memcpy(void *dst, const void *src, size_t size)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;

    for (size_t i = 0; i < size; i++) {
        d[i] = s[i];
    }
}

static inline void nvme_outb(uint16_t port, uint8_t value)
{
    __asm__ volatile(
        "outb %0, %1"
        :
        : "a"(value), "Nd"(port)
    );
}

static inline void nvme_outl(uint16_t port, uint32_t value)
{
    __asm__ volatile(
        "outl %0, %1"
        :
        : "a"(value), "Nd"(port)
    );
}

static inline uint32_t nvme_inl(uint16_t port)
{
    uint32_t value;

    __asm__ volatile(
        "inl %1, %0"
        : "=a"(value)
        : "Nd"(port)
    );

    return value;
}

static uint32_t nvme_pci_read32(
    uint8_t bus,
    uint8_t device,
    uint8_t function,
    uint8_t offset
)
{
    uint32_t address =
        0x80000000u |
        ((uint32_t)bus << 16) |
        ((uint32_t)device << 11) |
        ((uint32_t)function << 8) |
        (offset & 0xFC);

    nvme_outl(NVME_PCI_ADDR, address);

    return nvme_inl(NVME_PCI_DATA);
}

static uint16_t nvme_pci_read16(
    uint8_t bus,
    uint8_t device,
    uint8_t function,
    uint8_t offset
)
{
    uint32_t value = nvme_pci_read32(
        bus, device, function, offset
    );

    return (uint16_t)(value >> ((offset & 2) * 8));
}

static void nvme_pci_write16(
    uint8_t bus,
    uint8_t device,
    uint8_t function,
    uint8_t offset,
    uint16_t value
)
{
    uint32_t old = nvme_pci_read32(
        bus, device, function, offset
    );

    uint32_t shift = (offset & 2) * 8;

    old &= ~(0xFFFFu << shift);
    old |= (uint32_t)value << shift;

    uint32_t address =
        0x80000000u |
        ((uint32_t)bus << 16) |
        ((uint32_t)device << 11) |
        ((uint32_t)function << 8) |
        (offset & 0xFC);

    nvme_outl(NVME_PCI_ADDR, address);
    nvme_outl(NVME_PCI_DATA, old);
}

static int nvme_find_controller(
    uint8_t *out_bus,
    uint8_t *out_device,
    uint8_t *out_function
)
{
    for (uint32_t bus = 0; bus < 256; bus++) {
        for (uint32_t dev = 0; dev < 32; dev++) {

            uint16_t vendor = nvme_pci_read16(
                bus, dev, 0, 0x00
            );

            if (vendor == 0xFFFF) {
                continue;
            }

            uint8_t header = (uint8_t)(
                nvme_pci_read32(bus, dev, 0, 0x0C) >> 16
            );

            uint32_t functions = (header & 0x80) ? 8 : 1;

            for (uint32_t fn = 0; fn < functions; fn++) {

                uint32_t classreg = nvme_pci_read32(
                    bus, dev, fn, 0x08
                );

                uint8_t progif = (classreg >> 8) & 0xFF;
                uint8_t subclass = (classreg >> 16) & 0xFF;
                uint8_t classcode = (classreg >> 24) & 0xFF;

                if (classcode == NVME_CLASS &&
                    subclass == NVME_SUBCLASS &&
                    progif == NVME_PROGIF) {

                    *out_bus = bus;
                    *out_device = dev;
                    *out_function = fn;

                    return 0;
                }
            }
        }
    }

    return -1;
}

static inline uint32_t nvme_mmio_read32(uint32_t offset)
{
    return *(volatile uint32_t *)(nvme.regs + offset);
}

static inline void nvme_mmio_write32(
    uint32_t offset,
    uint32_t value
)
{
    *(volatile uint32_t *)(nvme.regs + offset) = value;
}

static void nvme_mmio_write64(
    uint32_t offset,
    uint64_t value
)
{
    nvme_mmio_write32(offset, (uint32_t)value);

    nvme_mmio_write32(
        offset + 4,
        (uint32_t)(value >> 32)
    );
}

static uint64_t nvme_mmio_read64(uint32_t offset)
{
    uint32_t low = nvme_mmio_read32(offset);
    uint32_t high = nvme_mmio_read32(offset + 4);

    return ((uint64_t)high << 32) | low;
}

static void nvme_queue_setup(
    struct nvme_queue *q,
    uint32_t *sq,
    uint32_t *cq,
    uint32_t qid
)
{
    nvme_memset(sq, 0, NVME_QDEPTH * 64);
    nvme_memset(cq, 0, NVME_QDEPTH * 16);

    q->sq = sq;
    q->cq = cq;

    q->sq_tail = 0;
    q->cq_head = 0;
    q->phase = 1;

    uint32_t stride = 4u << nvme.dstrd;

    q->sq_db = NVME_REG_DBS + (2 * qid) * stride;
    q->cq_db = NVME_REG_DBS + (2 * qid + 1) * stride;
}

static int nvme_submit(
    struct nvme_queue *q,
    uint32_t command[16]
)
{
    if (nvme.busy) {
        return -1;
    }

    nvme.busy = 1;

    uint16_t cid = nvme.cid++;

    uint32_t *entry = (uint32_t *)&q->sq[q->sq_tail * 16];

    for (int i = 0; i < 16; i++) {
        entry[i] = command[i];
    }

    entry[0] &= 0x0000FFFFu;
    entry[0] |= (uint32_t)cid << 16;

    q->sq_tail = (q->sq_tail + 1) % NVME_QDEPTH;

    __asm__ volatile("" ::: "memory");

    nvme_mmio_write32(q->sq_db, q->sq_tail);

    volatile uint32_t *completion =
        &q->cq[q->cq_head * 4 + 3];

    for (uint32_t t = 0; t < NVME_WAIT_LIMIT; t++) {

        uint32_t dw3 = *completion;

        if (((dw3 >> 16) & 1) == q->phase) {

            uint16_t completed_cid = dw3 & 0xFFFF;
            uint32_t status = (dw3 >> 17) & 0x7FFF;

            if (completed_cid != cid) {
                nvme.busy = 0;
                return -1;
            }

            q->cq_head++;

            if (q->cq_head == NVME_QDEPTH) {
                q->cq_head = 0;
                q->phase ^= 1;
            }

            __asm__ volatile("" ::: "memory");

            nvme_mmio_write32(q->cq_db, q->cq_head);

            nvme.busy = 0;

            return status == 0 ? 0 : -1;
        }
    }

    nvme.busy = 0;

    return -1;
}

static int nvme_identify_namespace(void)
{
    nvme_memset(
        nvme_identify_buffer,
        0,
        sizeof(nvme_identify_buffer)
    );

    uint32_t command[16];
    nvme_memset(command, 0, sizeof(command));

    command[0] = NVME_OP_IDENTIFY;
    command[1] = 1;

    uint32_t address =
        (uint32_t)(uintptr_t)nvme_identify_buffer;

    command[6] = address;
    command[7] = 0;

    command[10] = 0;

    if (nvme_submit(&nvme.admin, command) != 0) {
        return -1;
    }

    uint8_t *data = nvme_identify_buffer;

    uint64_t nsze = *(uint64_t *)(data + 0);

    uint8_t flbas = data[26] & 0x0F;

    if (flbas >= 16 || nsze == 0) {
        return -1;
    }

    uint8_t *format = data + 128 + flbas * 4;

    uint16_t metadata_size = *(uint16_t *)format;
    uint8_t lbads = format[2];

    if (metadata_size != 0 || lbads < 9 || lbads > 12) {
        return -1;
    }

    nvme.capacity = nsze;
    nvme.block_size = 1u << lbads;

    return 0;
}

static int nvme_create_io_queues(void)
{
    nvme_queue_setup(
        &nvme.io,
        nvme_io_sq,
        nvme_io_cq,
        1
    );

    uint32_t command[16];

    nvme_memset(command, 0, sizeof(command));

    command[0] = NVME_OP_CREATE_CQ;

    command[6] = (uint32_t)(uintptr_t)nvme_io_cq;
    command[7] = 0;

    command[10] = ((NVME_QDEPTH - 1) << 16) | 1;

    command[11] = 1;

    if (nvme_submit(&nvme.admin, command) != 0) {
        return -1;
    }

    nvme_memset(command, 0, sizeof(command));

    command[0] = NVME_OP_CREATE_SQ;

    command[6] = (uint32_t)(uintptr_t)nvme_io_sq;
    command[7] = 0;

    command[10] = ((NVME_QDEPTH - 1) << 16) | 1;

    command[11] = (1u << 16) | 1;

    if (nvme_submit(&nvme.admin, command) != 0) {
        return -1;
    }

    return 0;
}

static int nvme_wait_ready(int ready)
{
    for (uint32_t t = 0; t < NVME_WAIT_LIMIT; t++) {

        uint32_t status = nvme_mmio_read32(NVME_REG_CSTS);

        if (status & NVME_CSTS_CFS) {
            return -1;
        }

        if (!!(status & NVME_CSTS_RDY) == !!ready) {
            return 0;
        }
    }

    return -1;
}

int nvme_init(void)
{
    uint8_t bus;
    uint8_t device;
    uint8_t function;

    nvme.ready = 0;
    nvme.busy = 0;

    if (nvme_find_controller(
        &bus,
        &device,
        &function
    ) != 0) {
        return -1;
    }

    uint32_t bar0 = nvme_pci_read32(
        bus, device, function, 0x10
    );

    if (bar0 == 0 || (bar0 & 1)) {
        return -1;
    }

    uint64_t bar_address = bar0 & 0xFFFFFFF0u;

    if ((bar0 & 0x06) == 0x04) {

        uint32_t bar_high = nvme_pci_read32(
            bus, device, function, 0x14
        );

        if (bar_high != 0) {
            return -1;
        }
    }

    if (bar_address == 0) {
        return -1;
    }


    nvme.regs = (volatile uint8_t *)(uintptr_t)bar_address;

    uint16_t pci_command = nvme_pci_read16(
        bus, device, function, 0x04
    );

    pci_command |= (1u << 1);
    pci_command |= (1u << 2);
    pci_command |= (1u << 10);

    nvme_pci_write16(
        bus, device, function, 0x04, pci_command
    );

    uint64_t cap = nvme_mmio_read64(NVME_REG_CAP);

    uint32_t mqes = cap & 0xFFFF;
    uint32_t dstrd = (cap >> 32) & 0xF;

    uint32_t mpsmin = (cap >> 48) & 0xF;
    uint32_t mpsmax = (cap >> 52) & 0xF;

    uint32_t css = (cap >> 37) & 0xFF;

    if (mqes < NVME_QDEPTH - 1) {
        return -1;
    }

    if (mpsmin != 0 || mpsmax < 0) {
        return -1;
    }

    if (!(css & 1)) {
        return -1;
    }

    nvme.dstrd = dstrd;

    nvme_mmio_write32(NVME_REG_CC, 0);

    if (nvme_wait_ready(0) != 0) {
        return -1;
    }

    nvme_mmio_write32(NVME_REG_INTMS, 0xFFFFFFFF);

    nvme_queue_setup(
        &nvme.admin,
        nvme_admin_sq,
        nvme_admin_cq,
        0
    );

    nvme_mmio_write32(
        NVME_REG_AQA,
        ((NVME_QDEPTH - 1) << 16) |
        (NVME_QDEPTH - 1)
    );

    nvme_mmio_write64(
        NVME_REG_ASQ,
        (uint64_t)(uintptr_t)nvme_admin_sq
    );

    nvme_mmio_write64(
        NVME_REG_ACQ,
        (uint64_t)(uintptr_t)nvme_admin_cq
    );

    uint32_t cc =
        (6u << 16) |
        (4u << 20) |
        NVME_CC_EN;

    nvme_mmio_write32(NVME_REG_CC, cc);

    if (nvme_wait_ready(1) != 0) {
        return -1;
    }

    if (nvme_identify_namespace() != 0) {
        return -1;
    }

    if (nvme_create_io_queues() != 0) {
        return -1;
    }

    nvme.ready = 1;

    return 0;
}

static int nvme_rw(
    uint64_t lba,
    uint32_t count,
    void *buffer,
    int write
)
{
    if (!nvme.ready || nvme.busy) {
        return -1;
    }

    if (count == 0) {
        return 0;
    }

    if (lba >= nvme.capacity ||
        count > nvme.capacity - lba) {
        return -1;
    }

    if (buffer == NULL) {
        return -1;
    }

    uint32_t per_command =
        NVME_PAGE_SIZE / nvme.block_size;

    uint8_t *p = (uint8_t *)buffer;

    while (count) {

        uint32_t n = count < per_command
            ? count
            : per_command;

        uint32_t bytes = n * nvme.block_size;

        if (write) {
            nvme_memcpy(
                nvme_bounce,
                p,
                bytes
            );
        }

        uint32_t command[16];

        nvme_memset(command, 0, sizeof(command));

        command[0] = write
            ? NVME_OP_WRITE
            : NVME_OP_READ;

        command[1] = 1;

        command[6] = (uint32_t)(
            (uintptr_t)nvme_bounce
        );

        command[7] = 0;

        command[10] = (uint32_t)lba;
        command[11] = (uint32_t)(lba >> 32);

        command[12] = n - 1;

        if (nvme_submit(&nvme.io, command) != 0) {
            return -1;
        }

        if (!write) {
            nvme_memcpy(
                p,
                nvme_bounce,
                bytes
            );
        }

        lba += n;
        count -= n;
        p += bytes;
    }

    return 0;
}

int nvme_read(
    uint64_t lba,
    uint32_t count,
    void *buffer
)
{
    return nvme_rw(lba, count, buffer, 0);
}

int nvme_write(
    uint64_t lba,
    uint32_t count,
    const void *buffer
)
{
    return nvme_rw(
        lba,
        count,
        (void *)(uintptr_t)buffer,
        1
    );
}

int nvme_is_ready(void)
{
    return nvme.ready;
}

uint64_t nvme_get_capacity(void)
{
    return nvme.capacity;
}

uint32_t nvme_get_block_size(void)
{
    return nvme.block_size;
}

#endif

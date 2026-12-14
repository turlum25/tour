#include "kernel.h"
#include "headers/io.h"
#include "drivers/pci.h"
#include "drivers/net/rtl8139.h"
#define RX_SIZE 32768u
/* DMA buffers live in kernel BSS, which TOUR identity maps. No malloc circus. */
static uint8_t rx[RX_SIZE + 16 + 2048] __attribute__((aligned(256)));
static uint8_t tx[4][2048] __attribute__((aligned(256)));
static uint16_t io;
static unsigned rx_pos, tx_pos;
static int ready;
static void barrier(void) { asm volatile("" ::: "memory"); }
static void configure(void) {
    outb(io+0x37, 0); // Stop the chip before rearranging its furniture.
    outw(io+0x3c, 0); // IRQs off: poll from the kernel, not from interrupt hell.
    rx_pos = tx_pos = 0;
    outl(io+0x30, (uint32_t)(uintptr_t)rx);
    for (unsigned i=0;i<4;i++) outl(io+0x20+4*i,(uint32_t)(uintptr_t)tx[i]);
    outw(io+0x38, 0xfff0);
    outw(io+0x3e, 0xffff);
    outb(io+0x37, 0x0c);
    outl(io+0x08, 0xffffffffu);
    outl(io+0x0c, 0xffffffffu);
    outl(io+0x44, 0x0000f78e); // 32k ring cause 8k isnt enough for this shit
    outl(io+0x40, 0x03000700); // Standard interframe gap and DMA burst.
}
int rtl8139_init(uint8_t mac[6]) {
    pci_device_t *d=0;
    for(unsigned i=0;i<pci_get_device_count();i++) {
        pci_device_t *p=pci_get_device(i);
        if(p && p->vendor_id==0x10ec && p->device_id==0x8139) {d=p;break;}
    }
    if(!d || !(d->bars[0]&1) || (d->bars[0]&~3u)>0xff00u || !(d->bars[0]&~3u)) return 0;
    io=(uint16_t)(d->bars[0]&~3u);
    uint16_t cmd=pci_config_read16(d->bus,d->device,d->function,4);
    pci_config_write16(d->bus,d->device,d->function,4,cmd|5u);
    outb(io+0x52,0); // Wake up, you ancient piece of silicon.
    outb(io+0x37,0x10);
    unsigned timeout=1000000;
    while((inb(io+0x37)&0x10) && timeout) --timeout;
    if(!timeout) return 0;
    for(unsigned i=0;i<6;i++) mac[i]=inb(io+i);
    configure(); ready=1; return 1;
}
int rtl8139_link(void) { return ready && !(inb(io+0x58)&4); }
int rtl8139_send(const void *frame,unsigned length) {
    if(!ready || length>1518 || length<14) return 0;
    unsigned slot=tx_pos&3;
    if(!(inl(io+0x10+4*slot)&0x2000)) return 0;
    memcpy(tx[slot],frame,length);
    if(length<60) {memset(tx[slot]+length,0,60-length);length=60;}
    barrier(); outl(io+0x10+4*slot,length); ++tx_pos; return 1;
}
int rtl8139_receive(void *frame,unsigned capacity) {
    if(!ready) return 0;
    uint16_t irq=inw(io+0x3e);
    if(irq&0x50) {configure(); return -1;} // The ring had a bad day.
    if(inb(io+0x37)&1) return 0;
    barrier();
    volatile uint8_t *h=rx+rx_pos;
    unsigned status=h[0]|(h[1]<<8), length=h[2]|(h[3]<<8);
    if(length==0xfff0) return 0;
    if(length<4 || length>1522) {configure();return -1;}
    unsigned n=length-4; // CRC is for the NIC, not lwIP.
    if((status&1) && !(status&0x3e) && n>=14 && n<=capacity) {
        for(unsigned i=0;i<n;i++) ((uint8_t*)frame)[i]=h[4+i];
    } else n=0;
    rx_pos=(rx_pos+length+4+3)&~3u; rx_pos%=RX_SIZE;
    barrier(); outw(io+0x38,(uint16_t)(rx_pos-16));
    outw(io+0x3e,irq&0x000f);
    return n?(int)n:-1;
}

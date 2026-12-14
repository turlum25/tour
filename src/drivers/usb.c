/* SPDX-License-Identifier: MIT */
/* TOUR USB 1.1: UHCI root ports and boot-protocol HID. No interrupt handler,
   hubs or generic USB class drivers yet. DMA structures live in low kernel BSS. */
#include "usb.h"
#include "pci.h"
#include "ps2.h"
#include "kernel.h"
#include "headers/io.h"
#include "drivers/sleep/sleep.h"
#include "system/task.h"

#define TERM 1u
#define QH_LINK 2u
#define ACTIVE (1u<<23)
#define LOW_SPEED (1u<<26)
#define ERRORS ((1u<<17)|(1u<<18)|(1u<<20)|(1u<<21)|(1u<<22))
#define PID_SETUP 0x2du
#define PID_IN 0x69u
#define PID_OUT 0xe1u
#define PORT_CONNECT 1u
#define PORT_ENABLE 4u
#define PORT_LOW 0x100u
#define PORT_RESET 0x200u
#define PORT_CHANGE 0xau
#define PORTS 2u

struct td {volatile uint32_t next,status,token,buffer;} __attribute__((aligned(16)));
struct qh {volatile uint32_t next,element;uint32_t pad[2];} __attribute__((aligned(16)));
struct hid {
    uint8_t address,low,ep,packet,interval,kind,toggle,pending;
    uint8_t old[8];
    uint64_t due;
};
static uint32_t frames[1024] __attribute__((aligned(4096)));
static struct qh queues[PORTS+1];
static struct td descriptors[PORTS+1];
static volatile uint8_t packets[PORTS+1][64] __attribute__((aligned(64)));
static struct hid devices[PORTS];
static uint16_t io;
static int ready;
static int32_t mouse_x,mouse_y,mouse_dx,mouse_dy;
static uint8_t mouse_buttons;
static uint32_t mouse_reports;

static void barrier(void){asm volatile("" ::: "memory");}
static uint32_t phys(const volatile void *p){return (uint32_t)(uintptr_t)p;}
static uint16_t portreg(unsigned p){return io+0x10+2*p;}
static void portwrite(unsigned p,uint16_t value){outw(portreg(p),value);}
static void stop(void){
    if(io){outw(io,0);outw(io+4,0);}
    ready=0;
}
static int wait_halted(void){
    uint64_t deadline=get_ticks()+100;
    while(!(inw(io+2)&0x20)){
        if(get_ticks()>=deadline)return 0;
        msleep(1);
    }
    return 1;
}
static unsigned actual(uint32_t st){return ((st&0x7ffu)+1u)&0x7ffu;}
static void arm(unsigned q,unsigned address,unsigned ep,unsigned low,unsigned pid,unsigned toggle,unsigned len){
    struct td *t=&descriptors[q];
    t->next=TERM;
    t->buffer=len?phys(packets[q]):0;
    t->token=pid|(address<<8)|(ep<<15)|(toggle<<19)|(((len-1u)&0x7ffu)<<21);
    t->status=ACTIVE|(3u<<27)|(low?LOW_SPEED:0)|0x7ffu;
    barrier();queues[q].element=phys(t);barrier();
}
/* Each control stage is scheduled as a single bounded TD. A timed-out active
   descriptor is never recycled while the controller could still DMA to it. */
static int packet(unsigned address,unsigned low,unsigned pid,unsigned toggle,unsigned len){
    if(!ready || len>64 || !(queues[0].element&TERM))return -1;
    arm(0,address,0,low,pid,toggle,len);
    uint64_t deadline=get_ticks()+500;
    for(;;){
        uint32_t st=descriptors[0].status;
        if(!(st&ACTIVE)){
            if(st&ERRORS){stop();return -1;}
            if(queues[0].element&TERM)return actual(st)<=len?(int)actual(st):-1;
        }
        if(get_ticks()>=deadline || (inw(io+2)&0x38)){stop();return -1;}
        msleep(1);
    }
}
static int control(unsigned address,unsigned low,unsigned mps,unsigned type,unsigned req,
                   unsigned value,unsigned index,uint8_t *dst,unsigned len){
    if(!ready || len>512 || (len && (!(type&0x80)||!dst)))return -1;
    if(mps!=8 && mps!=16 && mps!=32 && mps!=64)return -1;
    volatile uint8_t *b=packets[0];
    b[0]=type;b[1]=req;b[2]=value;b[3]=value>>8;b[4]=index;b[5]=index>>8;b[6]=len;b[7]=len>>8;
    if(packet(address,low,PID_SETUP,0,8)!=8)return -1;
    unsigned got=0,toggle=1;
    while(got<len){
        unsigned n=len-got;if(n>mps)n=mps;
        int r=packet(address,low,PID_IN,toggle,n);
        if(r<0)return -1;
        barrier();for(int i=0;i<r;i++)dst[got+i]=b[i];
        got+=(unsigned)r;toggle^=1;
        if((unsigned)r<n)break;
    }
    if(packet(address,low,(type&0x80)?PID_OUT:PID_IN,1,0)!=0)return -1;
    return (int)got;
}
static int reset_port(unsigned p){
    if(!(inw(portreg(p))&PORT_CONNECT))return 0;
    portwrite(p,PORT_RESET);msleep(55);
    portwrite(p,0);msleep(12);
    portwrite(p,PORT_CHANGE);msleep(1);
    portwrite(p,PORT_ENABLE);msleep(12);
    uint16_t s=inw(portreg(p));
    return (s&(PORT_CONNECT|PORT_ENABLE))==(PORT_CONNECT|PORT_ENABLE);
}
static int enumerate(unsigned p){
    uint8_t buf[512];unsigned address=p+1;
    if(!reset_port(p))return 0;
    unsigned low=!!(inw(portreg(p))&PORT_LOW),mps=8;
    if(control(0,low,8,0x80,6,0x100,0,buf,8)!=8 || buf[1]!=1)return 0;
    mps=buf[7];if(mps!=8 && mps!=16 && mps!=32 && mps!=64)return 0;
    if(low && mps!=8)return 0;
    if(control(0,low,mps,0,5,address,0,0,0)!=0)return 0;
    msleep(3);
    if(control(address,low,mps,0x80,6,0x100,0,buf,18)!=18 || buf[0]<18 || buf[1]!=1)return 0;
    if(control(address,low,mps,0x80,6,0x200,0,buf,9)!=9 || buf[1]!=2)return 0;
    unsigned total=buf[2]|((unsigned)buf[3]<<8);
    if(total<9 || total>sizeof(buf))return 0;
    if(control(address,low,mps,0x80,6,0x200,0,buf,total)!=(int)total)return 0;
    if(buf[1]!=2 || buf[0]<9 || !buf[5])return 0;
    unsigned config=buf[5],iface=0,kind=0,ep=0,maxpacket=0,interval=0;
    for(unsigned i=0;i+2<=total;){
        unsigned n=buf[i],type=buf[i+1];if(n<2 || n>total-i)return 0;
        if(type==4){
            kind=0;
            if(n>=9 && buf[i+3]==0 && buf[i+5]==3 && buf[i+6]==1 && (buf[i+7]==1||buf[i+7]==2)){
                iface=buf[i+2];kind=buf[i+7];
            }
        }else if(type==5 && n>=7 && kind && (buf[i+2]&0x80) && (buf[i+3]&3)==3){
            unsigned size=buf[i+4]|((unsigned)buf[i+5]<<8);
            if((buf[i+2]&15) && size>=(kind==1?8u:3u) && size<=(low?8u:64u)){
                ep=buf[i+2]&15;maxpacket=size;interval=buf[i+6];break;
            }
        }
        i+=n;
    }
    if(!ep)return 0;
    if(control(address,low,mps,0,9,config,0,0,0)!=0)return 0;
    /* Boot protocol: fixed reports; do not guess arbitrary HID report layouts. */
    if(control(address,low,mps,0x21,0x0b,0,iface,0,0)!=0)return 0;
    struct hid *d=&devices[p];d->address=address;d->low=low;d->ep=ep;d->packet=maxpacket;
    d->interval=interval?interval:1;d->kind=kind;d->due=get_ticks();
    print(kind==1?"USB keyboard ready\n":"USB mouse ready\n");return 1;
}
/* HID usage to the existing keyboard driver's Scan Code Set 1. */
static const uint8_t usage[0x64]={
 [4]=0x1e,0x30,0x2e,0x20,0x12,0x21,0x22,0x23,0x17,0x24,0x25,0x26,0x32,
 0x31,0x18,0x19,0x10,0x13,0x1f,0x14,0x16,0x2f,0x11,0x2d,0x15,0x2c,
 [30]=2,3,4,5,6,7,8,9,10,11,
 [40]=0x1c,1,0x0e,0x0f,0x39,0x0c,0x0d,0x1a,0x1b,0x2b,0x2b,0x27,0x28,0x29,0x33,0x34,0x35,0x3a,
 [58]=0x3b,0x3c,0x3d,0x3e,0x3f,0x40,0x41,0x42,0x43,0x44,0x57,0x58,
 [79]=0x4d,0x4b,0x50,0x48,
 [84]=0x35,0x37,0x4a,0x4e,0x1c,0x4f,0x50,0x51,0x4b,0x4c,0x4d,0x47,0x48,0x49,0x52,0x53
};
static void scan(uint8_t code,int ext,int release){if(!code)return;if(ext)keyboard_inject_scancode(0xe0);keyboard_inject_scancode(code|(release?0x80:0));}
static void key(uint8_t u,int release){if(u<sizeof(usage))scan(usage[u],(u>=79&&u<=82)||u==84||u==88,release);}
static void mod(unsigned i,int release){static const uint8_t codes[]={0x1d,0x2a,0x38,0x5b,0x1d,0x36,0x38,0x5c};scan(codes[i],i==3||i==4||i==6||i==7,release);}
static int has(const uint8_t *b,uint8_t u){for(unsigned i=2;i<8;i++)if(b[i]==u)return 1;return 0;}
static void keyboard_report(struct hid *d,const uint8_t *b){
    for(unsigned i=2;i<8;i++)if(b[i]>=1&&b[i]<=3)return; /* rollover */
    for(unsigned i=2;i<8;i++)if(d->old[i]&&!has(b,d->old[i]))key(d->old[i],1);
    for(unsigned i=0;i<8;i++)if((d->old[0]^b[0])&(1u<<i))mod(i,!(b[0]&(1u<<i)));
    for(unsigned i=2;i<8;i++)if(b[i]&&!has(d->old,b[i]))key(b[i],0);
    memcpy(d->old,b,8);
}
static int32_t add_clamped(int32_t n,int32_t d){n+=d;return n>1000000?1000000:n< -1000000?-1000000:n;}
static void mouse_report(const uint8_t *b){
    int32_t dx=(int8_t)b[1],dy=(int8_t)b[2];
    mouse_x=add_clamped(mouse_x,dx);mouse_y=add_clamped(mouse_y,dy);
    mouse_dx=add_clamped(mouse_dx,dx);mouse_dy=add_clamped(mouse_dy,dy);
    mouse_buttons=b[0]&7;mouse_reports++;
}
void usb_mouse_read(int32_t *dx,int32_t *dy,uint8_t *buttons){
    if(dx)*dx=mouse_dx;if(dy)*dy=mouse_dy;if(buttons)*buttons=mouse_buttons;
    mouse_dx=mouse_dy=0;
}
static void release_device(struct hid *d){
    if(d->kind==1){uint8_t blank[8]={0};keyboard_report(d,blank);}
    if(d->kind==2)mouse_buttons=0;
    d->kind=0;
}
void usb_poll(void){
    if(!ready || task_current_pid()!=0)return;
    if(inw(io+2)&0x38){stop();for(unsigned p=0;p<PORTS;p++)release_device(&devices[p]);return;}
    uint64_t now=get_ticks();
    for(unsigned p=0;p<PORTS;p++){
        unsigned q=p+1;struct hid *d=&devices[p];if(!d->kind)continue;
        if(!(inw(portreg(p))&PORT_CONNECT)){
            queues[q].element=TERM;barrier();release_device(d);continue;
        }
        if(d->pending){
            uint32_t st=descriptors[q].status;if(st&ACTIVE)continue;
            if(st&ERRORS){queues[q].element=TERM;barrier();release_device(d);continue;}
            if(!(queues[q].element&TERM))continue;
            unsigned n=actual(st);uint8_t b[8]={0};
            barrier();for(unsigned i=0;i<n&&i<8;i++)b[i]=packets[q][i];
            if(n<=d->packet){if(d->kind==1&&n>=8)keyboard_report(d,b);if(d->kind==2&&n>=3)mouse_report(b);}
            d->toggle^=1;d->pending=0;d->due=now+d->interval;
        }
        if(!d->pending&&now>=d->due){arm(q,d->address,d->ep,d->low,PID_IN,d->toggle,d->packet);d->pending=1;}
    }
}
void usb_init(void){
    if(task_current_pid()!=0)return;
    if(io){stop();if(!wait_halted()){print("USB could not stop safely\n");return;}}
    for(unsigned p=0;p<PORTS;p++)release_device(&devices[p]);
    memset(devices,0,sizeof(devices));mouse_dx=mouse_dy=mouse_x=mouse_y=0;mouse_reports=0;
    pci_device_t *dev=pci_find_device(0x0c,3,0);
    if(!dev || !(dev->bars[4]&1) || !(dev->bars[4]&~3u) || (dev->bars[4]&~3u)>0xffe0){io=0;return;}
    io=(uint16_t)(dev->bars[4]&~3u);
    uint16_t pcicmd=pci_config_read16(dev->bus,dev->device,dev->function,4);
    pci_config_write16(dev->bus,dev->device,dev->function,4,pcicmd|5u);
    pci_config_write16(dev->bus,dev->device,dev->function,0xc0,0x8f00);
    stop();if(!wait_halted()){print("USB UHCI halt failed\n");return;}
    outw(io,2);
    uint64_t deadline=get_ticks()+100;
    while(inw(io)&2){if(get_ticks()>=deadline){stop();return;}msleep(1);}
    memset(descriptors,0,sizeof(descriptors));memset((void*)packets,0,sizeof(packets));
    for(unsigned q=0;q<=PORTS;q++){queues[q].next=q<PORTS?phys(&queues[q+1])|QH_LINK:TERM;queues[q].element=TERM;}
    for(unsigned i=0;i<1024;i++)frames[i]=phys(&queues[0])|QH_LINK;
    outw(io+2,0x3f);outw(io+4,0);outw(io+6,0);outl(io+8,phys(frames));outb(io+0xc,64);
    barrier();outw(io,0xc1);ready=1;msleep(30);
    print("USB UHCI controller ready\n");
    /* Disable both ports before addressing any device at address zero. */
    for(unsigned p=0;p<PORTS;p++)portwrite(p,PORT_CHANGE);
    for(unsigned p=0;p<PORTS&&ready;p++)if(inw(portreg(p))&PORT_CONNECT){
        if(!enumerate(p)){
            portwrite(p,0);
            print("USB device unsupported or enumeration failed\n");
        }
    }
    if(!ready)print("USB enumeration stopped after controller error; PS/2 remains available\n");
}
int usb_command(const char *cmd){
    if(task_current_pid()!=0)return 0;
    if(!strcmp(cmd,"usbscan")){usb_init();return 1;}
    if(strcmp(cmd,"usbinfo"))return 0;
    usb_poll();
    if(!ready){print("No running UHCI controller\n");return 1;}
    print("UHCI running\n");
    for(unsigned p=0;p<PORTS;p++){
        printf("Port %u: %s\n",p+1,devices[p].kind==1?"keyboard":devices[p].kind==2?"mouse":(inw(portreg(p))&PORT_CONNECT)?"connected, not configured":"empty");
    }
    printf("Mouse X: %d Y: %d buttons: %u reports: %u\n",mouse_x,mouse_y,(unsigned)mouse_buttons,mouse_reports);
    return 1;
}

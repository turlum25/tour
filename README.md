<h1 align="center">TOUR</h1>
<p align="center">
  <img width="350" height="332.5" alt="Frame 15" src="https://github.com/user-attachments/assets/28257ebd-0480-4a95-a9fc-945c4d311126" />

<p align="center">
  The code is always terrible, just like you
</p>

# What is TOUR?
TOUR (TOUR Offends UNIX Rules) is a lightweight OS made to run on QEMU (without GRUB) and real hardware, made on C and Assembly. It has full framebuffer, SATA, NVMe, AND ext4 filesystem support!

This operating system was made to be modular but it's basically spaghetti code to me now. I die

Re: Everything other than main.c is practically not spaghetti code.

# What does TOUR have?


- Detect total RAM and how much RAM is taken
- Detect and write username and hostname in disk (Username: sector 10, hostname: sector 9)
- Look cool and haxxor moed. And like your usual Hackintosh. Haha apple.. no wait apple don't sue me please
- Run ELF32 apps!
- Has PCI support
- PIC support, but for seconds i was too lazy to update to pic so seconds are stuck in rtc and msleep isnt.
- Probably be your therapist.
- Multitasking! Cool interrupts too
- yes
- Image loading
- NVMe R/W
- SATA R/W
- Internet


# Minimum specs to run TOUR

- 8MB, but I suggest 16MB for stability.
- Intel i486 (always locked here. who uses a 386)

# Building TOUR

First off, you need:
- A computer (mrObvious strikes again)
- Linux or Intel macOS (not mentioning Macs because compiling in Hackintosh is always possible)
- GCC, NASM, Xorriso, QEMU
- At least 4 gigs of RAM.
- A human brain and at least some IQ points to click and type on a terminal.

How to compile:
- CD to your TOUR folder.
- Clone `https://github.com/turlum25/tourtcc.git` (yes i wrote it manually) into src/ and rename it to "tcc" in, you guessed it, /src
- Run `python3 build.py`, it'll help you. What are you, a manual psycho? If yes, there are a bunch of Makefiles in /src, /testprog, and /tlibc/testprog. Enjoy.
- Profit

# How to run with internet support (and disk.img made already)

Run:
```
qemu-system-i386 \                                  
               -enable-kvm \
               -cpu host \
               -m 128M \
               -cdrom tour-grub.iso \
               -boot d \
               -drive file=src/disk.img,format=raw,if=none,id=nvm \
               -device nvme,serial=deadbeef,drive=nvm \
               -netdev user,id=net0 \
               -device rtl8139,netdev=net0 \
               -display gtk -no-reboot -no-shutdown -d int,cpu_reset -D /tmp/qemu.log
```

That's all you need to use.
But I warn you, this uses a lot of memory (128M). This is my primary test command so feel free to use it 

  
# Commands

```
help                  - Displays the command and its usage

ver                   - Shows version of OS (Obsolete)
fetch                 - Shows detailed info about the computer (total RAM, usage, CPU)

peek                  - Displays specific bytes of specific memory addresses in text (Usage : peek 0x[ADDRESS]) 
poke                  - Edits specific bytes of specific memory addresses in text (Usage : poke 0x[ADDRESS] [VALUE])
strpeek               - Displays sector bytes in text (512 bytes, same usage as peek)
strpeek               - Edits sector bytes in text (512 bytes, same usage as poke)

echo                  - Repeats text (usage: echo TEXT)
time                  - Shows time from RTC in seconds
date                  - RTC-seconds formatted to UNIX epoch time (Starts from 1970-1-1)
sleep                 - Wait for specific time
clear                 - Clear screen

list                  - Basically LS. List files. LS works too
chdir                 - Basically CD. Switch between directories. CD works too
edit                  - Edit and create files. WILL NOT WORK ON ALREADY EXISTING FILES! Use ::save to exit
rm                    - Delete files or directories. Use -f to remove folders. Usage: use like linux does i guess
view                  - Sets .raw image as terminal background
mkdir                 - Create folders
read                  - Read contents of files in text. Basically CAT

shrek                 - shrek
bob                   - bob
coffee                - Code 418

run                   - Run ELF programs locally
tcc                   - TinyCC: conpile C99 programs

knad                  - Details about the kernel. Usage: knad [-a][-b][-n][-v]

reboot                - Reboot system (might shut down in certain VMs e.g VirtualBox)

```

There are some more debug commands:
```
enabledebug          - Enables int debug in kernel into 1. Not mentioned in help
disabledebug         - Disables int debug in kernel into 0. Not mentioned in help
panic                - Purposefully panics your system (Added 0.05b1)
regdump              - Dumps host computer's registers

tcol                 - Switch between replacing white stuff with black, or black with white
bcol                 - Change color of console background
pxl                  - Mess around with framebuffer
```

Internet-based commands:
(Thank you DYTRootRed for making these *amazing* commands, hope your pillow's cold everyday)
```
netinfo / ifconfig                      - Show network status
nettest                                 - UDP loopback
dhcp                                    - Restart DHCP
ping                                    - (ping HOST) IMCP echo

nslookup                                - (nslookup HOST) DNS
nslookup6                               - Same thing but IPv6
httpget                                 - (httpget http(s)://HOST/PATH) HTTP or HTTPS
httppost                                - (httppost URL TEXT) HTTP/S POST

```

# How to use TinyCC in TOUR?

First off, run option 5 in TOUR to make and format your disk to ext4

Then, uhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhh

Shove /tlibc entirely into src/disk.img

Then enjoy.


# "Oh, where's program support? I'll cry and scream if you don't have it!"

Shut up. And yes, TOUR now has the most garbage ELF32 support known to man! It even has its own libc which can compile Linux programs, with its built in *tcc* command, yes, we have a full compiler now, and it works! Don't loop your programs or you're stuck, kids.

# "Oh where are you gonna mount nvme and sata if you're flipping off UNIX?"

Please for the love of god, SHUT UP

It's in /sata and /nvme. If /sata is not mounted, it's empty, same goes to NVMe. If there are user data in both mounted disks, it defaults to SATA. 

# Can TOUR run on real hardware?

Oh yes it can! TOUR runs really well in my laptop (Xiaomi Notebook Air 13.3 2016). If it can run on that, then it can run on *your* computer too!

# Common questions

- Wen eta better TOUR bootloadr?

Never. I decided to go to grub

- Does it run Doom yet?

Yes.

- Why can't it run on lower hardware specs?

It's not like I'm managing NetBSD myself, you know. Either you're challenging me or you have the worst computer known to man

# Special thanks
- gkostka for lwext4
- erincandescent for elfload
- My brain for not being a pea
- DYTRootRed for contributing to the project! I hope you get a free cookie

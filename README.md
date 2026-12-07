<h1 align="center">TOUR</h1>
<p align="center">
  <img width="350" height="332.5" alt="Frame 15" src="https://github.com/user-attachments/assets/28257ebd-0480-4a95-a9fc-945c4d311126" />

<p align="center">
  The code is always terrible, just like you
</p>

# What is TOUR?
TOUR (TOUR Offends UNIX Rules) is a lightweight OS made to run on QEMU (without GRUB) and real hardware, made on C and Assembly. It has full framebuffer, SATA, AND ext4 filesystem support!

This operating system was made to be modular but it's basically spaghetti code to me now. I die
Re: Everything other than main.c is practically not spaghetti code.

# What can TOUR do?

- Read and wteri SATA disk sectors
- Detect total RAM and how much RAM is taken
- Detect and write username and hostname in disk (Username: sector 10, hostname: sector 9)
- Look cool and haxxor moed. And like your usual Hackintosh. Haha apple.. no wait apple don't sue me please
- Run ELF32 apps!
- Has PCI support
- Absolutely no PIC support. We use RTC here.
- Probably be your therapist.

# Minimum specs to run TOUR

- 4 MEGABYTES of RAM! 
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
- Run `python3 compile.py`, it'll help you. What are you, a manual psycho? If yes, there are a bunch of Makefiles in /src, /testprog, and /tlibc/testprog. Enjoy. 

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

list                  - Basically LS. List files
chdir                 - Basically CD. Switch between directories
read                  - Read contents of files in text. Basically CAT
edit                  - Edit and create files. WILL NOT WORK ON ALREADY EXISTING FILES! Use ::save to exit
rm                    - Delete files or directories. Use -f to remove folders. Usage: use like linux does i guess
mkdir                 - Create folders

bob                   - bob
coffee                - Code 418

shrek                 - shrek
view                  - Set .raw file as terminal background. Usage: view image.raw 640 480 [center]

run                   - Run .elf application in ring0 (ELF32)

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

# Can TOUR run on real hardware?

Oh yes it can! TOUR runs really well in my laptop (Xiaomi Notebook Air 13.3 2016). If it can run on that, then it can run on *your* computer too!

But there is obviously a catch: My terrible bootloader obviously will never work for real silicon. So, simply use the GRUB version.

# "Oh, where's program support? I'll cry and scream if you don't have it!"

Shut up. And yes, TOUR now has the most garbage ELF32 support known to man! It even has its own libc which i made in like, 2 minutes max, and it works! Don't loop your programs or you're stuck, kids

# Common questions

- Wen eta better TOUR bootloadr?

Never. Use GRUB, that thing no work

- Does it run Doom yet?

It can't even run programs well, what do you think?

- Why can't it run on lower hardware specs?

It's not like I'm managing NetBSD myself, you know. Either you're challenging me or you have the worst computer known to man

# Special thanks
- gkostka for lwext4
- loren-wastaken: Alder kernel base thing. I only borrowed your drivers and tortured your kernel, and yes we have a shell in kernel but taht can be disabled
- My brain for not being a pea



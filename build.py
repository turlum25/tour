#simple enough
#i've known python for so long i dont even need to comment this simple
#thing. also i don't wanna put spaces before i start my comments
import os
import subprocess
import shutil
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(ROOT, "src")
DISK = os.path.join(SRC, "disk.img")

def run(command, cwd=ROOT):
    result = subprocess.run(command, cwd=cwd)
    if result.returncode != 0:
        print(f"command failed: {command}")
        return False
    return True

def move_iso():
    source = os.path.join(SRC, "tour-grub.iso")
    target = os.path.join(ROOT, "tour-grub.iso")

    if os.path.exists(source):
        shutil.move(source, target)

def build():
    if run(["make", "grub"], SRC):
        move_iso()
        run(["python3", "funcheck.py"])

def rundisk():
    if run(["make", "grub-rundisk"], SRC):
        move_iso()

def clean():
    shutil.rmtree(os.path.join(SRC, "objects"), ignore_errors=True)
    run(["make", "clean"], os.path.join(ROOT, "tlibc", "testprog"))

def makedisk():
    if not run(["make", "makedisk"], SRC):
        return

    if not run(["truncate", "-s", "512M", DISK]):
        return

    run([
        "mke2fs",
        "-t", "ext4",
        "-O", "^metadata_csum,^64bit",
        "-F",
        "-E", "offset=1048576",
        DISK,
        "511M"
    ])
    
def run_nvme():
    run([
        "qemu-system-i386",
        "-m", "128M",
        "-cdrom", "tour-grub.iso",
        "-drive", "file=src/disk.img,format=raw,if=none,id=disk",
        "-device", "nvme,drive=disk,serial=PLACEHOLDER",
        "-rtc", f"base={subprocess.check_output(['date', '-u', '+%Y-%m-%dT%H:%M:%S'], text=True).strip()}",
        "-boot", "d"
    ])

    
def run_without_disk():
    run(["make", "run"], SRC)

def buildelf():
    if run(["make"], os.path.join(ROOT, "tlibc", "testprog")):
        source = os.path.join(ROOT, "tlibc", "testprog", "test.elf")
        target = os.path.join(ROOT, "test.elf")

        if os.path.exists(source):
            shutil.move(source, target)

def shovelf():
    elf = os.path.join(ROOT, "test.elf")

    if not os.path.exists(elf):
        print("test.elf does not exist")
        return

    result = subprocess.run(
        ["sudo", "losetup", "--find", "--show", "-o", "1048576", DISK],
        capture_output=True,
        text=True
    )

    if result.returncode != 0:
        print(result.stderr)
        return

    loop = result.stdout.strip()

    try:
        run(["sudo", "debugfs", "-w", "-R", "rm /test.elf", loop])
        run(["sudo", "debugfs", "-w", "-R", f"write {elf} /test.elf", loop])
    finally:
        run(["sudo", "losetup", "-d", loop])

os.system("clear")

print("Warning: Please run in main kernel folder\n")
print("(1) Build")
print("(2) Run (with SATA)")
print("(3) Run (with NVMe)")
print("(4) Clean")
print("(5) Make disk")
print("(6) Run (without disk)")


print("\n\n(7) Build tlibc/testprog")
print("(8) Put test.elf in src/disk.img")
print("(Q) Quit")

u = input(":: ")

if u == "1":
    build()
elif u == "2":
    rundisk()
elif u == "3":
    run_nvme()
elif u == "4":
    clean()
elif u == "5":
    makedisk()
elif u == "6":
    run_without_disk()
elif u == "7":
    buildelf()
elif u == "8":
    shovelf()
elif u.lower() == "q":
    sys.exit(0)
else:
    print("Invalid option")

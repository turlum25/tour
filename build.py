#simple enough
#i've known python for so long i dont even need to comment this simple
#thing. also i don't wanna put spaces before i start my comments
import os

build = """
cd src;
make grub;
cd ../;
mv src/tour-grub.iso tour-grub.iso
"""
rundisk = "cd src; make grub-rundisk; mv src/tour-grub.iso tour-grub.iso"
clean = "cd src; rm -rf objects; cd ../; cd tlibc/testprog; make clean"
makedisk = "cd src; make makedisk; mkfs.ext4 -F -E offset=1048576 disk.img"
run = "cd src; make run"
buildelf = "cd tlibc/testprog; make; cd ../../; mv tlibc/testprog/test.elf test.elf" 
shovelf = "sudo losetup -fP --show -o 1048576 src/disk.img; sudo debugfs -w -R 'rm /test.elf' /dev/loop0p1; sudo debugfs -w -R 'write test.elf /test.elf' /dev/loop0p1"

os.system("clear")
print("Warning: Please run in main kernel folder\n")
print("(1) Build")
print("(2) Run (with disk)")
print("(3) Clean")
print("(4) Make disk")
print("(5) Run (without disk)")
print("\n\n(6) Build tlibc/testprog")
print("(7) Put tlibc/testprog/test.elf in src/disk.img (Needs to be built)")
print("(Q) Quit")
u=input(":: ")

if u == "1":
    os.system(build)
elif u == "2":
    os.system(rundisk)
elif u == "3":
    os.system(clean)
elif u == "3":
    os.system(clean)
elif u == "4":
    os.system(makedisk)
elif u == "5":
    os.system(run)

elif u == "6":
    os.system(buildelf)
    
elif u == "7":
    os.system(shovelf)


elif u.lower() == "q":
    exit()
else:
    print("Invalid option")        

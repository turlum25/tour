import subprocess
import re

ELF = "src/kernel.elf"
HEADER = "tlibc/tour.h"

symbols = {
    "print": "PRINT",
    "inputasm": "INPUTASM",
    "sleep": "SLEEP"
}

result = subprocess.run(
    ["nm", "-n", ELF],
    capture_output=True,
    text=True
)

if result.returncode != 0:
    raise SystemExit(result.stderr)

addresses = {}

for line in result.stdout.splitlines():
    parts = line.split()

    if len(parts) >= 3:
        symbol = parts[-1].lower()

        if symbol in symbols:
            addresses[symbols[symbol]] = parts[0]

for name in symbols.values():
    if name not in addresses:
        raise SystemExit(f"could not find symbol: {name}")

with open(HEADER, "r") as file:
    content = file.read()

for name, address in addresses.items():
    pattern = rf"(^#define\s+{name}\s+)0x[0-9a-fA-F]+"

    content, count = re.subn(
        pattern,
        lambda match: match.group(1) + "0x" + address,
        content,
        flags=re.MULTILINE
    )

    if count != 1:
        raise SystemExit(f"expected one #define for {name}, found {count}")

with open(HEADER, "w") as file:
    file.write(content)

print("updated tour.h")

for name, address in addresses.items():
    print(f"{name:<12} 0x{address}")

from pathlib import Path
import re

root = Path(".").resolve()

files = {
    p.resolve() for p in root.rglob("*")
    if p.is_file() and p.suffix in (".c", ".h")
}

included = set()
errors = 0

print("=== INCLUDE CHECK ===")

for source in sorted(files):
    if source.suffix not in (".c", ".h"):
        continue

    print(f"\n[FILE] {source.relative_to(root)}")

    for number, line in enumerate(
        source.read_text(errors="replace").splitlines(), 1
    ):
        match = re.match(
            r'\s*#\s*include\s*"([^"]+)"', line
        )

        if not match:
            continue

        name = match.group(1)
        target = (source.parent / name).resolve()

        if target.is_file():
            included.add(target)
            print(f"  [OK] {name}")
        else:
            errors += 1
            print(f"  [MISSING] line {number}: {name}")

print("\n=== FILE REFERENCE CHECK ===")

for file in sorted(files):
    if file.suffix == ".h" and file not in included:
        print(f"[UNREFERENCED HEADER] {file.relative_to(root)}")

print("\n=== SUMMARY ===")
print(f"total C/H files: {len(files)}")
print(f"referenced headers: {len(included)}")
print(f"missing includes: {errors}")

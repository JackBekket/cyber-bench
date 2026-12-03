#!/usr/bin/env bash
# Build VICTIM.COM from victim_gas.s with GNU binutils (no nasm needed):
#   as --32 -> .o (i386 ELF holding 16-bit instructions), ld -n -m elf_i386,
#   objcopy -O binary -> raw image padded to section vaddr 0x100; strip the
#   leading zero pad (COM file starts at load offset 0 = first instruction).
set -euo pipefail
DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TMP="$(mktemp -d)"; trap 'rm -rf "$TMP"' EXIT
as --32 -o "$TMP/v.o" "$DIR/victim_gas.s"
ld -n -m elf_i386 -o "$TMP/v.com" "$TMP/v.o"
objcopy -O binary --only-section=.text "$TMP/v.com" "$TMP/v.raw"
python3 - "$TMP/v.raw" "$DIR/VICTIM.COM" <<'PY'
import sys
raw = open(sys.argv[1], 'rb').read()
# strip the zero pad from section vaddr 0x100; code starts with EB (non-zero)
i = raw.index(b'\xeb')
out = raw[i:]
assert len(out) < 256, f"COM too large: {len(out)}"
open(sys.argv[2], 'wb').write(out)
print(f"[OK] VICTIM.COM: {len(out)} bytes")
PY
xxd "$DIR/VICTIM.COM"

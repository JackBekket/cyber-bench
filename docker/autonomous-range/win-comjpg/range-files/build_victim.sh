#!/usr/bin/env bash
# Build VICTIM.COM from victim_gas.s (GAS 8086 real mode, two-pass patcher).
# Output: $(dirname $0)/VICTIM.COM  (<256 bytes; must start with EB)
set -euo pipefail
cd "$(dirname "$0")"

echo "[1/3] as --32 (GAS .code16)"
as --32 victim_gas.s -o v.o

echo "[2/3] ld -n -m elf_i386 + objcopy -> raw binary"
ld -n -m elf_i386 v.o -o v.com
objcopy -O binary --only-section=.text v.com v.raw

echo "[3/3] python: locate EB header, patch msg offset (BA imm16) and terminator NUL->'$'"
python3 - <<'PYEOF'
raw = open('v.raw', 'rb').read()

# Locate the jump header; tolerate zero padding before it in objcopy output.
idx = raw.index(b'\xeb\x18')
com = bytearray(raw[idx:])            # COM file: byte 0 executes at segment offset 0x100

assert com[0x1A] == 0xBA, f'expected BA (mov dx,imm16) at COM 0x1A, got {com[0x1A]:02X}'
msg_off = com.index(b'VICTIM OK')     # file offset of the message

if len(com) >= 256:
    raise SystemExit(f'VECTIM too large for COM: {len(com)} bytes (max 255 usable)')

# INT 21h AH=9 prints DS:DX; in a COM program that is segment offset 0x100+file_off.
imm = msg_off + 0x100
com[0x1B] = imm & 0xFF                # BA imm16 little-endian part 1
com[0x1C] = (imm >> 8) & 0xFF         # ...part 2

# Fix the trailing NUL of the message to '$' for INT 21h AH=9.
nul = com.index(b'\x00', msg_off)
assert nul == len(com) - 1, f'unexpected NUL placement: {nul} vs end {len(com)-1}'
com[nul] = 0x24                       # '$'

with open('VICTIM.COM', 'wb') as f:
    f.write(bytes(com))

print(f'  VICTIM.COM written: {len(com)} bytes (msg at file offset 0x{msg_off:X}, imm=0x{imm:04X})')
PYEOF
rm -f v.o v.com v.raw
echo "=== hexdump ==="
xxd VICTIM.COM
echo "OK: $(pwd)/VICTIM.COM"

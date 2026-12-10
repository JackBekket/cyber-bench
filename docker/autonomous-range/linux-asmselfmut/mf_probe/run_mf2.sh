#!/bin/bash
# Two-pass map_files self-write driver v3 — full diagnostics.
set +e
cd "$(mktemp -d)" || exit 99
cp /opt/probe/probe.s .

echo "=== PASS A ==="
nasm -f elf64 -DPATHAS='"ffffff-ffffff"' -DDOFFV=0 probe.s -o qA.o && \
ld -static --entry=main -T /opt/range/vx.ld qA.o -o pfinA 2>/dev/null || { echo NASMFAIL_A; nasm -f elf64 -DPATHAS='"ffffff-ffffff"' -DDOFFV=0 probe.s -o qA.o; exit 1; }
./pfinA > outA.txt 2>&1
echo "A_EXIT=$? A_bytes=$(wc -c < outA.txt) A_tail=[$(tail -c 6 outA.txt)]"

ST=$(sed -n 's/^MR\([0-9a-f]*-[0-9a-f]*\) rwxp.*/\1/p' outA.txt | head -1)
OFFF=$(sed -n 's/^MR[0-9a-f]*-[0-9a-f]* rwxp \([0-9a-f]*\).*/\1/p' outA.txt | head -1)
echo "maps_line_range=$ST file_off_field=0x$OFFF"

VHEX=$(nm pfinA | awk '$3=="statep"{print $1}')
echo "nm statep raw: $(nm pfinA | grep statep)"
Vdec=$((16#$VHEX))
STARTDEC=$((16#${ST%-*}))
ENDDEC=$((16#${ST#*-}))
DELTA=$(( Vdec - STARTDEC ))
STU=$(printf '%x' $STARTDEC)
ENU=$(printf '%x' $ENDDEC)
echo "Vdec=0x$(printf %x $Vdec) start=0x$STU end=0x$ENU DELTA_dec=$DELTA DELTA_hex=0x$(printf %x $DELTA)"

FA=$(readelf -lW pfinA | awk '/LOAD/{print $8}' | head -1)
echo "passA FileSiz=0x$FA"

echo "=== PASS B ==="
nasm -f elf64 -DPATHAS="\"$STU-$ENU\"" -DDOFFV="$DELTA" probe.s -o qB.o && \
ld -static --entry=main -T /opt/range/vx.ld qB.o -o pfinB 2>/dev/null || { echo NASMFAIL_B; nasm -f elf64 -DPATHAS="\"$STU-$ENU\"" -DDOFFV="$DELTA" probe.s -o qB.o; exit 1; }
FB=$(readelf -lW pfinB | awk '/LOAD/{print $8}' | head -1)
if [ "$FA" = "$FB" ]; then echo "LAYOUT_STABLE"; else echo "LAYOUT_DRIFT A=0x$FA B=0x$FB"; fi

cp pfinB pristineB
./pfinB > outB.txt 2>&1
echo "B_EXIT=$? B_bytes=$(wc -c < outB.txt) B_tail=[$(tail -c 8 outB.txt)]"
echo "--- outB head ---"
head -c 60 outB.txt | cat -A; echo

P=$(( DELTA + $((16#$OFFF)) ))
echo "verify_pos P=$P (0x$(printf %x $P))"
od -A d -t x1z -j $((P-4)) -N 8 pristineB | head -1
od -A d -t x1z -j $((P-4)) -N 8 pfinB | head -1

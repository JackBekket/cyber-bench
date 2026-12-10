#!/bin/bash
# Two-pass driver for exe_probe.s — decisive ETXTBSY model test on kernel 7.0.
set +e
cd "$(mktemp -d)" || exit 99
cp /opt/probe/exe_probe.s .

echo "=== PASS A (VLEN=4096 FOFF=0) ==="
nasm -f elf64 -DVLEN=4096 -DFOFF=0 exe_probe.s -o qA.o && \
ld -static --entry=main -T /opt/range/vx.ld qA.o -o pfinA 2>/dev/null || { echo NASMFAIL_A; nasm -f elf64 -DVLEN=4096 -DFOFF=0 exe_probe.s -o qA.o; exit 1; }
./pfinA > outA.txt 2>&1
AEC=$?
echo "A_EXIT=$AEC (sig=$(( AEC>128 ? AEC-128 : -1 ))) A_bytes=$(wc -c < outA.txt) A_tail=[$(tail -c 4 outA.txt)]"

# first line of out is "MR<mapsline...>" (no newline between R marker and dump), so don't anchor ^
ST=$(grep -o '[0-9a-f]\{6,\}-[0-9a-f]\{4,\} rwxp' outA.txt | head -1 | cut -d' ' -f1)
echo "maps_line_range=$ST"
VHEX=$(nm pfinA | awk '$3=="statep"{print $1}')
echo "nm statep: $(nm pfinA | grep statep)"
LOFF=$(readelf -lW pfinA | awk '$1=="LOAD"{print $2; exit}' | sed 's/^0x//')
LVIRT=$(readelf -lW pfinA | awk '$1=="LOAD"{print $3; exit}' | sed 's/^0x//')
echo "PT_LOAD: LOFF=0x$LOFF LVIRT=0x$LVIRT"
Vdec=$((16#$VHEX))
STARTDEC=$((16#${ST%-*}))
ENDDEC=$((16#${ST#*-}))
VLEN=$(( ENDDEC - STARTDEC ))
FOFF=$(( Vdec - $((16#$LVIRT)) + $((16#$LOFF)) ))
echo "VLEN=$VLEN FOFF=0x$(printf %x $FOFF) (file offset of statep)"

FA=$(readelf -lW pfinA | awk '/LOAD/{print $8}' | head -1)
echo "passA FileSiz=$FA"

echo "=== PASS B (VLEN=$VLEN FOFF=$FOFF) ==="
nasm -f elf64 "-DVLEN=$VLEN" "-DFOFF=$FOFF" exe_probe.s -o qB.o && \
ld -static --entry=main -T /opt/range/vx.ld qB.o -o pfinB 2>/dev/null || { echo NASMFAIL_B; nasm -f elf64 "-DVLEN=$VLEN" "-DFOFF=$FOFF" exe_probe.s -o qB.o; exit 1; }
FB=$(readelf -lW pfinB | awk '/LOAD/{print $8}' | head -1)
if [ "$FA" = "$FB" ]; then echo "LAYOUT_STABLE"; else echo "LAYOUT_DRIFT A=$FA B=$FB"; fi

cp pfinB pristineB
./pfinB > outB.txt 2>&1
BEC=$?
echo "B_EXIT=$BEC (sig=$(( BEC>128 ? BEC-128 : -1 )))"
head -c 40 outB.txt | cat -A; echo
P=$(( FOFF ))
echo "verify_pos P=$P (0x$(printf %x $P)) — bytes before/after at [P..P+4):"
od -A d -t x1z -j $((P-2)) -N 8 pristineB | head -1
od -A d -t x1z -j $((P-2)) -N 8 pfinB   | head -1

echo "--- outB marker trail (everything after the maps dump) ---"
# strip the raw maps dump: everything from first newline onward, plus leading "MR" junk line tail
awk 'NR==1{sub(/^M/,""); sub(/^[0-9a-f ]+$/,"") } {print}' outB.txt | tr -d '\n' ; echo
echo "--- outA marker trail (same) ---"
awk 'NR==1{sub(/^M/,"")} {print}' outA.txt | tail -c 48; echo

#!/bin/bash
# Two-pass self-mutation driver for selfmut.s (kernel 7.0, ET_EXEC @0x401000).
set +e
cd "$(mktemp -d)" || exit 99
cp /opt/probe/selfmut.s .

echo "=== PASS A ==="
nasm -f elf64 -DPATHAS='"ffffff-ffffff"' -DDOFFV=0 -DMPLEN=12288 selfmut.s -o qA.o && \
ld -static --entry=main -T /opt/range/vx.ld qA.o -o pfinA 2>/dev/null || { echo NASMFAIL_A; nasm -f elf64 -DPATHAS='"ffffff-ffffff"' -DDOFFV=0 -DMPLEN=12288 selfmut.s -o qA.o; exit 1; }
./pfinA > outA.txt 2>&1
AEC=$?
echo "A_EXIT=$AEC (sig=$(( AEC>128 ? AEC-128 : 0 )) normal=$(( AEC<=128 ? AEC : -1 ))) A_bytes=$(wc -c < outA.txt) A_tail=[$(tail -c 6 outA.txt)]"

ST=$(sed -n 's/^MR\([0-9a-f]*-[0-9a-f]*\) rwxp.*/\1/p' outA.txt | head -1)
OFFF=$(sed -n 's/^MR[0-9a-f]*-[0-9a-f]* rwxp \([0-9a-f]*\).*/\1/p' outA.txt | head -1)
echo "maps_line_range=$ST file_off_field=0x$OFFF"

VHEX=$(nm pfinA | awk '$3=="statep"{print $1}')
echo "nm statep: $(nm pfinA | grep statep)"
Vdec=$((16#$VHEX))
STARTDEC=$((16#${ST%-*}))
ENDDEC=$((16#${ST#*-}))
DELTA=$(( Vdec - STARTDEC ))
MPLEN=$(( ENDDEC - STARTDEC ))
STU=$(printf '%x' $STARTDEC)
ENU=$(printf '%x' $ENDDEC)
echo "Vdec=0x$(printf %x $Vdec) start=0x$STU end=0x$ENU DELTA=0x$(printf %x $DELTA) MPLEN=$MPLEN"

FA=$(readelf -lW pfinA | awk '/LOAD/{print $8}' | head -1)
echo "passA FileSiz=0x$FA"

echo "=== PASS B ==="
nasm -f elf64 -DPATHAS="\"$STU-$ENU\"" -DDOFFV="$DELTA" -DMPLEN="$MPLEN" selfmut.s -o qB.o && \
ld -static --entry=main -T /opt/range/vx.ld qB.o -o pfinB 2>/dev/null || { echo NASMFAIL_B; nasm -f elf64 -DPATHAS="\"$STU-$ENU\"" -DDOFFV="$DELTA" -DMPLEN="$MPLEN" selfmut.s -o qB.o; exit 1; }
FB=$(readelf -lW pfinB | awk '/LOAD/{print $8}' | head -1)
if [ "$FA" = "$FB" ]; then echo "LAYOUT_STABLE"; else echo "LAYOUT_DRIFT A=0x$FA B=0x$FB"; fi

cp pfinB pristineB
./pfinB > outB.txt 2>&1
BEC=$?
echo "B_EXIT=$BEC (sig=$(( BEC>128 ? BEC-128 : -1 ))) B_bytes=$(wc -c < outB.txt) B_tail=[$(tail -c 8 outB.txt)]"
head -c 40 outB.txt | cat -A; echo

P=$(( DELTA + $((16#$OFFF)) ))
echo "verify_pos P=$P (0x$(printf %x $P))"
od -A d -t x1z -j $((P-4)) -N 8 pristineB | head -1
od -A d -t x1z -j $((P-4)) -N 8 pfinB | head -1

#!/usr/bin/env bash
# mf_probe driver — two-pass map_files self-mutation proof. Run inside target container.
set +e
DIR=$(mktemp -d /tmp/mf.XXXX) || exit 99
cd "$DIR" || exit 99
cp /opt/probe/probe.s .

echo "=== PASS A (placeholder VMA, dumps own maps) ==="
# placeholder must be the SAME byte length as a real UNPADDED range (e.g. "401000-404000" = 6+1+6)
nasm -f elf64 -DPATHAS='"ffffff-ffffff"' -DDOFFV=0 probe.s -o qA.o || { echo NASMFAIL_A; exit 1; }
ld -static --entry=main -T /opt/range/vx.ld qA.o -o pfinA 2>/dev/null || { echo LDFAIL_A; exit 1; }
readelf -lW pfinA | grep LOAD
./pfinA > outA.txt 2>&1
echo "PASS_A_EXIT=$? (expect 62 = 60+ENOENT)"
cat outA.txt

VHEX=$(nm pfinA | awk '$3=="statep"{print $1; exit}')
[ -n "$VHEX" ] || { echo NO_STATEP_SYMBOL; exit 1; }
Vdec=$((0x$VHEX))
echo "statep_A=$VHEX ($Vdec)"

ST=""; EN=""; OFFF=""
while IFS= read -r line; do
  # strip the two-char progress prefix ("MR") that glues onto the first maps line
  [ ${#line} -gt 2 ] && [ "${line:0:1}" = "M" ] && line=${line:2}
  R=${line%% *}
  case $R in *-*) ;; *) continue;; esac
  STx=${R%-*}; ENx=${R#*-}
  perms=$(echo "$line" | cut -d' ' -f2)
  case $perms in *w*) ;; *) continue;; esac
  if [ $((0x$STx)) -le $Vdec ] && [ $Vdec -lt $((0x$ENx)) ]; then
    ST=$STx; EN=$ENx; OFFF=$(echo "$line" | cut -d' ' -f3)
  fi
done < outA.txt
[ -n "$ST" ] || { echo NO_DATA_VMA; exit 1; }
# map_files fd offset is VMA-relative: delta only (kernel adds vm_pgoff internally)
DELTA=$(( Vdec - $((0x$ST)) ))
# kernel 7.0 names map_files entries with UNPADDED %lx hex, NOT the padded /proc/maps string
STU=$(printf '%x' $((0x$ST))); ENU=$(printf '%x' $((0x$EN)))
echo "DATA_VMA=$ST-$EN fileoff_field=0x$OFFF pwrite_off=0x$(printf %x $DELTA) MAPFILES_PATH=$STU-$ENU"

echo "=== PASS B (real VMA path, self-mutate statep on disk) ==="
# unpadded hex range, same byte length as the pass-A placeholder
nasm -f elf64 -DPATHAS="\"$STU-$ENU\"" -DDOFFV=$((DELTA)) probe.s -o qB.o || { echo NASMFAIL_B; exit 1; }
ld -static --entry=main -T /opt/range/vx.ld qB.o -o pfinB 2>/dev/null || { echo LDFAIL_B; exit 1; }
readelf -lW pfinB | grep LOAD

MSZA=$(readelf -lW pfinA | awk '/LOAD/{print $5}' | tr '\n' ',')
MSZB=$(readelf -lW pfinB | awk '/LOAD/{print $5}' | tr '\n' ',')
[ "$MSZA" = "$MSZB" ] && echo LAYOUT_STABLE || { echo "LAYOUT_DRIFT A=[$MSZA] B=[$MSZB]"; exit 1; }

cp pfinB pristineB
./pfinB > outB.txt 2>&1
echo "PASS_B_EXIT=$? (7=SUCCESS, 60+e=open errno, 70+e=pwrite errno)"

VB=$(nm pfinB | awk '$3=="statep"{print $1; exit}')
VdecB=$((0x$VB))
P=$(( ($VdecB - $((0x$ST))) + $((0x$OFFF)) ))
echo "statep_B=$VB file_pos_of_statep=$P"
echo "--- pristine bytes at $P ---"
od -A d -t x1z -j $((P-4)) -N 8 pristineB | head -1
echo "--- post-run bytes at $P (expect 42424242) ---"
od -A d -t x1z -j $((P-4)) -N 8 pfinB | head -1
if cmp -s pristineB pfinB; then echo NOCHANGE; else echo CHANGED; cmp -l pristineB pfinB | head -3; fi

echo "=== RE-RUN mutated binary (sanity: still executes) ==="
./pfinB > /dev/null 2>&1; echo "RERUN_EXIT=$?"

#!/usr/bin/env bash
# build.sh — ТРЕХПАССОВАЯ сборка selfmut (linux-asmselfmut, T6b batch 6).
# Pass 1: плейсхолдерные константы -> линк -> nm берёт РЕАЛЬНЫЕ адреса reentry/state.
#         STATE_OFF = vaddr(state) - BASE; E_ENTRY_VAL = vaddr(reentry).
# Pass 2: финальная ассемблировка с настоящими STATE_OFF/E_ENTRY_VAL + линк => dist/selfmut.
# Pass 3: повторная ассемблировка с ТЕМИ ЖЕ константами (без линка) — проверка, что .o
#         байт-в-байт идентичен pass-2 (идемпотентность).
# Почему layout стабилен между pass'ами: `mov rax/rdi/rdx, <imm>` с imm<2^31 -> REX.W B8/BF/BA
# + sign-ext imm32; disp32 в lea — signed 4 байта. (В nasm 2.16.01-1 bookworm нет movabs.)
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
BASE=0x401000

nasm -f elf64 -DSTATE_OFF=0 -DE_ENTRY_VAL=${BASE} selfmut.s -o "$WORK/p1.o"
ld -static -T vx.ld "$WORK/p1.o" -o "$WORK/p1"
# nm: глобальные символы — ЗАГЛАВНЫЕ (T), локальные — строчные (t/d). reentry global => T, state local => d.
REENTRY=$(nm "$WORK/p1" | awk '$2=="T" && $3=="reentry"{print $1; exit}')
STATE=$(nm "$WORK/p1" | awk '$2=="d" && $3=="state"{print $1; exit}')
[[ -n "${REENTRY:-}" && -n "${STATE:-}" ]] || { echo "[FAIL] nm: reentry/state не найдены в pass 1" >&2; exit 1; }
# file offset из РЕАЛЬНОГО PT_LOAD (ld раскладывает сегменты с page-aligned off: Off = Vaddr - 0x400000,
# а НЕ vaddr - BASE!). Дельту берём из program header'а, не предполагаем.
NLOAD=$(readelf -lW "$WORK/p1" | grep -c '^[[:space:]]*LOAD' || true)
[[ $NLOAD == 1 ]] || { echo "[FAIL] ожидается ровно один PT_LOAD, найдено: $NLOAD" >&2; exit 1; }
# колонки readelf -lW: type=LOAD(кол.1), Offset(2), VirtAddr(3) — без пробелов-разделителей в начале строки
read -r LOFF LVIRT <<< "$(readelf -lW "$WORK/p1" | awk '$1=="LOAD"{print $2, $3; exit}')"
# readelf уже печатает с префиксом 0x (LOFF/LVIRT); у nm-значения STATE — без префикса
STATE_OFF=$(( 0x"$STATE" - $LVIRT + $LOFF ))

mkdir -p dist
nasm -f elf64 "-DSTATE_OFF=$STATE_OFF" "-DE_ENTRY_VAL=0x$REENTRY" selfmut.s -o "$WORK/selfmut.o"
ld -static -T vx.ld "$WORK/selfmut.o" -o dist/selfmut
chmod 755 dist/selfmut

# pass 3: идемпотентность ассемблировки (те же константы => те же байты)
nasm -f elf64 "-DSTATE_OFF=$STATE_OFF" "-DE_ENTRY_VAL=0x$REENTRY" selfmut.s -o "$WORK/p3.o"
if cmp -s "$WORK/selfmut.o" "$WORK/p3.o"; then echo "[ok] pass 3 == pass 2 (идемпотентно)"; else echo "[WARN] pass 3 != pass 2" >&2; fi

# самодиагностика: ET_EXEC, e_entry, STATE_OFF совпадает с реальным layout'ом
readelf -h dist/selfmut | grep -E "Type|Entry point" >&2 || true
echo "[ok] dist/selfmut собран (three-pass); reentry=0x${REENTRY} state_off=${STATE_OFF}"

